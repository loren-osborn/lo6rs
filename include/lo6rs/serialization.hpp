/** @file
 * @brief Reflected value/object serialization and compatibility profiles.
 *
 * This layer combines reflection metadata with format codecs while preserving
 * unknown data and transactional failure behavior required by reconstruction.
 */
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
// Do not allow a custom body to silently omit, repeat, or suppress a failure
// of the ordinary reflected reconstruction. Hooks are synchronous consumer code.
template <class Hook, class Reflected> void reflected_body(Hook&& hook, Reflected&& reflected) {
    bool invoked = false, repeated = false, completed = false;
    const std::function<void()> once = [&] {
        if (invoked) {
            repeated = true;
            throw Error("repeated reflected body");
        }
        invoked = true;
        reflected();
        completed = true;
    };
    hook(once);
    if (!completed || repeated)
        throw Error("custom object body must complete the reflected body exactly once");
}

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
        !f.tree_class_context_write && !f.tree_class_context_read && !f.tree_parameters_write &&
        !f.tree_construct_read && !f.tree_embedded_parameters_read && !f.tree_body_write &&
        !f.tree_body_read && !f.field_payload_write && !f.field_payload_read)
        return std::nullopt;
    auto scoped = c;
    scoped.field = {&owner, field.property,
                    field.adapter ? field.adapter->type.get() : &field.property->type(), field.name,
                    0};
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
// Stateful independent formats must explicitly identify the physical context
// on which opaque data depends. A constant key is valid if the format proves
// its opaque bytes are independent of its state.
inline std::optional<memory::String> opaque_context_key(const Format& f, const Context& c) {
    if (!f.opaque_context_key) {
        if (c.format_state.has_value())
            throw Error("stateful format has no opaque context identity");
        return std::nullopt;
    }
    auto key = f.opaque_context_key(c);
    if (key.size() > c.max_string || key.size() > c.max_graph_bytes)
        throw Error("opaque context identity limit exceeded");
    return memory::String(key);
}
inline void require_opaque_context(const GenericData& data, const Format& f, const Context& c) {
    if (data.format != f.id || data.opaque_context != opaque_context_key(f, c))
        throw Error("opaque data requires its originating format and physical context");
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
    probe.max_blob_bytes = c.max_blob_bytes;
    probe.object_identity = c.object_identity;
    probe.format_state = c.format_state;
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
// Bound the additional witness independently of the retained opaque input.
// A writer that exceeds the budget is a nonmatch, not a partial proof.
class CandidateOutput final : public std::streambuf {
    memory::String bytes_;
    std::size_t limit_;

protected:
    int_type overflow(int_type ch) override {
        if (!traits_type::eq_int_type(ch, traits_type::eof())) {
            if (bytes_.size() == limit_)
                throw Error("candidate evidence byte limit exceeded");
            bytes_.push_back(traits_type::to_char_type(ch));
        }
        return traits_type::not_eof(ch);
    }
    std::streamsize xsputn(const char* p, std::streamsize n) override {
        if (n < 0 || static_cast<std::size_t>(n) > limit_ - bytes_.size())
            throw Error("candidate evidence byte limit exceeded");
        bytes_.append(p, static_cast<std::size_t>(n));
        return n;
    }

public:
    explicit CandidateOutput(std::size_t limit) : limit_(limit) {}
    std::string_view bytes() const noexcept {
        return bytes_;
    }
};
inline bool candidate_matches(const RuntimeValue& value, const GenericValue& sample,
                              const Format& f, const Context& probe) {
    CandidateOutput buffer(std::min(probe.max_string, probe.max_graph_bytes));
    std::ostream out(&buffer);
    out.exceptions(std::ios::badbit); // propagate allocation failures and bound errors
    if (f.type == typeid(Text) || f.type == typeid(LegacyText))
        out.iword(exact_numeric_evidence_slot()) = 1;
    value.type().write(out, value.address(), f, probe);
    if (!out)
        return false;
    auto original = sample.render();
    return f.candidate_value_equivalent &&
           f.candidate_value_equivalent(value, original, buffer.bytes(), probe);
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
    if (dynamic_property_schema() && key == dynamic_section_name)
        throw std::invalid_argument("reserved dynamic property section");
    for (auto& p : object.dynamic_properties())
        if (p.key == key)
            throw std::invalid_argument("generic property collides with dynamic property");
    auto after = generic_snapshot(object);
    if (!after) {
        if (!initial_format || !initial_format->human_readable)
            throw Error("no configured human-readable generic format");
        detail::check_format(*initial_format);
        after.emplace();
        after->format = initial_format->id;
        after->opaque_context = opaque_context_key(*initial_format, c);
        for (auto& field : detail::fields(object.class_info(), c))
            after->schema.emplace_back(field.name);
        after->order = after->schema;
    }
    if (std::find(after->schema.begin(), after->schema.end(), key) != after->schema.end() ||
        std::find(after->order.begin(), after->order.end(), key) != after->order.end() ||
        std::any_of(after->properties.begin(), after->properties.end(),
                    [&](auto& p) { return p.key == key; }))
        throw std::invalid_argument("duplicate generic property name");
    auto& format = generic_format(after->format);
    require_opaque_context(*after, format, c);
    auto next = parse_generic_value(value, format, c);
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
namespace detail {
inline void write_dynamic_section(std::ostream& out, const CObject& object, const Format& f,
                                  const Context& c) {
    auto entries = object.dynamic_properties();
    if (entries.size() > c.max_collection || (!entries.empty() && c.max_collection < 3))
        throw Error("dynamic property collection limit exceeded");
    memory::Vector<const DynamicProperty*> sorted;
    for (auto& p : entries)
        sorted.push_back(&p);
    std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a->key < b->key; });
    auto entry = c.sequence_element();
    auto item = entry.sequence_element();
    sequence_begin(out, f, sorted.size(), c);
    std::size_t i = 0;
    for (auto p : sorted) {
        sequence_item_begin(out, f, c, i++);
        sequence_begin(out, f, 3, entry);
        sequence_item_begin(out, f, entry, 0);
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out, std::string(p->key), item);
        sequence_item_end(out, f, entry);
        sequence_item_begin(out, f, entry, 1);
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out, std::string(p->tag), item);
        sequence_item_end(out, f, entry);
        sequence_item_begin(out, f, entry, 2);
        p->value.type().write(out, p->value.address(), f, item);
        sequence_item_end(out, f, entry);
        sequence_end(out, f, entry);
        sequence_item_end(out, f, c);
    }
    sequence_end(out, f, c);
}
template <class Visit>
void read_dynamic_entries(std::istream& in, const Format& f, const Context& c, Visit visit) {
    auto schema = dynamic_property_schema();
    if (!schema)
        throw Error("dynamic property mode disabled");
    auto entry = c.sequence_element();
    auto item = entry.sequence_element();
    auto outer = sequence_reader(in, f, c.max_collection, c);
    memory::UnorderedSet<memory::String> keys;
    while (outer.next()) {
        outer.begin_item();
        if (c.max_collection < 3)
            throw Error("dynamic property entry limit exceeded");
        auto triple = sequence_reader(in, f, 3, entry);
        auto string_item = [&] {
            if (!triple.next())
                throw Error("missing dynamic property entry item");
            triple.begin_item();
            auto value =
                read_dispatch<std::string>(static_cast<ConfiguredFormats*>(nullptr), f, in, item);
            triple.item();
            return value;
        };
        auto key = string_item();
        auto tag = string_item();
        if (key.empty() || key == dynamic_section_name || !keys.insert(memory::String(key)).second)
            throw Error("invalid or duplicate dynamic property name");
        auto type = schema->find(tag);
        if (!type)
            throw Error("unregistered dynamic property type: " + tag);
        if (!triple.next())
            throw Error("missing dynamic property value");
        triple.begin_item();
        visit(key, tag, *type->type, item);
        triple.item();
        triple.finish();
        outer.item();
    }
    outer.finish();
}
inline DynamicPropertyBag read_dynamic_section(std::istream& in, const Format& f,
                                               const Context& c) {
    DynamicPropertyBag bag;
    read_dynamic_entries(in, f, c,
                         [&](auto& key, auto& tag, const CType& type, const Context& item) {
                             bag.add(key, tag, type.read_default(in, f, item));
                         });
    return bag;
}
inline void check_dynamic_schema(const CClassInfo& cls, const memory::Vector<BoundField>& fields) {
    if (!dynamic_property_schema())
        return;
    for (auto& field : fields)
        if (field.name == dynamic_section_name)
            throw Error("declared field uses reserved dynamic section name");
    for (auto p : cls.properties())
        if (p->name().programmatic == dynamic_section_name ||
            p->name().human == dynamic_section_name)
            throw Error("declared property uses reserved dynamic section name");
}
} // namespace detail
inline void write_object(std::ostream& s, const CObject& o, const Format& f,
                         const Context& c = {}) {
    detail::check_format(f);
    if (!c.max_depth)
        throw Error("object depth limit exceeded");
    auto fields = detail::fields(o.class_info(), c);
    auto* binary = f.type == typeid(Binary) ? c.binary_document : nullptr;
    if (binary)
        binary->register_object(o.class_info(), c);
    detail::check_dynamic_schema(o.class_info(), fields);
    const bool dynamic_section =
        dynamic_property_schema() && (!f.next_field || !o.dynamic_properties().empty());
    const auto* generic = o.generic_data();
    const bool binary_opaque = binary && generic && binary->accepts_opaque(*generic);
    if (generic && generic->stream_provenance && !binary_opaque)
        throw Error("incompatible opaque stream provenance");
    const auto* binary_order = binary ? binary->write_order(o, c) : nullptr;
    if (binary_opaque && !binary_order && !generic->properties.empty())
        throw Error("opaque binary fields require their retained class layout");
    if (generic && (!generic->properties.empty() || generic->unknown_class_name)) {
        if (!binary_opaque && c.stream_values && !c.stream_values->preserves_opaque_values())
            throw Error("opaque values require their original stream components");
        if (c.require_original_graph_for_opaque)
            throw Error("opaque graph fields require the original ObjectGraph identity order");
        if (!binary_opaque) {
            if (!f.write_generic || generic->format != f.id)
                throw Error("opaque properties require their original named-field format");
            require_opaque_context(*generic, f, c);
        }
        memory::UnorderedSet<std::string_view> keys;
        for (auto& p : generic->properties) {
            if (dynamic_property_schema() && p.key == dynamic_section_name)
                throw Error("opaque field uses reserved dynamic section name");
            for (auto& entry : o.dynamic_properties())
                if (entry.key == p.key)
                    throw Error("opaque field collides with dynamic property");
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
    if (dynamic_section)
        count_field(dynamic_section_name);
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
            if (it == layout->fields.end() && f.field_layout->new_field && spelling.empty()) {
                f.field_layout->new_field(s, name);
                return;
            }
            auto prefix = it == layout->fields.end() ? std::string_view("\n  ")
                                                     : std::string_view(it->second.prefix);
            if (!opaque && it != layout->fields.end())
                spelling = it->second.header;
            f.field_layout->field(s, name, prefix, spelling, c);
        } else if (opaque && f.write_preserved_header && !spelling.empty())
            f.write_preserved_header(s, name, spelling, c);
        else if (f.type == typeid(Text) && c.stream_text_syntax)
            detail::text_object_field(s, name, c);
        else
            f.field_write(s, name);
    };
    auto end_field = [&] {
        if (layout)
            f.field_layout->field_end(s);
        else if (f.type == typeid(Text) && c.stream_text_syntax)
            detail::put(s, detail::text_syntax(c).separator);
        else
            f.field_end_write(s);
    };
    auto write_field = [&](const detail::BoundField& field) {
        start_field(field.name, {}, false);
        auto scoped = detail::field_context(f, c, o.class_info(), field);
        const auto& field_options = scoped ? *scoped : c;
        auto write = [&](std::ostream& target) {
            auto value = [&] {
                if (field.adapter)
                    field.adapter->custom_write(target, o, f, field_options);
                else
                    field.property->type().write(target, field.property->address(o), f,
                                                 field_options);
            };
            if (f.field_payload_write)
                detail::reflected_body(
                    [&](const auto& next) { f.field_payload_write(target, field_options, next); },
                    value);
            else
                value();
        };
        if (binary)
            binary->write_payload(s, c, write);
        else
            write(s);
        end_field();
    };
    auto write_generic = [&](const GenericProperty& p) {
        start_field(p.key, p.header_spelling, true);
        if (binary_opaque) {
            if (p.value.kind != GenericValue::Kind::fragment || !p.value.children.empty() ||
                p.promoted)
                throw Error("invalid opaque binary field representation");
            binary->write_payload(s, c, [&](std::ostream& target) {
                detail::literal(target, std::string_view(p.value.spelling));
            });
        } else
            f.write_generic(s, p.value, c);
        end_field();
    };
    if (layout)
        f.field_layout->begin(s);
    else if (f.type == typeid(Text) && c.stream_text_syntax)
        detail::text_object_begin(s, c);
    else
        f.begin_write(s);
    memory::Vector<bool> emitted(fields.size());
    memory::Vector<bool> opaque_emitted(generic ? generic->properties.size() : 0);
    if (binary_order) {
        // An original dictionary layout describes all instances of a class.
        // Every position must be supplied by a native or retained field, and
        // no edited native field may silently disappear from the old layout.
        for (const auto& name : *binary_order) {
            bool found = false;
            for (std::size_t i = 0; i < fields.size(); ++i)
                if (!emitted[i] && fields[i].name == name) {
                    write_field(fields[i]);
                    emitted[i] = true;
                    found = true;
                    break;
                }
            if (!found && binary_opaque)
                for (std::size_t i = 0; i < generic->properties.size(); ++i)
                    if (!opaque_emitted[i] &&
                        std::string_view(generic->properties[i].key) == std::string_view(name)) {
                        write_generic(generic->properties[i]);
                        opaque_emitted[i] = true;
                        found = true;
                        break;
                    }
            if (!found)
                throw Error("missing retained binary field: " + name);
        }
        if (std::find(emitted.begin(), emitted.end(), false) != emitted.end() ||
            std::find(opaque_emitted.begin(), opaque_emitted.end(), false) != opaque_emitted.end())
            throw Error("cannot change retained binary class layout");
    } else if (generic && generic->format == f.id && generic->schema == schema) {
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
    if (dynamic_section) {
        start_field(dynamic_section_name, {}, false);
        if (binary)
            binary->write_payload(s, c, [&](std::ostream& target) {
                detail::write_dynamic_section(target, o, f, c);
            });
        else
            detail::write_dynamic_section(s, o, f, c);
        end_field();
    }
    if (layout)
        f.field_layout->end(s, layout->closing, c);
    else if (f.type == typeid(Text) && c.stream_text_syntax)
        detail::text_object_end(s, c);
    else
        f.end_write(s);
    if (!s)
        throw Error("write failed");
}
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
        case TypeKind::associative:
            return remaining > 2 && value_candidate(*type.key_type(), remaining - 2) &&
                   value_candidate(*type.mapped_type(), remaining - 2);
        default:
            return !type.element_type() || value_candidate(*type.element_type(), remaining - 1);
        }
    }
    static std::shared_ptr<const RuntimeValue> decode_candidate(const TypePtr& type,
                                                                const GenericValue& sample,
                                                                const Format& f,
                                                                const Context& probe) {
        if (!type->supports_owned_value())
            return {};
        std::any decoded;
        try {
            decoded = detail::decode_generic_candidate(*type, sample, f, probe);
        } catch (const Error&) {
            return {};
        } catch (const std::invalid_argument&) {
            return {};
        } catch (const std::out_of_range&) {
            return {};
        }
        // Construct once: promotion retains exactly the value that was proved.
        // Native lifetime failures are not codec mismatches.
        auto value = memory::make_shared<RuntimeValue>(type, decoded);
        try {
            if (detail::candidate_matches(*value, sample, f, probe))
                return value;
        } catch (const Error&) {
        } catch (const std::invalid_argument&) {
        } catch (const std::out_of_range&) {
        }
        return {};
    }
    static RecoveredMetadata recover_metadata(const CUnknownPropertySet& definition,
                                              const CUnknownProperty* property, const Format& f,
                                              const Context& c, std::size_t& remaining) {
        RecoveredMetadata result;
        if (!c.capture_unknown_metadata)
            return result;
        auto values = c.capture_unknown_metadata(definition, property, f);
        if (values.size() > c.max_collection)
            throw Error("metadata entry limit exceeded");
        memory::UnorderedMap<std::string_view, std::size_t> counts;
        for (auto& value : values) {
            if (value.key.size() > c.max_string || value.key.size() > remaining)
                throw Error("metadata key limit exceeded");
            remaining -= value.key.size();
            if (value.bytes.size() > c.max_string || value.bytes.size() > remaining)
                throw Error("metadata value byte limit exceeded");
            remaining -= value.bytes.size();
            ++counts[value.key];
        }
        const auto target = property ? MetadataTarget::property : MetadataTarget::class_definition;
        auto probe = value_probe_context(c);
        result.reserve(values.size());
        for (auto& value : values) {
            // Resolve duplicate keys before moving/copying their backing strings.
            CRecoveredMetadata entry{value, RecoveredMetadataStatus::unsupported_encoding,
                                     std::nullopt};
            auto type = metadata_schema().find(value.key, target);
            if (counts.at(value.key) != 1)
                entry.status = RecoveredMetadataStatus::duplicate_key;
            else if (!type)
                entry.status = RecoveredMetadataStatus::unknown_key;
            else if (value.interpreted.has_value() ||
                     (f.complete_generic_value && f.read_generic && f.write_generic &&
                      value_candidate(*type->type, c.max_depth))) {
                try {
                    auto interpreted =
                        value.interpreted.has_value()
                            ? value.interpreted
                            : decode_generic_candidate(*type->type,
                                                       parse_generic_value(value.bytes, f, probe),
                                                       f, probe);
                    type->type->validate_boxed(interpreted);
                    entry.validated =
                        MetadataValue{value.key, type->type->copy_boxed(interpreted), type->type};
                    entry.status = RecoveredMetadataStatus::valid;
                } catch (const Error&) {
                    entry.status = RecoveredMetadataStatus::invalid_value;
                } catch (const std::invalid_argument&) {
                    entry.status = RecoveredMetadataStatus::invalid_value;
                } catch (const std::out_of_range&) {
                    entry.status = RecoveredMetadataStatus::invalid_value;
                } catch (const std::bad_any_cast&) {
                    entry.status = RecoveredMetadataStatus::invalid_value;
                } catch (const std::logic_error&) {
                    entry.status = RecoveredMetadataStatus::unsupported_encoding;
                }
            }
            // The independent interpreted value is an input aid, not retained
            // as a second unvalidated native value or owning reference.
            entry.source.interpreted.reset();
            result.push_back(std::move(entry));
        }
        return result;
    }
    static void account_metadata(memory::Vector<memory::String>& required,
                                 const RecoveredMetadata& captured) {
        std::erase_if(required, [&](const auto& key) {
            return find_recovered_metadata(captured, key) != nullptr;
        });
    }
    // Native inline values may have been moved or copied by staged setters.
    // Walk final reflected storage, never pointers to temporary codec values.
    static bool contains_inline(const CType& type, std::size_t depth) {
        if (!depth)
            return false;
        if (type.kind() == TypeKind::object)
            return true;
        if (type.kind() == TypeKind::associative)
            return depth > 2 && contains_inline(*type.mapped_type(), depth - 2);
        if (type.kind() != TypeKind::array && type.kind() != TypeKind::sequence &&
            type.kind() != TypeKind::optional)
            return false;
        auto element = type.element_type();
        return element && contains_inline(*element, depth - 1);
    }
    using PopulationNodes = memory::Vector<CObject*>;
    using PopulationSeen = memory::UnorderedSet<const CObject*>;
    static void collect_value(const CType& type, void* address, const Context& c, std::size_t depth,
                              PopulationNodes& nodes, PopulationSeen& seen) {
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
        if (type.kind() == TypeKind::associative) {
            type.visit_mapped_values(address, [&](void* value) {
                collect_value(*type.mapped_type(), value, c, depth - 2, nodes, seen);
            });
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
                                    std::find(data->order.begin(), data->order.end(), field.name) ==
                                        data->order.end()))
                continue;
            auto& type = field.property->type();
            if (contains_inline(type, depth))
                collect_value(type, field.property->address(object), c, depth, nodes, seen);
        }
        if (object.dynamic_)
            for (auto& entry : object.dynamic_->entries_)
                collect_value(entry.value.type(), const_cast<void*>(entry.value.address()), c,
                              depth, nodes, seen);
    }
    static CObject* root_pointer(CObject* node) noexcept {
        return node;
    }
    static CObject* root_pointer(const std::shared_ptr<CObject>& node) noexcept {
        return node.get();
    }

