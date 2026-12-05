/** @file
 * @brief Reflected object emission with retained field ordering and layout.
 */
#pragma once
#include <lo6rs/serialization/dynamic_fields.hpp>
#include <lo6rs/serialization/generic_values.hpp>

namespace lo6rs::serialization {
/// Emit an object body; reference identities and outer framing belong to its caller.
inline void write_object(std::ostream& s, const CObject& o, const CFormat& f,
                         const CContext& c = {}) {
    detail::check_format(f);
    if (!c.m_maxDepth)
        throw CError("object depth limit exceeded");
    auto fields = detail::fields(o.classInfo(), c);
    auto* binary_ptr = f.m_type == typeid(CBinary) ? c.m_pBinaryDocument : nullptr;
    if (binary_ptr)
        binary_ptr->registerObject(o.classInfo(), c);
    detail::check_dynamic_schema(o.classInfo(), fields);
    const bool dynamic_section_bool =
        dynamic_property_schema() && (!f.m_pNextField || !o.dynamicProperties().empty());
    const auto* pGeneric = o.genericData();
    const bool binary_opaque_bool = binary_ptr && pGeneric && binary_ptr->acceptsOpaque(*pGeneric);
    if (pGeneric && pGeneric->m_pStreamProvenance && !binary_opaque_bool)
        throw CError("incompatible opaque stream provenance");
    const auto* binary_order_ptr = binary_ptr ? binary_ptr->writeOrder(o, c) : nullptr;
    if (binary_opaque_bool && !binary_order_ptr && !pGeneric->m_properties.empty())
        throw CError("opaque binary fields require their retained class layout");
    if (pGeneric && (!pGeneric->m_properties.empty() || pGeneric->m_unknownClassName)) {
        if (!binary_opaque_bool && c.m_pStreamValues && !c.m_pStreamValues->preservesOpaqueValues())
            throw CError("opaque values require their original stream components");
        if (c.m_bRequireOriginalGraphForOpaque)
            throw CError("opaque graph fields require the original ObjectGraph identity order");
        if (!binary_opaque_bool) {
            if (!f.m_pWriteGeneric || pGeneric->m_format != f.m_id)
                throw CError("opaque properties require their original named-field format");
            require_opaque_context(*pGeneric, f, c);
        }
        memory::UnorderedSet<std::string_view> keys;
        for (auto& p : pGeneric->m_properties) {
            if (dynamic_property_schema() && p.m_key == DYNAMIC_SECTION_NAME)
                throw CError("opaque field uses reserved dynamic section name");
            for (auto& entry : o.dynamicProperties())
                if (entry.m_key == p.m_key)
                    throw CError("opaque field collides with dynamic property");
            if (p.m_key.empty())
                throw CError("empty generic property name");
            if (!keys.insert(p.m_key).second)
                throw CError("duplicate generic property: " + std::string(p.m_key));
            for (auto& field : fields)
                if (field.m_name == p.m_key)
                    throw CError("generic property collides with declared schema");
            if (detail::declared_property_name(o.classInfo(), p.m_key))
                throw CError("generic property collides with declared property");
        }
    }
    auto schema = detail::field_schema(fields);
    if (pGeneric && pGeneric->m_unknownClassName && pGeneric->m_schema != schema)
        throw CError("unknown object cannot change its original schema");
    // Validate the exact number of emitted fields before touching the stream.
    // Unknown placeholders intentionally omit declared fields absent from the
    // original document; ordinary objects always emit their selected schema.
    std::size_t field_count = 0;
    auto count_field = [&](std::string_view name) {
        if (field_count >= c.m_maxCollection)
            throw CError("object field limit exceeded");
        ++field_count;
        if (f.m_pNextField && name.size() > c.m_maxString)
            throw CError("field name limit exceeded");
    };
    for (auto& field : fields)
        if (!pGeneric || !pGeneric->m_unknownClassName ||
            std::find(pGeneric->m_order.begin(), pGeneric->m_order.end(), field.m_name) !=
                pGeneric->m_order.end())
            count_field(field.m_name);
    if (pGeneric)
        for (auto& p : pGeneric->m_properties)
            count_field(p.m_key);
    if (dynamic_section_bool)
        count_field(DYNAMIC_SECTION_NAME);
    const auto* pLayout = pGeneric && pGeneric->m_format == f.m_id && pGeneric->m_schema == schema &&
                                 pGeneric->m_layout && f.m_pFieldLayout
                             ? &*pGeneric->m_layout
                             : nullptr;
    auto start_field = [&](std::string_view name, std::string_view spelling, bool opaque) {
        if (pLayout) {
            auto it = pLayout->m_fields.find(memory::String(name));
            if (it == pLayout->m_fields.end() && f.m_pFieldLayout->m_pNewField && spelling.empty()) {
                f.m_pFieldLayout->m_pNewField(s, name);
                return;
            }
            auto prefix = it == pLayout->m_fields.end() ? std::string_view("\n  ")
                                                     : std::string_view(it->second.m_prefix);
            if (!opaque && it != pLayout->m_fields.end())
                spelling = it->second.m_header;
            f.m_pFieldLayout->m_pField(s, name, prefix, spelling, c);
        } else if (opaque && f.m_pWritePreservedHeader && !spelling.empty())
            f.m_pWritePreservedHeader(s, name, spelling, c);
        else if (f.m_type == typeid(CText) && c.m_pStreamTextSyntax)
            detail::text_object_field(s, name, c);
        else
            f.m_pFieldWrite(s, name);
    };
    auto end_field = [&] {
        if (pLayout)
            f.m_pFieldLayout->m_pFieldEnd(s);
        else if (f.m_type == typeid(CText) && c.m_pStreamTextSyntax)
            detail::put(s, detail::text_syntax(c).m_separator);
        else
            f.m_pFieldEndWrite(s);
    };
    auto write_field = [&](const detail::CBoundField& field) {
        start_field(field.m_name, {}, false);
        auto scoped = detail::field_context(f, c, o.classInfo(), field);
        const auto& field_options = scoped ? *scoped : c;
        auto write = [&](std::ostream& target) {
            auto value = [&] {
                if (field.m_pAdapter)
                    field.m_pAdapter->m_customWrite(target, o, f, field_options);
                else
                    field.m_pProperty->type().write(target, field.m_pProperty->address(o), f,
                                                 field_options);
            };
            if (f.m_pFieldPayloadWrite)
                detail::reflected_body(
                    [&](const auto& next) { f.m_pFieldPayloadWrite(target, field_options, next); },
                    value);
            else
                value();
        };
        if (binary_ptr)
            binary_ptr->writePayload(s, c, write);
        else
            write(s);
        end_field();
    };
    auto write_generic = [&](const CGenericProperty& p) {
        start_field(p.m_key, p.m_headerSpelling, true);
        if (binary_opaque_bool) {
            if (p.m_value.m_kind != CGenericValue::Kind::FRAGMENT || !p.m_value.m_children.empty() ||
                p.m_pPromoted)
                throw CError("invalid opaque binary field representation");
            binary_ptr->writePayload(s, c, [&](std::ostream& target) {
                detail::literal(target, std::string_view(p.m_value.m_spelling));
            });
        } else
            f.m_pWriteGeneric(s, p.m_value, c);
        end_field();
    };
    if (pLayout)
        f.m_pFieldLayout->m_pBegin(s);
    else if (f.m_type == typeid(CText) && c.m_pStreamTextSyntax)
        detail::text_object_begin(s, c);
    else
        f.m_pBeginWrite(s);
    memory::Vector<bool> emitted(fields.size());
    memory::Vector<bool> opaque_emitted(pGeneric ? pGeneric->m_properties.size() : 0);
    if (binary_order_ptr) {
        // An original dictionary layout describes all instances of a class.
        // Every position must be supplied by a native or retained field, and
        // no edited native field may silently disappear from the old layout.
        for (const auto& name : *binary_order_ptr) {
            bool found_bool = false;
            for (std::size_t i = 0; i < fields.size(); ++i)
                if (!emitted[i] && fields[i].m_name == name) {
                    write_field(fields[i]);
                    emitted[i] = true;
                    found_bool = true;
                    break;
                }
            if (!found_bool && binary_opaque_bool)
                for (std::size_t i = 0; i < pGeneric->m_properties.size(); ++i)
                    if (!opaque_emitted[i] &&
                        std::string_view(pGeneric->m_properties[i].m_key) == std::string_view(name)) {
                        write_generic(pGeneric->m_properties[i]);
                        opaque_emitted[i] = true;
                        found_bool = true;
                        break;
                    }
            if (!found_bool)
                throw CError("missing retained binary field: " + name);
        }
        if (std::find(emitted.begin(), emitted.end(), false) != emitted.end() ||
            std::find(opaque_emitted.begin(), opaque_emitted.end(), false) != opaque_emitted.end())
            throw CError("cannot change retained binary class layout");
    } else if (pGeneric && pGeneric->m_format == f.m_id && pGeneric->m_schema == schema) {
        for (auto& name : pGeneric->m_order) {
            for (std::size_t i = 0; i < fields.size(); ++i)
                if (!emitted[i] && fields[i].m_name == name) {
                    write_field(fields[i]);
                    emitted[i] = true;
                }
            for (std::size_t i = 0; i < pGeneric->m_properties.size(); ++i)
                if (!opaque_emitted[i] && pGeneric->m_properties[i].m_key == name) {
                    write_generic(pGeneric->m_properties[i]);
                    opaque_emitted[i] = true;
                }
        }
    }
    for (std::size_t i = 0; i < fields.size(); ++i)
        if (!emitted[i] && !(pGeneric && pGeneric->m_unknownClassName))
            write_field(fields[i]);
    if (pGeneric)
        for (std::size_t i = 0; i < pGeneric->m_properties.size(); ++i)
            if (!opaque_emitted[i])
                write_generic(pGeneric->m_properties[i]);
    if (dynamic_section_bool) {
        start_field(DYNAMIC_SECTION_NAME, {}, false);
        if (binary_ptr)
            binary_ptr->writePayload(s, c, [&](std::ostream& target) {
                detail::write_dynamic_section(target, o, f, c);
            });
        else
            detail::write_dynamic_section(s, o, f, c);
        end_field();
    }
    if (pLayout)
        f.m_pFieldLayout->m_pEnd(s, pLayout->m_closing, c);
    else if (f.m_type == typeid(CText) && c.m_pStreamTextSyntax)
        detail::text_object_end(s, c);
    else
        f.m_pEndWrite(s);
    if (!s)
        throw CError("write failed");
}
} // namespace lo6rs::serialization
