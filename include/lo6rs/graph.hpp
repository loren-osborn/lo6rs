#pragma once
#include <lo6rs/serialization.hpp>
#include <exception>
#include <sstream>
#include <unordered_set>
namespace lo6rs::serialization {
namespace detail {
class UnknownPopulationBuilder {
    // Candidate decoders are trusted, opt-in and must be value-only. Reject
    // descriptors that expose reference/resource semantics before probing.
    static bool value_candidate(const CType& type, std::size_t remaining) {
        if (!remaining || type.class_accessor())
            return false;
        switch (type.kind()) {
        case TypeKind::pointer:
        case TypeKind::reference:
        case TypeKind::list_item:
        case TypeKind::object:
        case TypeKind::void_type:
            return false;
        default:
            return !type.element_type() || value_candidate(*type.element_type(), remaining - 1);
        }
    }
    static std::optional<std::any> decode_candidate(const CType& type, const GenericValue& sample,
                                                    const Format& f, const Context& probe) {
        try {
            return detail::decode_generic_candidate(type, sample, f, probe);
        } catch (const Error&) {
        } catch (const std::invalid_argument&) {
        } catch (const std::out_of_range&) {
        }
        return std::nullopt;
    }
    // Native inline values may have been moved or copied by staged setters.
    // Walk final reflected storage, never pointers to temporary codec values.
    static bool contains_inline(const CType& type, std::size_t depth) {
        if (!depth)
            return false;
        if (type.kind() == TypeKind::object)
            return true;
        if (type.kind() != TypeKind::array && type.kind() != TypeKind::sequence &&
            type.kind() != TypeKind::optional)
            return false;
        auto element = type.element_type();
        return element && contains_inline(*element, depth - 1);
    }
    using PopulationNodes = memory::Vector<CObject*>;
    using PopulationSeen = memory::UnorderedSet<const CObject*>;
    static void collect_value(const CType& type, void* address, const Context& c,
                              std::size_t depth, PopulationNodes& nodes, PopulationSeen& seen) {
        if (!contains_inline(type, depth))
            return;
        if (type.kind() == TypeKind::object) {
            // The address originates in a mutable reflected property or element.
            auto* object = const_cast<CObject*>(type.object_target(address));
            if (object && seen.insert(object).second) {
                nodes.push_back(object);
                collect_fields(*object, c, depth - 1, nodes, seen);
            }
            return;
        }
        auto n = type.element_count(address);
        for (std::size_t i = 0; i < n; ++i)
            collect_value(*type.element_type(), type.element_address(address, i), c, depth - 1,
                          nodes, seen);
    }
    static void collect_fields(CObject& object, const Context& c, std::size_t depth,
                               PopulationNodes& nodes, PopulationSeen& seen) {
        if (!depth)
            return;
        auto data = object.generic_data();
        for (auto& field : detail::fields(object.class_info(), c)) {
            // Custom adapters need not represent a native member. Omitted fields
            // of a placeholder are defaults, not instances from the document.
            if (!field.property || (data && data->unknown_class_name &&
                std::find(data->order.begin(), data->order.end(), field.name) == data->order.end()))
                continue;
            auto& type = field.property->type();
            if (contains_inline(type, depth))
                collect_value(type, field.property->address(object), c, depth, nodes, seen);
        }
    }
public:
    static void finalize(const memory::Vector<std::shared_ptr<CObject>>& owned,
                         const Format& f, const Context& c,
                         memory::Vector<std::shared_ptr<const CUnknownClass>>& unknown_classes_,
                         memory::Vector<std::shared_ptr<const CUnknownPropertySet>>&
                             unknown_property_sets_) {
        if (c.unknown_classes != UnknownClassPolicy::preserve &&
            c.unknown_fields != UnknownFieldPolicy::preserve &&
            c.unknown_fields != UnknownFieldPolicy::delegate &&
            std::none_of(owned.begin(), owned.end(),
                         [](const auto& node) { return node->generic_data(); }))
            return;
        PopulationNodes nodes_;
        PopulationSeen seen;
        for (auto& node : owned)
            if (seen.insert(node.get()).second)
                nodes_.push_back(node.get());
        for (auto& node : owned)
            collect_fields(*node, c, c.max_depth, nodes_, seen);
        if (std::none_of(nodes_.begin(), nodes_.end(),
                         [](const auto& node) { return node->generic_data(); }))
            return;
        struct Population {
            std::shared_ptr<CUnknownPropertySet> definitions;
            std::shared_ptr<const CUnknownClass> unknown;
            memory::UnorderedMap<std::string_view, std::size_t> fields;
            memory::Vector<GenericData*> members;
            memory::Vector<memory::Vector<GenericProperty*>> samples;
        };
        const bool infer = c.unknown_property_candidates && f.complete_generic_value;
        memory::Vector<memory::String> required_class, required_property;
        for (auto& definition : metadata_schema().definitions()) {
            if (!definition.required)
                continue;
            if (metadata_applies(definition.target, MetadataTarget::class_definition))
                required_class.push_back(definition.name.programmatic);
            if (metadata_applies(definition.target, MetadataTarget::property))
                required_property.push_back(definition.name.programmatic);
        }
        memory::Vector<Population> populations;
        memory::UnorderedMap<std::string_view, std::size_t> unresolved;
        memory::UnorderedMap<const CClassInfo*, std::size_t> authoritative;
        // Establish populations only for classes with retained recovery evidence.
        // The key views refer to stable per-instance values, not the growing catalog.
        for (auto& node : nodes_) {
            auto data = node->generic_.get();
            if (!data)
                continue;
            const auto* native =
                data->unknown_class_name ? data->unknown_base : &node->class_info();
            auto [index, inserted] = [&]() -> std::pair<std::size_t, bool> {
                if (data->unknown_class_name) {
                    auto [it, fresh] =
                        unresolved.emplace(*data->unknown_class_name, populations.size());
                    return {it->second, fresh};
                }
                auto [it, fresh] = authoritative.emplace(native, populations.size());
                return {it->second, fresh};
            }();
            if (inserted) {
                auto definitions = memory::make_shared<CUnknownPropertySet>();
                definitions->class_name = data->unknown_class_name
                                              ? std::string_view(*data->unknown_class_name)
                                              : std::string_view(native->name().programmatic);
                definitions->native_class = native;
                definitions->unresolved_class = data->unknown_class_name.has_value();
                definitions->format = data->format;
                auto unknown = data->unknown_class_name
                                   ? memory::make_shared<CUnknownClass>(definitions, required_class)
                                   : nullptr;
                populations.push_back({definitions, unknown, {}, {}, {}});
                unknown_property_sets_.push_back(definitions);
                if (unknown)
                    unknown_classes_.push_back(std::move(unknown));
            }
            auto& population = populations[index];
            auto& definitions = *population.definitions;
            if (definitions.native_class != native || definitions.format != data->format)
                throw Error("inconsistent unknown class population: " +
                            std::string(definitions.class_name));
            for (auto& property : data->properties) {
                auto [it, fresh] =
                    population.fields.emplace(property.key, definitions.properties.size());
                if (fresh) {
                    definitions.properties.push_back({property.key, 0, required_property, {}});
                    if (infer)
                        population.samples.emplace_back();
                }
                ++definitions.properties[it->second].observed_instances;
                if (infer)
                    population.samples[it->second].push_back(&property);
            }
            if (population.unknown)
                ++definitions.instance_count;
            population.members.push_back(data);
        }
        // Include authoritative instances with no opaque fields in denominators,
        // without allocating empty GenericData or altering their serialization.
        for (auto& node : nodes_)
            if (!node->generic_ || !node->generic_->unknown_class_name)
                if (auto it = authoritative.find(&node->class_info()); it != authoritative.end())
                    ++populations[it->second].definitions->instance_count;
        if (infer) {
            // Deliberately omit graph identities, resolvers and definition loaders.
            auto probe = detail::value_probe_context(c);
            for (auto& population : populations) {
                auto& definitions = *population.definitions;
                for (std::size_t i = 0; i < definitions.properties.size(); ++i) {
                    auto& property = definitions.properties[i];
                    auto candidates = c.unknown_property_candidates(definitions, property, f);
                    if (candidates.size() > c.max_collection)
                        throw Error("unknown property candidate limit exceeded");
                    for (auto& type : candidates)
                        if (!type || !value_candidate(*type, c.max_depth))
                            throw std::invalid_argument("invalid unknown property type candidate");
                    for (auto& type : candidates) {
                        auto& samples = population.samples[i];
                        memory::Vector<std::any> decoded;
                        if (c.promote_unknown_properties)
                            decoded.reserve(samples.size());
                        bool matches = true;
                        for (auto* sample : samples) {
                            auto value = decode_candidate(*type, sample->value, f, probe);
                            if (!value) {
                                matches = false;
                                break;
                            }
                            if (c.promote_unknown_properties)
                                decoded.push_back(std::move(*value));
                        }
                        if (!matches)
                            continue;
                        if (c.promote_unknown_properties) {
                            // Stage every native lifetime before publishing any instance.
                            memory::Vector<std::shared_ptr<const RuntimeValue>> staged;
                            staged.reserve(samples.size());
                            for (auto& value : decoded)
                                staged.push_back(memory::make_shared<RuntimeValue>(type, value));
                            for (std::size_t j = 0; j < samples.size(); ++j)
                                samples[j]->promoted = std::move(staged[j]);
                        }
                        property.suggested_type = type;
                        break;
                    }
                }
            }
        }
        // Publish only complete snapshots. The reconstructed population has not escaped its reader.
        for (auto& population : populations)
            for (auto* data : population.members) {
                data->unknown_definitions = population.definitions;
                data->unknown_class = population.unknown;
            }
    }
};
} // namespace detail
// Owns a shared reference to each reconstructed node. Raw pointer fields remain borrowed.
class ObjectGraph {
    memory::Vector<std::shared_ptr<CObject>> nodes_;
    memory::Vector<std::string> identities_;
    ObjectIdentityEncoding encoding_ = ObjectIdentityEncoding::sequential;
    friend ObjectGraph read_graph(std::istream&, const Format&, const Context&);
    memory::Vector<std::shared_ptr<const CUnknownClass>> unknown_classes_;
    memory::Vector<std::shared_ptr<const CUnknownPropertySet>> unknown_property_sets_;
    void finalize_unknown_definitions(const Format& f, const Context& c) {
        detail::UnknownPopulationBuilder::finalize(nodes_, f, c, unknown_classes_,
                                                  unknown_property_sets_);
    }

public:
    const auto& unknown_classes() const noexcept {
        return unknown_classes_;
    }
    const auto& unknown_property_sets() const noexcept {
        return unknown_property_sets_;
    }
    std::size_t size() const noexcept {
        return nodes_.size();
    }
    const std::string& identity(std::size_t i) const {
        return identities_.at(i);
    }
    ObjectIdentityEncoding identity_encoding() const noexcept {
        return encoding_;
    }
    CObject& at(std::size_t i) {
        return *nodes_.at(i);
    }
    const CObject& at(std::size_t i) const {
        return *nodes_.at(i);
    }
    CObject& root() {
        return at(0);
    }
    const CObject& root() const {
        return at(0);
    }
    std::shared_ptr<CObject> shared_at(std::size_t i) {
        return nodes_.at(i);
    }
    std::shared_ptr<const CObject> shared_at(std::size_t i) const {
        return nodes_.at(i);
    }
    std::shared_ptr<CObject> shared_root() {
        return shared_at(0);
    }
    std::shared_ptr<const CObject> shared_root() const {
        return shared_at(0);
    }
};
namespace detail {
inline void graph_string(std::ostream& s, const std::string& str, const Format& f,
                         const Context& c) {
    write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, s, str, c);
}
inline std::string graph_string(std::istream& s, const Format& f, const Context& c) {
    return read_dispatch<std::string>(static_cast<ConfiguredFormats*>(nullptr), f, s, c);
}
// No seeking or buffering ahead: consecutive graphs can share a transport.
class LimitedOutput final : public std::streambuf {
    std::streambuf* target_;
    std::size_t& remaining_;

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof()))
            return traits_type::not_eof(ch);
        if (!remaining_)
            return traits_type::eof();
        auto result = target_->sputc(traits_type::to_char_type(ch));
        if (!traits_type::eq_int_type(result, traits_type::eof()))
            --remaining_;
        return result;
    }
    std::streamsize xsputn(const char* p, std::streamsize n) override {
        if (n < 0 || static_cast<std::size_t>(n) > remaining_)
            return 0;
        auto done = target_->sputn(p, n);
        remaining_ -= static_cast<std::size_t>(done);
        return done;
    }

