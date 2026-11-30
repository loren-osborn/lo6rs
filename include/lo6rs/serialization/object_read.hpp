/** @file
 * @brief Staged reflected object decoding and transactional native publication.
 */
#pragma once
#include <lo6rs/serialization/population.hpp>
#include <lo6rs/serialization/dynamic_fields.hpp>
#include <lo6rs/serialization/read_options.hpp>

namespace lo6rs::serialization {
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
            generic->schema = field_schema(fields);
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
                            generic->schema = field_schema(fields);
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
                if (declared_property_name(o.class_info(), p.key))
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
/// Parse and validate a body before publishing native values. Roll back registered
/// state on failure; arbitrary external side effects of user callbacks are not reversible.
inline void read_object(std::istream& s, CObject& o, const Format& f, const Context& options = {}) {
    detail::read_object_checked(s, o, f, options, {});
}
} // namespace lo6rs::serialization