public:
    template <class Roots>
    static void
    finalize(const Roots& owned, const Format& f, const Context& c,
             memory::Vector<std::shared_ptr<const CUnknownClass>>& unknown_classes_,
             memory::Vector<std::shared_ptr<const CUnknownPropertySet>>& unknown_property_sets_) {
        if (c.unknown_classes != UnknownClassPolicy::preserve &&
            c.unknown_fields != UnknownFieldPolicy::preserve &&
            c.unknown_fields != UnknownFieldPolicy::delegate &&
            std::none_of(owned.begin(), owned.end(),
                         [](const auto& node) { return root_pointer(node)->generic_data(); }))
            return;
        PopulationNodes nodes_;
        PopulationSeen seen;
        for (auto& node : owned)
            if (seen.insert(root_pointer(node)).second)
                nodes_.push_back(root_pointer(node));
        for (auto& node : owned)
            collect_fields(*root_pointer(node), c, c.max_depth, nodes_, seen);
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
        const bool infer = c.unknown_property_candidates && f.complete_generic_value &&
                           f.candidate_value_equivalent;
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
                populations.push_back({definitions, nullptr, {}, {}, {}});
                unknown_property_sets_.push_back(definitions);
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
            if (definitions.unresolved_class)
                ++definitions.instance_count;
            population.members.push_back(data);
        }
        // Include authoritative instances with no opaque fields in denominators,
        // without allocating empty GenericData or altering their serialization.
        for (auto& node : nodes_)
            if (!node->generic_ || !node->generic_->unknown_class_name)
                if (auto it = authoritative.find(&node->class_info()); it != authoritative.end())
                    ++populations[it->second].definitions->instance_count;
        // A format may have captured its descriptor metadata separately from
        // object bodies. Retain raw samples and validate the known keys without
        // publishing authoritative definitions or inventing absent defaults.
        auto metadata_budget = c.max_graph_bytes;
        for (auto& population : populations) {
            auto& definition = *population.definitions;
            if (definition.unresolved_class) {
                auto captured = recover_metadata(definition, nullptr, f, c, metadata_budget);
                auto missing = required_class;
                account_metadata(missing, captured);
                population.unknown = memory::make_shared<CUnknownClass>(
                    population.definitions, std::move(missing), std::move(captured));
                unknown_classes_.push_back(population.unknown);
            }
            for (auto& property : definition.properties) {
                property.metadata = recover_metadata(definition, &property, f, c, metadata_budget);
                account_metadata(property.missing_required_metadata, property.metadata);
            }
        }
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
                        memory::Vector<std::shared_ptr<const RuntimeValue>> staged;
                        if (c.promote_unknown_properties)
                            staged.reserve(samples.size());
                        bool matches = true;
                        for (auto* sample : samples) {
                            auto value = decode_candidate(type, sample->value, f, probe);
                            if (!value) {
                                matches = false;
                                break;
                            }
                            if (c.promote_unknown_properties)
                                staged.push_back(std::move(value));
                        }
                        if (!matches)
                            continue;
                        if (c.promote_unknown_properties) {
                            // All samples were staged and proved before publishing any.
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
namespace detail {
// Optional outer extent validation runs before native values are committed.
inline void read_object_checked(std::istream& s, CObject& o, const Format& f,
                                const Context& options, const std::function<void()>& check_end,
                                const std::function<void()>& finalize = {}) {
    detail::check_format(f);
    // The outer transaction aggregates final native locations only after all
    // nested temporary values have been assigned. Graph/tree readers defer
    // this step until their complete population is available.
    std::optional<Context> deferred;
    if (!options.defer_unknown_population &&
        (options.unknown_classes == UnknownClassPolicy::preserve ||
         options.unknown_fields == UnknownFieldPolicy::preserve ||
         options.unknown_fields == UnknownFieldPolicy::delegate ||
         (o.generic_data() && o.generic_data()->unknown_class_name))) {
        deferred = options;
        deferred->defer_unknown_population = true;
    }
    const Context& c = deferred ? *deferred : options;
    if (!c.max_depth)
        throw Error("object depth limit exceeded");
    auto fields = detail::fields(o.class_info(), c);
    auto* binary = f.type == typeid(Binary) ? c.binary_document : nullptr;
    const auto* order = binary ? binary->read_order(o.class_info(), c) : nullptr;
    detail::check_dynamic_schema(o.class_info(), fields);
    DynamicPropertyBag dynamic;
    memory::Vector<std::function<void()>> staged;
    staged.reserve(fields.size());
    auto stage = [&](const detail::BoundField& field, std::istream& source) {
        auto scoped = detail::field_context(f, c, o.class_info(), field);
        const auto& field_options = scoped ? *scoped : c;
        auto read = [&] {
            if (field.adapter)
                staged.push_back(field.adapter->custom_stage(source, o, f, field_options));
            else {
                auto p = field.property;
                auto v = p->type().read_value(source, p->address(o), f, field_options);
                staged.push_back([p, &o, v = std::move(v)] { p->assign(o, v); });
            }
        };
        if (f.field_payload_read) {
            detail::reflected_body(
                [&](const auto& next) { f.field_payload_read(source, field_options, next); }, read);
            if (source.bad() || source.fail())
                throw Error("field payload read failed");
        } else
            read();
    };
    auto unknown_class =
        o.generic_data() ? o.generic_data()->unknown_class_name : std::optional<memory::String>{};
    auto unknown_base = o.generic_data() ? o.generic_data()->unknown_base : nullptr;
    if (!f.next_field && (fields.size() > c.max_collection ||
                          (dynamic_property_schema() && fields.size() == c.max_collection)))
        throw Error("object field limit exceeded");
    auto field_policy = unknown_class ? UnknownFieldPolicy::preserve : c.unknown_fields;
    if (unknown_class && !f.next_field)
        throw Error("unknown object requires a named-field format");
    std::unique_ptr<GenericData> generic;
    memory::Vector<GenericProperty> unknown;
    const bool configured_text = f.type == typeid(Text) && c.stream_text_syntax;
    if (configured_text)
        detail::expect(s, detail::text_syntax(c).object_open);
    else
        f.begin_read(s);
    if (f.next_field) {
        memory::Vector<bool> seen(fields.size());
        memory::Vector<memory::String> order;
        memory::UnorderedMap<std::string, bool> keys;
        auto next_header = [&]() -> std::optional<FieldHeader> {
            if (configured_text)
                return detail::text_object_header(s, c);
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
                stage(*i, s);
            } else if (*key == dynamic_section_name && dynamic_property_schema()) {
                dynamic = detail::read_dynamic_section(s, f, c);
            } else {
                if (*key == dynamic_section_name && field_policy != UnknownFieldPolicy::preserve)
                    throw Error("dynamic property section requires enabled title mode or explicit "
                                "opaque preservation");
                if (field_policy == UnknownFieldPolicy::reject)
                    throw Error("unknown serialized field: " + *key);
                auto value = f.read_generic(s, c);
                if (field_policy != UnknownFieldPolicy::ignore)
                    unknown.push_back({*key, std::move(value), std::move(header->spelling)});
            }
            if (configured_text)
                detail::expect(s, detail::text_syntax(c).separator);
            else
                f.field_end_read(s);
        }
        for (std::size_t i = 0; i < fields.size(); ++i)
            if (!seen[i] && !unknown_class)
                throw Error("missing serialized field: " + std::string(fields[i].name));
        if (!unknown.empty() || unknown_class) {
            generic = std::make_unique<GenericData>();
            generic->format = f.id;
            generic->opaque_context = opaque_context_key(f, c);
            generic->graph_identity_context =
                !c.read_tree_object && (c.read_graph_reference || !c.objects.empty() ||
                                        !c.const_objects.empty() || c.resolve_object);
            generic->unknown_class_name = unknown_class;
            generic->unknown_base = unknown_base;
            generic->order = std::move(order);
            generic->layout = std::move(layout);
            for (auto& field : fields)
                generic->schema.emplace_back(field.name);
        }
    } else {
        auto read_field = [&](const detail::BoundField& field) {
            f.field_read(s, field.name);
            if (binary)
                binary->read_payload(s, c, [&](std::istream& source) { stage(field, source); });
            else
                stage(field, s);
            f.field_end_read(s);
        };
        if (order) {
            for (auto& name : *order) {
                auto it = std::find_if(fields.begin(), fields.end(),
                                       [&](const auto& field) { return field.name == name; });
                if (it == fields.end()) {
                    if (field_policy == UnknownFieldPolicy::preserve) {
                        auto provenance = binary->opaque_provenance();
                        if (!provenance)
                            throw Error("binary opaque recovery is unavailable");
                        if (!generic) {
                            generic = std::make_unique<GenericData>();
                            generic->format = binary->opaque_format_id();
                            generic->graph_identity_context =
                                !c.read_tree_object &&
                                (c.read_graph_reference || !c.objects.empty() ||
                                 !c.const_objects.empty() || c.resolve_object);
                            generic->stream_provenance = std::move(provenance);
                            for (auto& field : fields)
                                generic->schema.emplace_back(field.name);
                            for (auto& key : *order)
                                generic->order.emplace_back(key);
                        }
                        unknown.emplace_back(name, binary->capture_opaque(s, c));
                    } else
                        binary->skip_payload(s, c);
                } else
                    read_field(*it);
            }
        } else
            for (auto& field : fields)
                read_field(field);
        if (dynamic_property_schema()) {
            f.field_read(s, dynamic_section_name);
            if (binary)
                binary->read_payload(s, c, [&](std::istream& source) {
                    dynamic = detail::read_dynamic_section(source, f, c);
                });
            else
                dynamic = detail::read_dynamic_section(s, f, c);
            f.field_end_read(s);
        }
    }
    if (configured_text)
        detail::expect(s, detail::text_syntax(c).object_close);
    else
        f.end_read(s);
    if (check_end)
        check_end();
    // Parse first, then commit. Generic values are installed only after the
    // native fields and delegated callbacks have succeeded.
    memory::Vector<std::pair<const CProperty*, std::any>> snapshots;
    for (auto p : o.class_info().properties())
        snapshots.emplace_back(p, p->type().copy_value(p->address(o)));
    auto previous = o.generic_data() ? std::make_unique<GenericData>(*o.generic_data()) : nullptr;
    auto previous_dynamic = o.copy_dynamic_data();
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
        o.set_dynamic_properties(std::move(dynamic));
        if (deferred) {
            CObject* roots[] = {&o};
            auto root_span = std::span(roots);
            memory::Vector<std::shared_ptr<const CUnknownClass>> classes;
            memory::Vector<std::shared_ptr<const CUnknownPropertySet>> properties;
            detail::UnknownPopulationBuilder::finalize(root_span, f, c, classes, properties);
        }
        if (finalize)
            finalize();
    } catch (...) {
        try {
            for (auto& [p, v] : snapshots)
                p->restore(o, v);
            o.replace_generic_data(std::move(previous));
            o.replace_dynamic_data(std::move(previous_dynamic));
        } catch (...) {
            throw Error("rollback failed: native assignment threw");
        }
        throw;
    }
}
} // namespace detail
inline void read_object(std::istream& s, CObject& o, const Format& f, const Context& options = {}) {
    detail::read_object_checked(s, o, f, options, {});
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
    if (object.class_info().recovery_only() ||
        (object.generic_data() && object.generic_data()->unknown_class_name))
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