public:
    LimitedOutput(std::streambuf* target, std::size_t& remaining)
        : target_(target), remaining_(remaining) {}
};
class LimitedInput final : public std::streambuf {
    std::streambuf* source_;
    std::size_t remaining_;

protected:
    int_type underflow() override {
        return remaining_ ? source_->sgetc() : traits_type::eof();
    }
    int_type uflow() override {
        if (!remaining_)
            return traits_type::eof();
        auto ch = source_->sbumpc();
        if (!traits_type::eq_int_type(ch, traits_type::eof()))
            --remaining_;
        return ch;
    }
    std::streamsize xsgetn(char* p, std::streamsize n) override {
        if (n <= 0)
            return 0;
        auto take = std::min(static_cast<std::size_t>(n), remaining_);
        auto done = source_->sgetn(p, static_cast<std::streamsize>(take));
        remaining_ -= static_cast<std::size_t>(done);
        return done;
    }

public:
    LimitedInput(std::streambuf* source, std::size_t remaining)
        : source_(source), remaining_(remaining) {}
    std::size_t remaining() const noexcept {
        return remaining_;
    }
};
inline std::string graph_id(std::size_t i) {
    return std::to_string(i + 1);
}
// Session-local opaque tokens: fold address bits, then linearly probe on
// collision. Zero is reserved for null, including after unsigned wraparound.
class AddressIdentity32 {
    memory::UnorderedSet<std::uint32_t> used_;

public:
    void reserve(std::uint32_t id) {
        if (!id || !used_.insert(id).second)
            throw Error("duplicate or zero graph identity");
    }
    std::uint32_t assign(std::uint64_t address) {
        if (used_.size() >= UINT32_MAX)
            throw Error("32-bit object identity space exhausted");
        auto id = static_cast<std::uint32_t>(address) ^ static_cast<std::uint32_t>(address >> 32);
        if (!id)
            id = 1;
        while (!used_.insert(id).second)
            if (++id == 0)
                id = 1;
        return id;
    }
};
inline void graph_identity_write(std::ostream& s, const std::string& id, const Format& f,
                                 const Context& c) {
    if (c.object_identity == ObjectIdentityEncoding::address32)
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, s, address_identity(id), c);
    else
        graph_string(s, id, f, c);
}
inline std::string graph_identity_read(std::istream& s, const Format& f, const Context& c) {
    if (c.read_graph_reference)
        return c.read_graph_reference(s, c);
    if (c.object_identity == ObjectIdentityEncoding::address32) {
        auto n = read_dispatch<std::uint32_t>(static_cast<ConfiguredFormats*>(nullptr), f, s, c);
        return n ? std::to_string(n) : std::string{};
    }
    return graph_string(s, f, c);
}
inline void graph_context(const Context& c) {
    if (!c.objects.empty() || !c.const_objects.empty() || !c.object_ids.empty() ||
        c.discover_object || c.resolve_object || c.write_tree_object || c.read_tree_object ||
        c.read_tree_value || c.write_graph_reference || c.read_graph_reference ||
        c.write_graph_value || c.read_graph_value || c.write_opaque_graph_reference)
        throw Error("graph requires an independent identity context");
}
inline const Name& graph_class_name(const CClassInfo& cls, const Context& c) {
    if (auto i = c.profiles.find(&cls); i != c.profiles.end()) {
        auto& p = cls.profile(i->second);
        if (p.serialized_class_name)
            return *p.serialized_class_name;
    }
    return cls.name();
}
inline const CClassInfo* graph_class(std::string_view name, const Format& f, const Context& c) {
    const CClassInfo* result = nullptr;
    for (auto p : class_registry()) {
        auto& n = graph_class_name(*p, c);
        if ((f.human_readable ? n.human : n.programmatic) == name) {
            if (result)
                throw Error("ambiguous serialized class name");
            result = p;
        }
    }
    return result;
}
struct GraphRecord {
    std::string cls, body;
};
using GraphIndices = memory::UnorderedMap<std::string, std::size_t>;
inline std::size_t graph_index(std::string_view id, const GraphIndices& indices) {
    auto i = indices.find(std::string(id));
    if (i == indices.end())
        throw Error("invalid graph identity");
    return i->second;
}
// Inspect only the built-in structural descriptor vocabulary, without invoking
// native getters, setters, migrations, or arbitrary custom value codecs.
// Formats opt in if their generic reader can delimit sequence items as well
// as named fields. Truly opaque fields are never guessed to be references.
using ReferenceConstraint = std::function<void(std::string_view, const CClassInfo&)>;
inline void scan_reference_value(std::istream&, const CType&, const Format&, const Context&,
                                 const ReferenceConstraint&);
