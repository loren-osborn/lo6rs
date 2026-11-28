#pragma once
#include <lo6rs/reflection.hpp>
#include <lo6rs/runtime_value.hpp>
#include <unordered_set>
namespace lo6rs::serialization {
inline void Context::select(const CClassInfo& cls, std::string name) {
    (void)cls.profile(name);
    profiles[&cls] = std::move(name);
}
namespace detail {
struct BoundField {
    const CProperty* property;
    const CSerializedField* adapter;
    std::string_view name;
};
inline memory::Vector<BoundField> fields(const CClassInfo& cls, const Context& c) {
    auto result = cls.parent() ? fields(*cls.parent(), c) : memory::Vector<BoundField>{};
    if (auto i = c.profiles.find(&cls); i != c.profiles.end()) {
        for (auto& f : cls.profile(i->second).fields) {
            if (f.custom_write)
                result.push_back({nullptr, &f, f.human});
            else
                result.push_back({&cls.property(f.property), nullptr, f.human});
        }
    } else
        for (auto& p : cls.own_properties())
            result.push_back({&p, nullptr, p.name().human});
    for (std::size_t i = 0; i < result.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (result[i].name == result[j].name)
                throw Error("conflicting serialized field names");
    return result;
}
// Avoid copying potentially large graph identity maps for ordinary formats.
inline std::optional<Context> field_context(const Format& f, const Context& c,
                                            const CClassInfo& owner, const BoundField& field) {
    if (!f.sequence_item_prefix_write && !f.sequence_item_prefix_read &&
        !f.sequence_begin_context_write && !f.sequence_begin_context_read &&
        !f.tree_class_context_write && !f.tree_class_context_read &&
        !f.tree_parameters_write && !f.tree_construct_read && !f.tree_embedded_parameters_read &&
        !f.tree_body_write && !f.tree_body_read)
        return std::nullopt;
    auto scoped = c;
    scoped.field = {&owner, field.property,
                    field.adapter ? field.adapter->type.get() : &field.property->type(),
                    field.name, 0};
    return scoped;
}
inline void check_format(const Format& f) {
    for (auto p : formats())
        if (p == &f)
            return;
    throw Error("format not configured");
}
} // namespace detail
// Common opaque-field operations for editors and scripting. The originating
// codec, not a guessed native type, determines the representation.
inline const Format& generic_format(std::string_view id) {
    for (auto f : formats())
        if (f->id == id && f->read_generic && f->write_generic)
            return *f;
    throw Error("generic fields unavailable for format");
}
inline GenericValue parse_generic_value(std::string_view value, const Format& f,
                                        const Context& c = {}) {
    detail::check_format(f);
    if (!f.read_generic || !f.write_generic)
        throw Error("generic fields unavailable for format");
    if (value.size() > c.max_string)
        throw Error("opaque value byte limit exceeded");
    std::ostringstream framed;
    framed << value;
    f.field_end_write(framed);
    std::istringstream in(framed.str());
    auto next = f.read_generic(in, c);
    f.field_end_read(in);
    in >> std::ws;
    if (in.peek() != EOF)
        throw Error("trailing generic value input");
    return next;
}
namespace detail {
// Value-only probing must not expose graph identities or invoke class loaders.
inline Context value_probe_context(const Context& c) {
    Context probe;
    probe.max_string = c.max_string;
    probe.max_collection = c.max_collection;
    probe.max_depth = c.max_depth;
    probe.max_graph_bytes = c.max_graph_bytes;
    probe.object_identity = c.object_identity;
    return probe;
}
inline std::any decode_generic_candidate(const CType& type, const GenericValue& sample,
                                         const Format& f, const Context& probe) {
    if (!f.complete_generic_value)
        throw Error("format cannot decode opaque values independently");
    std::istringstream in(sample.render());
    auto value = type.read_default(in, f, probe);
    type.validate_boxed(value);
    if (!f.complete_generic_value(in))
        throw Error("incomplete candidate decoding");
    return value;
}
} // namespace detail
// Stage a typed edit through the originating codec. The current opaque bytes
// and typed value change together, or neither changes. Decode the actual
// emitted representation so lossy codecs cannot leave stale typed state.
inline GenericProperty edited_promoted_property(const GenericProperty& field, const Format& f,
                                                const std::any& value, const Context& c = {}) {
    detail::check_format(f);
    if (!field.promoted || !f.complete_generic_value || !f.read_generic || !f.write_generic)
        throw std::invalid_argument("property has no promoted value for this format");
    auto probe = detail::value_probe_context(c);
    auto type = field.promoted->descriptor();
    RuntimeValue requested(type, value);
    std::ostringstream encoded;
    type->write(encoded, requested.address(), f, probe);
    auto captured = parse_generic_value(encoded.str(), f, probe);
    auto decoded = detail::decode_generic_candidate(*type, captured, f, probe);
    auto next = field;
    next.promoted = memory::make_shared<RuntimeValue>(type, decoded);
    next.value = std::move(captured);
    return next;
}
using GenericSnapshot = std::optional<GenericData>;
inline GenericSnapshot generic_snapshot(const CObject& object) {
    if (auto data = object.generic_data())
        return *data;
    return std::nullopt;
}
inline GenericSnapshot with_generic_added(const CObject& object, std::string_view key,
                                          std::string_view value, const Format* initial_format,
                                          const Context& c = {}) {
    if (key.empty() || key.size() > c.max_string)
        throw std::invalid_argument("invalid generic property name");
    for (auto p : object.class_info().properties())
        if (p->name().programmatic == key || p->name().human == key)
            throw std::invalid_argument("generic property collides with declared property");
    auto after = generic_snapshot(object);
    if (!after) {
        if (!initial_format || !initial_format->human_readable)
            throw Error("no configured human-readable generic format");
        detail::check_format(*initial_format);
        after.emplace();
        after->format = initial_format->id;
        for (auto& field : detail::fields(object.class_info(), c))
            after->schema.emplace_back(field.name);
        after->order = after->schema;
    }
    if (std::find(after->schema.begin(), after->schema.end(), key) != after->schema.end() ||
        std::find(after->order.begin(), after->order.end(), key) != after->order.end() ||
        std::any_of(after->properties.begin(), after->properties.end(),
                    [&](auto& p) { return p.key == key; }))
        throw std::invalid_argument("duplicate generic property name");
    auto next = parse_generic_value(value, generic_format(after->format), c);
    after->order.emplace_back(key);
    after->properties.emplace_back(key, std::move(next));
    return after;
}
inline GenericSnapshot with_generic_erased(const CObject& object, std::string_view key) {
    auto after = generic_snapshot(object);
    if (!after)
        throw std::out_of_range("unknown generic property");
    auto item = std::find_if(after->properties.begin(), after->properties.end(),
                             [&](auto& p) { return p.key == key; });
    if (item == after->properties.end())
        throw std::out_of_range("unknown generic property");
    after->properties.erase(item);
    std::erase_if(after->order, [&](auto& name) { return name == key; });
    if (after->layout)
        after->layout->fields.erase(memory::String(key));
    if (after->properties.empty() && !after->unknown_class_name)
        after.reset();
    return after;
}
inline void replace_generic_snapshot(CObject& object, const GenericSnapshot& data) {
    object.replace_generic_data(data ? std::make_unique<GenericData>(*data) : nullptr);
}
inline void write_object(std::ostream& s, const CObject& o, const Format& f,
                         const Context& c = {}) {
    detail::check_format(f);
    if (!c.max_depth)
        throw Error("object depth limit exceeded");
    auto fields = detail::fields(o.class_info(), c);
    const auto* generic = o.generic_data();
    if (generic && (!generic->properties.empty() || generic->unknown_class_name)) {
        if (c.require_original_graph_for_opaque)
            throw Error("opaque graph fields require the original ObjectGraph identity order");
        if (!f.write_generic || generic->format != f.id)
            throw Error("opaque properties require their original named-field format");
        memory::UnorderedSet<std::string_view> keys;
        for (auto& p : generic->properties) {
            if (p.key.empty())
                throw Error("empty generic property name");
            if (!keys.insert(p.key).second)
                throw Error("duplicate generic property: " + std::string(p.key));
            for (auto& field : fields)
                if (field.name == p.key)
                    throw Error("generic property collides with declared schema");
            for (auto declared : o.class_info().properties())
                if (declared->name().programmatic == std::string_view(p.key) ||
                    declared->name().human == std::string_view(p.key))
                    throw Error("generic property collides with declared property");
        }
    }
    if (generic && generic->unknown_class_name) {
        memory::Vector<memory::String> expected;
        for (auto& field : fields)
            expected.emplace_back(field.name);
        if (generic->schema != expected)
            throw Error("unknown object cannot change its original schema");
    }
    // Validate the exact number of emitted fields before touching the stream.
    // Unknown placeholders intentionally omit declared fields absent from the
    // original document; ordinary objects always emit their selected schema.
    std::size_t field_count = 0;
    auto count_field = [&](std::string_view name) {
        if (field_count >= c.max_collection)
            throw Error("object field limit exceeded");
        ++field_count;
        if (f.next_field && name.size() > c.max_string)
            throw Error("field name limit exceeded");
    };
    for (auto& field : fields)
        if (!generic || !generic->unknown_class_name ||
            std::find(generic->order.begin(), generic->order.end(), field.name) !=
                generic->order.end())
            count_field(field.name);
    if (generic)
        for (auto& p : generic->properties)
            count_field(p.key);
    memory::Vector<memory::String> schema;
    for (auto& field : fields)
        schema.emplace_back(field.name);
    const auto* layout = generic && generic->format == f.id && generic->schema == schema &&
                                 generic->layout && f.field_layout
                             ? &*generic->layout
                             : nullptr;
    auto start_field = [&](std::string_view name, std::string_view spelling, bool opaque) {
        if (layout) {
            auto it = layout->fields.find(memory::String(name));
            auto prefix = it == layout->fields.end() ? std::string_view("\n  ")
                                                     : std::string_view(it->second.prefix);
            if (!opaque && it != layout->fields.end())
                spelling = it->second.header;
            f.field_layout->field(s, name, prefix, spelling, c);
        } else if (opaque && f.write_preserved_header && !spelling.empty())
            f.write_preserved_header(s, name, spelling, c);
        else
            f.field_write(s, name);
    };
    auto end_field = [&] {
        if (layout)
            f.field_layout->field_end(s);
        else
            f.field_end_write(s);
    };
    auto write_field = [&](const detail::BoundField& field) {
        start_field(field.name, {}, false);
        auto scoped = detail::field_context(f, c, o.class_info(), field);
        const auto& field_options = scoped ? *scoped : c;
        if (field.adapter)
            field.adapter->custom_write(s, o, f, field_options);
        else
            field.property->type().write(s, field.property->address(o), f, field_options);
        end_field();
    };
    auto write_generic = [&](const GenericProperty& p) {
        start_field(p.key, p.header_spelling, true);
        f.write_generic(s, p.value, c);
        end_field();
    };
    if (layout)
        f.field_layout->begin(s);
    else
        f.begin_write(s);
    memory::Vector<bool> emitted(fields.size());
    memory::Vector<bool> opaque_emitted(generic ? generic->properties.size() : 0);
    if (generic && generic->format == f.id && generic->schema == schema) {
        for (auto& name : generic->order) {
            for (std::size_t i = 0; i < fields.size(); ++i)
                if (!emitted[i] && fields[i].name == name) {
                    write_field(fields[i]);
                    emitted[i] = true;
                }
            for (std::size_t i = 0; i < generic->properties.size(); ++i)
                if (!opaque_emitted[i] && generic->properties[i].key == name) {
                    write_generic(generic->properties[i]);
                    opaque_emitted[i] = true;
                }
        }
    }
    for (std::size_t i = 0; i < fields.size(); ++i)
        if (!emitted[i] && !(generic && generic->unknown_class_name))
            write_field(fields[i]);
    if (generic)
        for (std::size_t i = 0; i < generic->properties.size(); ++i)
            if (!opaque_emitted[i])
                write_generic(generic->properties[i]);
    if (layout)
        f.field_layout->end(s, layout->closing, c);
    else
        f.end_write(s);
    if (!s)
        throw Error("write failed");
}
namespace detail {
inline const Context& strict_read_options(const Context& options) {
    if (options.unknown_classes != UnknownClassPolicy::reject ||
        options.unknown_fields != UnknownFieldPolicy::reject ||
        options.unknown_fallback != UnknownFieldPolicy::reject ||
        options.promote_unknown_properties)
        throw Error("strict reconstruction does not accept recovery options");
    return options;
}
template <class... Bases> Context permissive_read_options(const Context& options) {
    (::lo6rs::detail::require_unknown_factory<Bases>(), ...);
    Context c = options;
    c.unknown_classes = UnknownClassPolicy::preserve;
    c.unknown_fields = UnknownFieldPolicy::preserve;
    return c;
}
} // namespace detail
inline void read_object(std::istream& s, CObject& o, const Format& f, const Context& c = {}) {
    detail::check_format(f);
    if (!c.max_depth)
        throw Error("object depth limit exceeded");
    auto fields = detail::fields(o.class_info(), c);
    memory::Vector<std::function<void()>> staged;
    staged.reserve(fields.size());
    auto stage = [&](const detail::BoundField& field) {
        auto scoped = detail::field_context(f, c, o.class_info(), field);
        const auto& field_options = scoped ? *scoped : c;
        if (field.adapter)
            staged.push_back(field.adapter->custom_stage(s, o, f, field_options));
        else {
            auto p = field.property;
            auto v = p->type().read_value(s, p->address(o), f, field_options);
            staged.push_back([p, &o, v = std::move(v)] { p->assign(o, v); });
        }
    };
    auto unknown_class =
        o.generic_data() ? o.generic_data()->unknown_class_name : std::optional<memory::String>{};
    auto unknown_base = o.generic_data() ? o.generic_data()->unknown_base : nullptr;
    if (!f.next_field && fields.size() > c.max_collection)
        throw Error("object field limit exceeded");
    auto field_policy = unknown_class ? UnknownFieldPolicy::preserve : c.unknown_fields;
    if (unknown_class && (!f.next_field || !f.read_generic))
        throw Error("unknown object requires a named-field format");
    std::unique_ptr<GenericData> generic;
    memory::Vector<GenericProperty> unknown;
    f.begin_read(s);
    if (f.next_field) {
        memory::Vector<bool> seen(fields.size());
        memory::Vector<memory::String> order;
        memory::UnorderedMap<std::string, bool> keys;
        auto next_header = [&]() -> std::optional<FieldHeader> {
            if (f.next_field_header)
                return f.next_field_header(s, c);
            auto key = f.next_field(s, c);
            if (!key)
                return std::nullopt;
            return FieldHeader{std::move(*key), {}};
        };
        std::optional<ObjectLayout> layout;
        if (f.field_layout && f.next_field_header &&
            (field_policy == UnknownFieldPolicy::preserve ||
             field_policy == UnknownFieldPolicy::delegate))
            layout.emplace();
        auto layout_budget = c.max_graph_bytes;
        for (;;) {
            std::string prefix;
            if (layout) {
                prefix = f.field_layout->read_space(s, layout_budget);
                layout_budget -= prefix.size();
            }
            auto header = next_header();
            if (!header) {
                if (layout)
                    layout->closing = std::move(prefix);
                break;
            }
            if (layout) {
                if (header->spelling.size() > layout_budget)
                    throw Error("field layout byte limit exceeded");
                layout_budget -= header->spelling.size();
                layout->fields.emplace(memory::String(header->key),
                                       FieldLayout{std::move(prefix), header->spelling});
            }
            auto* key = &header->key;
            if (order.size() >= c.max_collection)
                throw Error("object field limit exceeded");
            if (!keys.emplace(*key, true).second)
                throw Error("duplicate serialized field: " + *key);
            order.emplace_back(*key);
            auto i = std::find_if(fields.begin(), fields.end(),
                                  [&](auto& field) { return field.name == *key; });
            if (i != fields.end()) {
                seen[static_cast<std::size_t>(i - fields.begin())] = true;
                stage(*i);
            } else {
                if (field_policy == UnknownFieldPolicy::reject)
                    throw Error("unknown serialized field: " + *key);
                auto value = f.read_generic(s, c);
                if (field_policy != UnknownFieldPolicy::ignore)
                    unknown.push_back({*key, std::move(value), std::move(header->spelling)});
            }
            f.field_end_read(s);
        }
        for (std::size_t i = 0; i < fields.size(); ++i)
            if (!seen[i] && !unknown_class)
                throw Error("missing serialized field: " + std::string(fields[i].name));
        if (!unknown.empty() || unknown_class) {
            generic = std::make_unique<GenericData>();
            generic->format = f.id;
            generic->unknown_class_name = unknown_class;
            generic->unknown_base = unknown_base;
            generic->graph_identity_context = !c.read_tree_object &&
                (c.read_graph_reference || !c.objects.empty() || !c.const_objects.empty() ||
                 c.resolve_object);
            generic->order = std::move(order);
            generic->layout = std::move(layout);
            for (auto& field : fields)
                generic->schema.emplace_back(field.name);
        }
    } else
        for (auto& field : fields) {
            f.field_read(s, field.name);
            stage(field);
            f.field_end_read(s);
        }
    f.end_read(s);
    // Parse first, then commit. Generic values are installed only after the
    // native fields and delegated callbacks have succeeded.
    memory::Vector<std::pair<const CProperty*, std::any>> snapshots;
    for (auto p : o.class_info().properties())
        snapshots.emplace_back(p, p->type().copy_value(p->address(o)));
    auto previous = o.generic_data() ? std::make_unique<GenericData>(*o.generic_data()) : nullptr;
    try {
        for (auto& apply : staged)
            apply();
        for (auto& p : unknown) {
            auto policy = field_policy;
            if (policy == UnknownFieldPolicy::delegate) {
                if (o.handle_unknown_property(p.key, p.value))
                    continue;
                policy = c.unknown_fallback;
            }
            if (policy == UnknownFieldPolicy::preserve) {
                for (auto declared : o.class_info().properties())
                    if (declared->name().programmatic == std::string_view(p.key) ||
                        declared->name().human == std::string_view(p.key))
                        throw Error("generic property collides with declared property");
                generic->properties.push_back(std::move(p));
            } else if (policy != UnknownFieldPolicy::ignore)
                throw Error("unhandled unknown property: " + std::string(p.key));
        }
        for (auto p : o.class_info().properties())
            p->type().validate(p->address(o));
        if (generic && generic->properties.empty() && !generic->unknown_class_name)
            generic.reset();
        o.replace_generic_data(std::move(generic));
    } catch (...) {
        try {
            for (auto& [p, v] : snapshots)
                p->restore(o, v);
            o.replace_generic_data(std::move(previous));
        } catch (...) {
            throw Error("rollback failed: native assignment threw");
        }
        throw;
    }
}
// Inline objects always serialize the exact declared class. Indirect object
// references instead use the identity table and permit compatible subclasses.
template <class T, class F>
    requires std::derived_from<T, CObject> && std::default_initializable<T> &&
             std::copy_constructible<T> && std::is_copy_assignable_v<T>
struct Codec<T, F> {
    static void write(std::ostream& s, const T& v, const Context& c) {
        if (typeid(v) != typeid(T))
            throw Error("inline object type mismatch");
        if (c.max_depth < 2)
            throw Error("object depth limit exceeded");
        auto child = c;
        --child.max_depth;
        if (child.write_tree_object)
            child.write_tree_object(s, &v, child, &T::static_class_info());
        else if (child.write_graph_value)
            child.write_graph_value(s, v, child);
        else
            write_object(s, v, format<F>(), child);
    }
    static T read(std::istream& s, const Context& c) {
        if (c.max_depth < 2)
            throw Error("object depth limit exceeded");
        auto child = c;
        --child.max_depth;
        T v;
        if (child.read_tree_value)
            child.read_tree_value(s, v, child);
        else if (child.read_graph_value)
            child.read_graph_value(s, v, child);
        else
            read_object(s, v, format<F>(), child);
        return v;
    }
};
// Explicit loading entry points; the original Context-based API remains
// available for compatibility, including ignore/delegate policies.
inline void read_object_strict(std::istream& s, CObject& object, const Format& f,
                               const Context& options = {}) {
    if (object.generic_data() && object.generic_data()->unknown_class_name)
        throw Error("strict reconstruction requires an authoritative object class");
    read_object(s, object, f, detail::strict_read_options(options));
}
template <class... Bases>
void read_object_permissive(std::istream& s, CObject& object, const Format& f,
                            const Context& options = {}) {
    read_object(s, object, f, detail::permissive_read_options<Bases...>(options));
}
} // namespace lo6rs::serialization
namespace lo6rs {
template <class T>
    requires std::derived_from<T, CObject>
class CObjectType final : public NativeType<T> {
public:
    void visit_resource_references(const void* p,
                                   const ResourceReferenceVisitor& visit) const override {
        visit_owned_resource_references(*static_cast<const T*>(p), visit);
    }
    TypeKind kind() const noexcept override {
        return TypeKind::object;
    }
    const CObject* object_target(const void* p) const override {
        return static_cast<const T*>(p);
    }
    bool can_follow_unbound_object() const noexcept override {
        return true;
    }
    ClassAccessor class_accessor() const noexcept override {
        return &T::static_class_info;
    }
    const CObject* object_reference_from_value(const std::any& a, bool constant) const override {
        if (constant)
            return &std::any_cast<std::reference_wrapper<const T>>(a).get();
        return &std::any_cast<std::reference_wrapper<T>>(a).get();
    }
    void validate(const void* p) const override {
        auto& object = *static_cast<const T*>(p);
        if (typeid(object) != typeid(T))
            throw std::invalid_argument("inline object must have exact type");
        for (auto prop : object.class_info().properties())
            prop->type().validate(prop->address(object));
    }
};
template <class T>
    requires std::derived_from<T, CObject>
TypedType<T> object_type() {
    return make_type<CObjectType<T>>();
}
} // namespace lo6rs