inline void scan_reference_fields(std::istream& in, const CClassInfo& cls, const Format& f,
                                  const Context& c, const ReferenceConstraint& visit) {
    auto schema = fields(cls, c);
    auto opaque_context = c;
    opaque_context.max_string = c.max_graph_bytes;
    f.begin_read(in);
    std::size_t n = 0;
    while (auto key = f.next_field(in, c)) {
        if (n++ >= c.max_collection)
            throw Error("object field limit exceeded");
        auto value = f.read_generic(in, opaque_context);
        f.field_end_read(in);
        auto field = std::find_if(schema.begin(), schema.end(),
                                  [&](const auto& item) { return item.name == *key; });
        if (field == schema.end())
            continue;
        auto& type = field->adapter ? *field->adapter->type : field->property->type();
        std::istringstream body(value.render());
        auto scoped = field_context(f, c, cls, *field);
        scan_reference_value(body, type, f, scoped ? *scoped : c, visit);
    }
    f.end_read(in);
}
inline void scan_reference_value(std::istream& in, const CType& type, const Format& f,
                                 const Context& c, const ReferenceConstraint& visit) {
    if (type.kind() == TypeKind::pointer && type.class_accessor()) {
        auto id = graph_identity_read(in, f, c);
        if (!id.empty())
            visit(id, *type.referenced_class());
    } else if (type.kind() == TypeKind::object && type.class_accessor()) {
        if (f.inline_graph) {
            if (!f.tree_class_read ||
                graph_class(f.tree_class_read(in, c), f, c) != type.referenced_class())
                throw Error("incompatible embedded graph class");
        }
        scan_reference_fields(in, *type.referenced_class(), f, c.nested(), visit);
    } else if (type.element_type() &&
               (type.kind() == TypeKind::array || type.kind() == TypeKind::sequence ||
                type.kind() == TypeKind::optional)) {
        auto child = c.sequence_element();
        auto opaque_context = child;
        opaque_context.max_string = c.max_graph_bytes;
        auto sequence = sequence_reader(in, f,
                                        type.kind() == TypeKind::optional
                                            ? std::min<std::size_t>(1, c.max_collection)
                                            : c.max_collection,
                                        c);
        while (sequence.next()) {
            sequence.begin_item();
            auto value = f.read_generic(in, opaque_context);
            sequence.item();
            std::istringstream body(value.render());
            scan_reference_value(body, *type.element_type(), f, child, visit);
        }
        sequence.finish();
    }
}
inline memory::Vector<const CClassInfo*>
infer_unknown_bases(const memory::Vector<std::string>& names,
                    const memory::Vector<std::string>& bodies, const ObjectGraph& graph,
                    const memory::Vector<bool>& known, const Format& f, const Context& c,
                    const GraphIndices& indices) {
    auto n = names.size();
    memory::Vector<const CClassInfo*> bases(n), scanned(n);
    struct Population {
        memory::Vector<std::size_t> members;
        const CClassInfo* base = nullptr;
        bool hinted = false;
    };
    memory::UnorderedMap<std::string_view, std::size_t> groups;
    memory::Vector<Population> populations;
    memory::Vector<std::size_t> group_for(n);
    memory::Vector<std::size_t> work;
    for (std::size_t i = 0; i < n; ++i) {
        if (known[i]) {
            bases[i] = &graph.at(i).class_info();
            work.push_back(i);
            continue;
        }
        auto [it, inserted] = groups.emplace(names[i], populations.size());
        if (inserted) {
            Population group;
            group.base = c.unknown_base_for ? c.unknown_base_for(names[i]) : nullptr;
            group.hinted = bool(group.base);
            populations.push_back(std::move(group));
        }
        group_for[i] = it->second;
        populations[it->second].members.push_back(i);
    }
    auto narrow = [&](Population& group, const CClassInfo& expected, std::string_view name) {
        if (group.base && group.base->is_a(expected))
            return;
        if (group.hinted || (group.base && !expected.is_a(*group.base)))
            throw Error("incompatible unknown class base constraints: " + std::string(name));
        group.base = &expected;
        for (auto i : group.members) {
            bases[i] = &expected;
            work.push_back(i);
        }
    };
    // Seed every member of explicitly hinted classes, not just the first
    // identity whose incoming references happen to be visited.
    for (auto& group : populations)
        if (group.base)
            for (auto i : group.members) {
                bases[i] = group.base;
                work.push_back(i);
            }
    if (!known[0] && c.unknown_root_base)
        narrow(populations[group_for[0]], *c.unknown_root_base, names[0]);
    auto constrain = [&](std::string_view id, const CClassInfo& expected) {
        auto i = graph_index(id, indices);
        if (known[i]) {
            if (!bases[i]->is_a(expected))
                throw Error("incompatible known object base constraint: " + names[i]);
            return;
        }
        narrow(populations[group_for[i]], expected, names[i]);
    };
    // Narrowing follows the finite single-inheritance hierarchy. All instances
    // of the same unresolved serialized class are revisited when a newly
    // discovered base adds a more specific schema.
    while (!work.empty()) {
        auto i = work.back();
        work.pop_back();
        if (scanned[i] == bases[i])
            continue;
        scanned[i] = bases[i];
        std::istringstream in(bodies[i]);
        scan_reference_fields(in, *bases[i], f, c, constrain);
    }
    return bases;
}
} // namespace detail
namespace detail {
inline std::string inline_class_name(const CObject& object, const Format& f, const Context& c,
                                     bool original) {
    const auto& cls = object.class_info();
    if (c.allow_graph_class && !c.allow_graph_class(cls))
        throw Error("rejected graph class");
    if (auto data = object.generic_data(); data && data->unknown_class_name) {
        if (!original || c.unknown_classes != UnknownClassPolicy::preserve)
            throw Error("unresolved class requires original graph preservation");
        auto& base = data->unknown_base ? *data->unknown_base : cls;
        if ((c.allow_graph_class && !c.allow_unknown_graph_class) ||
            (c.allow_unknown_graph_class &&
             !c.allow_unknown_graph_class(*data->unknown_class_name, base)))
            throw Error("rejected unknown graph class");
        return std::string(*data->unknown_class_name);
    }
    const auto& names = graph_class_name(cls, c);
    auto name = f.human_readable ? names.human : names.programmatic;
    if (graph_class(name, f, c) != &cls)
        throw Error("ambiguous or unregistered graph class");
    return std::string(name);
}
inline void write_inline_graph(std::ostream& s, const CObject& root, const Format& f,
                               const Context& options, const ObjectGraph* original) {
    Context c = options;
    c.require_original_graph_for_opaque = !original;
    if (!f.tree_class_write || !f.tree_class_read)
        throw Error("inline graph requires embedded class framing");
    AddressIdentity32 allocator;
    memory::UnorderedMap<const CObject*, std::string> ids;
    memory::UnorderedMap<std::string, const CObject*> by_id;
    memory::UnorderedSet<const CObject*> emitted, embedded;
    auto retain = [&](const CObject* node, const std::string& id) {
        allocator.reserve(address_identity(id));
        if (node) {
            if (!ids.emplace(node, id).second || !by_id.emplace(id, node).second)
                throw Error("duplicate retained graph identity");
        }
    };
    if (original) {
        if (original->identity_encoding() != c.object_identity)
            throw Error("original graph requires its identity encoding");
        for (std::size_t i = 0; i < original->size(); ++i)
            retain(&original->at(i), original->identity(i));
    }
    std::uint32_t next_sequence = 1;
    auto identity = [&](const CObject& object) -> std::string {
        if (auto it = ids.find(&object); it != ids.end())
            return it->second;
        auto value = c.object_identity == ObjectIdentityEncoding::address32
                         ? allocator.assign(reinterpret_cast<std::uintptr_t>(&object))
                         : allocator.assign(next_sequence);
        if (c.object_identity == ObjectIdentityEncoding::sequential)
            next_sequence = value == UINT32_MAX ? 1 : value + 1;
        auto id = std::to_string(value);
        ids.emplace(&object, id);
        by_id.emplace(id, &object);
        return id;
    };
    c.discover_object = identity;
    auto write_node = [&](std::ostream& out, const CObject* object, const Context& child,
                          bool root_node, std::string_view opaque_spelling = {},
                          bool has_separator = false) {
        if (!object) {
            f.inline_graph->write_reference(out, {}, child);
            return;
        }
        if (embedded.contains(object))
            throw Error("graph cannot reference an embedded value object");
        auto name = inline_class_name(*object, f, child, original != nullptr);
        auto id = identity(*object);
        if (opaque_spelling.empty())
            f.inline_graph->write_reference(out, {name, id}, child);
        else
            literal(out, opaque_spelling);
        if (!emitted.insert(object).second)
            return;
        if (emitted.size() > child.max_collection || !object->class_info().constructible())
            throw Error("graph node limit exceeded or nonconstructible class");
        auto body_context = root_node ? child : child.nested();
        if (!has_separator)
            f.inline_graph->definition_separator(out);
        write_object(out, *object, f, body_context);
    };
    c.write_graph_reference = [&](std::ostream& out, const CObject* object, const Context& child) {
        write_node(out, object, child, false);
    };
    c.write_graph_value = [&](std::ostream& out, const CObject& value, const Context& child) {
        if (ids.contains(&value) || !embedded.insert(&value).second)
            throw Error("graph cannot alias an embedded value object");
        auto name = inline_class_name(value, f, child, original != nullptr);
        f.tree_class_write(out, name, child);
        write_object(out, value, f, child);
    };
    c.write_opaque_graph_reference = [&](std::ostream& out, const InlineGraphReference& ref,
                                         std::string_view spelling, bool has_separator,
                                         const Context& child) {
        auto it = by_id.find(ref.identity);
        if (!original || it == by_id.end() ||
            inline_class_name(*it->second, f, child, true) != ref.name)
            throw Error("unresolved opaque graph reference");
        write_node(out, it->second, child, false, spelling, has_separator);
    };
    if (!s)
        throw Error("graph output stream is invalid");
    auto remaining = c.max_graph_bytes;
    std::stringbuf buffer;
    LimitedOutput bounded(&buffer, remaining);
    std::ostream out(&bounded);
    write_node(out, &root, c, true);
    if (f.tree_finish_write)
        f.tree_finish_write(out);
    if (!out)
        throw Error("graph write failed or byte budget exceeded");
    literal(s, buffer.str());
}
} // namespace detail
inline void write_graph_impl(std::ostream& s, const CObject& root, const Format& f,
                             const Context& options, const ObjectGraph* original) {
    detail::check_format(f);
    detail::graph_context(options);
    if (f.inline_graph) {
        detail::write_inline_graph(s, root, f, options, original);
        return;
    }
    if (f.sequence_has_item)
        throw Error("count-free format needs an inline graph envelope");
    Context c = options;
    c.require_original_graph_for_opaque = !original;
    memory::Vector<const CObject*> nodes;
    memory::Vector<std::string> identity_order;
    memory::UnorderedMap<const CObject*, std::string> ids;
    detail::AddressIdentity32 address_ids;
    auto append = [&](const CObject& o, std::string id) {
        if (nodes.size() >= c.max_collection)
            throw Error("graph node limit exceeded");
        nodes.push_back(&o);
        identity_order.push_back(id);
        ids.emplace(&o, id);
        return id;
    };
    c.discover_object = [&](const CObject& o) {
        if (auto it = ids.find(&o); it != ids.end())
            return it->second;
        auto id = c.object_identity == ObjectIdentityEncoding::address32
                      ? std::to_string(address_ids.assign(reinterpret_cast<std::uintptr_t>(&o)))
                      : detail::graph_id(nodes.size());
        return append(o, std::move(id));
    };
    if (original) {
        if (original->identity_encoding() != c.object_identity)
            throw Error("original graph requires its identity encoding");
        for (std::size_t i = 0; i < original->size(); ++i) {
            auto id = original->identity(i);
            if (c.object_identity == ObjectIdentityEncoding::address32)
                address_ids.reserve(detail::address_identity(id));
            append(original->at(i), std::move(id));
        }
    }
    c.discover_object(root);
    memory::Vector<detail::GraphRecord> records;
    auto remaining = c.max_graph_bytes;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        auto* node = nodes[i];
        auto& cls = node->class_info();
        if (!cls.constructible() || (c.allow_graph_class && !c.allow_graph_class(cls)))
            throw Error("nonconstructible or rejected graph class");
        auto& names = detail::graph_class_name(cls, c);
        std::string name(f.human_readable ? names.human : names.programmatic);
        if (auto data = node->generic_data();
            data && (!data->properties.empty() || data->unknown_class_name)) {
            if (!original)
                throw Error("opaque graph fields require the original ObjectGraph identity order");
            if (data->unknown_class_name) {
                if (data->format != f.id)
                    throw Error("unknown object requires original format");
                name = *data->unknown_class_name;
                auto& base =
                    data->unknown_base ? *data->unknown_base : (cls.parent() ? *cls.parent() : cls);
                if ((c.allow_graph_class && !c.allow_unknown_graph_class) ||
                    (c.allow_unknown_graph_class && !c.allow_unknown_graph_class(name, base)))
                    throw Error("rejected unknown class");
            }
        } else if (detail::graph_class(name, f, c) != &cls)
            throw Error("ambiguous or unregistered graph class");
        if (name.size() > remaining || name.size() > c.max_string)
            throw Error("graph class name limit exceeded");
        remaining -= name.size();
        std::stringbuf buffer;
        detail::LimitedOutput bounded(&buffer, remaining);
        std::ostream payload(&bounded);
        write_object(payload, *node, f, c);
        records.push_back({std::move(name), buffer.str()});
    }
    if (!s)
        throw Error("graph output stream is invalid");
    remaining = c.max_graph_bytes;
    detail::LimitedOutput bounded(s.rdbuf(), remaining);
    std::ostream out(&bounded);
    f.begin_write(out);
    f.field_write(out, "Classes");
    f.sequence_begin_write(out, records.size());
    for (auto& record : records) {
        detail::graph_string(out, record.cls, f, c);
        f.sequence_item_write(out);
    }
    f.sequence_end_write(out);
    f.field_end_write(out);
    if (c.object_identity == ObjectIdentityEncoding::address32) {
        f.field_write(out, "Identities");
        f.sequence_begin_write(out, identity_order.size());
        for (auto& id : identity_order) {
            detail::graph_identity_write(out, id, f, c);
            f.sequence_item_write(out);
        }
        f.sequence_end_write(out);
        f.field_end_write(out);
    }
    f.field_write(out, "Objects");
    f.sequence_begin_write(out, records.size());
    for (auto& record : records) {
        detail::literal(out, record.body);
        f.sequence_item_write(out);
    }
    f.sequence_end_write(out);
    f.field_end_write(out);
    f.end_write(out);
    if (!out)
        throw Error("graph write failed or byte budget exceeded");
}
inline void write_graph(std::ostream& s, const CObject& root, const Format& f,
                        const Context& options = {}) {
    write_graph_impl(s, root, f, options, nullptr);
}
// Explicit original-document export: keep the source identity context for
// opaque values and nodes reachable only through those values. For normal
// saves, use the root overload to allocate fresh traversal identities.
inline void write_graph(std::ostream& s, const ObjectGraph& graph, const Format& f,
                        const Context& options = {}) {
    write_graph_impl(s, graph.root(), f, options, &graph);
}
inline ObjectGraph read_graph(std::istream& s, const Format& f, const Context& options = {}) {
    detail::check_format(f);
    detail::graph_context(options);
    if (f.sequence_has_item && !f.inline_graph)
        throw Error("count-free format needs an inline graph envelope");
    Context c = options;
    if (!s)
        throw Error("graph input stream is invalid");
    detail::LimitedInput bounded(s.rdbuf(), c.max_graph_bytes);
    std::istream in(&bounded);
    memory::Vector<InlineGraphRecord> inline_records;
    std::size_t n;
    if (f.inline_graph) {
        inline_records = f.inline_graph->read_document(in, c);
        n = inline_records.size();
    } else {
        f.begin_read(in);
        f.field_read(in, "Classes");
        n = f.sequence_begin_read(in);
    }
    if (!n || n > c.max_collection)
        throw Error("invalid graph node count");
    ObjectGraph result;
    result.nodes_.resize(n);
    result.encoding_ = c.object_identity;
    result.identities_.resize(n);
    detail::GraphIndices indices;
    memory::Vector<std::string> names(n);
    bool opaque = false;
    struct Snapshot {
        CObject* object;
        const CProperty* property;
        std::any value;
    };
    memory::Vector<Snapshot> initial;
    auto install = [&](std::size_t i, std::shared_ptr<CObject> obj) {
        result.nodes_[i] = std::move(obj);
        for (auto p : result.nodes_[i]->class_info().properties())
            initial.push_back(
                {result.nodes_[i].get(), p, p->type().copy_value(p->address(*result.nodes_[i]))});
        c.bind(result.identities_[i], *result.nodes_[i]);
    };
    if (f.inline_graph) {
        for (std::size_t i = 0; i < n; ++i) {
            names[i] = std::move(inline_records[i].reference.name);
            result.identities_[i] = std::move(inline_records[i].reference.identity);
            (void)detail::address_identity(result.identities_[i]);
        }
    } else {
        for (std::size_t i = 0; i < n; ++i) {
            names[i] = detail::graph_string(in, f, c);
            f.sequence_item_read(in);
        }
        f.sequence_end_read(in);
        f.field_end_read(in);
        if (c.object_identity == ObjectIdentityEncoding::address32) {
            f.field_read(in, "Identities");
            if (f.sequence_begin_read(in) != n)
                throw Error("graph identity count mismatch");
            for (auto& id : result.identities_) {
                id = detail::graph_identity_read(in, f, c);
                f.sequence_item_read(in);
            }
            f.sequence_end_read(in);
            f.field_end_read(in);
        } else
            for (std::size_t i = 0; i < n; ++i)
                result.identities_[i] = detail::graph_id(i);
    }
    for (std::size_t i = 0; i < n; ++i)
        if (result.identities_[i].empty() || !indices.emplace(result.identities_[i], i).second)
            throw Error("duplicate or zero graph identity");
    // Check the body count before invoking application code, including the
    // optional definition loader. Definitions are not inferred from instance bytes.
    if (f.inline_graph) {
        c.read_graph_reference = [&](std::istream& stream, const Context& child) {
            auto ref = f.inline_graph->read_reference(stream, child);
            if (!ref.identity.empty() &&
                names[detail::graph_index(ref.identity, indices)] != ref.name)
                throw Error("conflicting class labels for graph identity");
            return ref.identity;
        };
        c.read_graph_value = [&](std::istream& stream, CObject& value, const Context& child) {
            if (!f.tree_class_read || detail::graph_class(f.tree_class_read(stream, child), f,
                                                          child) != &value.class_info())
                throw Error("incompatible embedded graph class");
            read_object(stream, value, f, child);
        };
    } else {
        f.field_read(in, "Objects");
        if (f.sequence_begin_read(in) != n)
            throw Error("graph body count mismatch");
    }
    if (c.load_graph_class) {
        memory::UnorderedSet<std::string> requested;
        for (auto& name : names)
            if (!detail::graph_class(name, f, c) && requested.insert(name).second)
                c.load_graph_class(name, f);
    }
    // Resolve again after registration (including aliases introduced by a loader).
    // Validate every known class before invoking any native factory.
    // Unknown placeholders are authorized after inference.
    memory::Vector<const CClassInfo*> classes(n);
    for (std::size_t i = 0; i < n; ++i) {
        auto cls = detail::graph_class(names[i], f, c);
        classes[i] = cls;
        if (cls) {
            if (!cls->constructible() || (c.allow_graph_class && !c.allow_graph_class(*cls)))
                throw Error("nonconstructible or rejected graph class: " + names[i]);
        } else {
            if (c.unknown_classes != UnknownClassPolicy::preserve || !f.read_generic)
                throw Error("unknown graph class: " + names[i]);
            opaque = true;
        }
    }
    for (std::size_t i = 0; i < n; ++i)
        if (classes[i])
            install(i, memory::share(classes[i]->create()));
    memory::Vector<const CClassInfo*> inferred;
    auto placeholder = [&](std::size_t i, const CClassInfo& expected) -> CObject* {
        if (result.nodes_[i]) {
            if (!result.nodes_[i]->class_info().is_a(expected))
                throw Error("incompatible unknown object reference");
            return result.nodes_[i].get();
        }
        auto base = !inferred.empty()
                        ? inferred[i]
                        : (c.unknown_base_for ? c.unknown_base_for(names[i]) : nullptr);
        if (!base)
            base = &expected;
        if (!base->is_a(expected))
            throw Error("incompatible unknown base hint");
        if ((c.allow_graph_class && !c.allow_unknown_graph_class) ||
            (c.allow_unknown_graph_class && !c.allow_unknown_graph_class(names[i], *base)))
            throw Error("rejected unknown graph class: " + names[i]);
        auto obj = memory::share(::lo6rs::detail::make_unknown(*base));
        if (!obj->class_info().is_a(expected) ||
            (c.allow_graph_class && !c.allow_graph_class(obj->class_info())))
            throw Error("rejected unknown placeholder");
        auto data = std::make_unique<GenericData>();
        data->format = f.id;
        data->unknown_class_name = names[i];
        data->unknown_base = base;
        obj->replace_generic_data(std::move(data));
        install(i, std::move(obj));
        return result.nodes_[i].get();
    };
    if (opaque)
        c.resolve_object = [&](std::string_view id, const CClassInfo& expected) {
            return placeholder(detail::graph_index(id, indices), expected);
        };
    try {
        if (!opaque && !f.inline_graph) {
            for (std::size_t i = 0; i < n; ++i) {
                read_object(in, result.at(i), f, c);
                f.sequence_item_read(in);
            }
        } else {
            memory::Vector<std::string> bodies;
            auto body_context = c;
            body_context.max_string = c.max_graph_bytes;
            for (std::size_t i = 0; i < n; ++i) {
                if (f.inline_graph)
                    bodies.push_back(std::move(inline_records[i].body));
                else {
                    bodies.push_back(f.read_generic(in, body_context).render());
                    f.sequence_item_read(in);
                }
            }
            if (opaque && f.generic_reference_scan) {
                if (!f.next_field)
                    throw Error("generic reference scan requires named field support");
                memory::Vector<bool> known(n);
                for (std::size_t i = 0; i < n; ++i)
                    known[i] = bool(result.nodes_[i]);
                inferred = detail::infer_unknown_bases(names, bodies, result, known, f, c, indices);
            }
            if (!result.nodes_[0])
                placeholder(0, c.unknown_root_base ? *c.unknown_root_base
                                                   : CObject::static_class_info());
            memory::Vector<bool> done(n);
            auto parse = [&](std::size_t i) {
                std::istringstream body(bodies[i]);
                read_object(body, result.at(i), f, c);
                if (f.complete_generic_value) {
                    if (!f.complete_generic_value(body))
                        throw Error("trailing graph object data");
                } else {
                    body >> std::ws;
                    if (body.peek() != EOF)
                        throw Error("trailing graph object data");
                }
                done[i] = true;
            };
            for (std::size_t i = 0; i < n; ++i)
                if (result.nodes_[i] && !result.nodes_[i]->generic_data())
                    parse(i);
            for (;;) {
                bool progress = false;
                for (std::size_t i = 0; i < n; ++i)
                    if (!done[i] && result.nodes_[i]) {
                        parse(i);
                        progress = true;
                    }
                if (!progress)
                    break;
            }
            for (std::size_t i = 0; i < n; ++i)
                if (!done[i]) {
                    if (!result.nodes_[i])
                        placeholder(i, CObject::static_class_info());
                    parse(i);
                }
        }
        if (!f.inline_graph) {
            f.sequence_end_read(in);
            f.field_end_read(in);
            f.end_read(in);
        }
        if (in.bad() || in.fail())
            throw Error("graph read failed or byte budget exceeded");
        result.finalize_unknown_definitions(f, c);
    } catch (...) {
        // Continue restoring independent properties even if a native setter
        // fails. In particular, later snapshots may break owning graph cycles.
        bool rollback_failed = false;
        for (auto i = initial.rbegin(); i != initial.rend(); ++i) {
            try {
                i->property->restore(*i->object, i->value);
            } catch (...) {
                rollback_failed = true;
            }
        }
        if (rollback_failed)
            std::throw_with_nested(Error("graph rollback failed: native assignment threw"));
        throw;
    }
    return result;
}
} // namespace lo6rs::serialization
