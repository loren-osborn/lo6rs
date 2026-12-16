/** @file
 * @brief Reflected object emission with retained field ordering and layout.
 */
#pragma once
#include <lo6rs/serialization/dynamic_fields.hpp>
#include <lo6rs/serialization/text_body_dispatch.hpp>
#include <lo6rs/serialization/binary_inline_dispatch.hpp>
#include <lo6rs/serialization/generic_values.hpp>
#include <lo6rs/serialization/asset_evidence.hpp>

namespace lo6rs::serialization {
namespace detail {
inline CResult<std::monostate> validate_object_write_impl(
    const CObject& o, const CFormat& f, const CContext& c, CCallStackDebugContext& ctx) {
    if (o.definitionObject() || o.GetClassInfo().inspectionOnly())
        LO6RS_FAIL(ctx, CError("live metadata definitions are inspection-only"));
    if (auto valid = check_format_impl(f, ctx); valid.encounteredError())
        return valid;
    if (!c.limits().m_maxDepth)
        LO6RS_FAIL(ctx, CError("object depth limit exceeded"));
    if (!c.classVisible(o.GetClassInfo()))
        LO6RS_FAIL(ctx, CError("object class is not available in this asset context"));
    return std::monostate{};
}
/// Validate retained-data restrictions once the selected body and binary layout
/// are known. Does not emit output or invoke a representation callback.
inline CResult<std::monostate> validate_write_provenance_impl(
    const CObject& object, bool binary_opaque_bool, CCallStackDebugContext& ctx) {
    if (object.genericData() && object.genericData()->m_pStreamProvenance && !binary_opaque_bool)
        LO6RS_FAIL(ctx, CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                               "incompatible opaque stream provenance"));
    return std::monostate{};
}
inline CResult<std::monostate> validate_retained_write_context_impl(
    const CObject& object, const CFormat& f, const CContext& c, bool binary_opaque_bool,
    bool has_binary_order, CCallStackDebugContext& ctx) {
    const auto* generic_ptr = object.genericData();
    if (binary_opaque_bool && !has_binary_order && generic_ptr &&
        !generic_ptr->m_properties.empty())
        LO6RS_FAIL(ctx, CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                               "opaque binary fields require their retained class layout"));
    if (generic_ptr && (!generic_ptr->m_properties.empty() || generic_ptr->m_unknownClassName)) {
        if (c.knowledge().m_pAssetContext && !c.acceptsDiscoveredFields())
            LO6RS_FAIL(ctx, CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                                   "asset context does not allow recovered fields"));
        if (!binary_opaque_bool && context_execution(c).m_pStreamValues &&
            !context_execution(c).m_pStreamValues->preservesOpaqueValues())
            LO6RS_FAIL(ctx, CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                                   "opaque values require their original stream components"));
        if (context_execution(c).m_bRequireOriginalGraphForOpaque)
            LO6RS_FAIL(ctx, CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                                   "opaque graph fields require the original ObjectGraph identity order"));
        if (!binary_opaque_bool && (!f.m_pWriteGeneric || generic_ptr->m_format != f.m_id))
            LO6RS_FAIL(ctx, CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                                   "opaque properties require their original named-field format"));
    }
    return std::monostate{};
}
inline CResult<std::monostate> validate_profile_write_impl(
    const CObject& object, const CContext& c, CCallStackDebugContext& ctx) {
    for (auto cls_ptr = &object.GetClassInfo(); cls_ptr; cls_ptr = cls_ptr->parent()) {
        auto profile = c.selectedProfileImpl(*cls_ptr, ctx);
        if (profile.encounteredError())
            return CResult<std::monostate>::propagateFailure(profile);
        if (profile.value()) {
            if (!object.dynamicProperties().empty() ||
                (object.genericData() &&
                 (!object.genericProperties().empty() || object.genericData()->m_unknownClassName)))
                LO6RS_FAIL(ctx, CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                                       "selected class profile cannot emit undeclared retained properties"));
            break;
        }
    }
    return std::monostate{};
}
/// Check names and overrides before filtering native fields or writing payloads.
inline CResult<std::monostate> validate_retained_fields_impl(
    const CObject& o, const CGenericData& retained, const memory::Vector<CBoundField>& fields,
    bool binary_opaque_bool, const CFormat& f, const CContext& c, CCallStackDebugContext& ctx) {
    memory::UnorderedSet<std::string_view> keys;
    for (auto& p : retained.m_properties) {
        if (dynamic_property_schema() && p.m_key == DYNAMIC_SECTION_NAME)
            LO6RS_FAIL(ctx, CError("opaque field uses reserved dynamic section name"));
        for (auto& entry : o.dynamicProperties())
            if (entry.m_key == p.m_key)
                LO6RS_FAIL(ctx, CError("opaque field collides with dynamic property"));
        if (p.m_key.empty())
            LO6RS_FAIL(ctx, CError("empty generic property name"));
        if (!keys.insert(p.m_key).second)
            LO6RS_FAIL(ctx, CError("duplicate generic property: " + std::string(p.m_key)));
        if (p.m_pOverrideNative) {
            if (!p.m_pPromoted || (binary_opaque_bool ? !p.m_bTypedBinary : !f.m_pNextField) ||
                (c.knowledge().m_pAssetContext && !c.acceptsDiscoveredFields()) ||
                std::none_of(fields.begin(), fields.end(), [&](const auto& field) {
                    return field.m_pProperty == p.m_pOverrideNative && field.m_name == p.m_key;
                }))
                LO6RS_FAIL(ctx, CError("property override requires its compatible source schema"));
        } else {
            for (auto& field : fields)
                if (field.m_name == p.m_key)
                    LO6RS_FAIL(ctx, CError("generic property collides with declared schema"));
            if (detail::declared_property_name(o.GetClassInfo(), p.m_key))
                LO6RS_FAIL(ctx, CError("generic property collides with declared property"));
        }
    }
    return std::monostate{};
}
inline CResult<std::monostate> validate_field_budget_impl(
    const memory::Vector<CBoundField>& fields, const CGenericData* generic_ptr,
    bool dynamic_section_bool, const CFormat& f, const CContext& c, CCallStackDebugContext& ctx) {
    // Validate the exact number of emitted fields before touching the stream.
    // Unknown placeholders intentionally omit declared fields absent from the
    // original document; ordinary objects always emit their selected schema.
    std::size_t field_count = 0;
    auto count_field = [&](std::string_view name) -> CResult<std::monostate> {
        if (field_count >= c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("object field limit exceeded"));
        ++field_count;
        if (f.m_pNextField && name.size() > c.limits().m_maxString)
            LO6RS_FAIL(ctx, CError("field name limit exceeded"));
        return std::monostate{};
    };
    for (auto& field : fields)
        if (!generic_ptr || !generic_ptr->m_unknownClassName ||
            std::find(generic_ptr->m_order.begin(), generic_ptr->m_order.end(), field.m_name) !=
                generic_ptr->m_order.end())
            if (auto valid = count_field(field.m_name); valid.encounteredError())
                return valid;
    if (generic_ptr)
        for (auto& p : generic_ptr->m_properties)
            if (auto valid = count_field(p.m_key); valid.encounteredError())
                return valid;
    if (dynamic_section_bool)
        return count_field(DYNAMIC_SECTION_NAME);
    return std::monostate{};
}
/// Resolve every retained layout slot before an object body emits any bytes.
struct CWriteOrderEntry {
    bool m_bOpaque;
    std::size_t m_index;
};
inline CResult<memory::Vector<CWriteOrderEntry>> plan_retained_write_order_impl(
    const memory::Vector<std::string>& order, const memory::Vector<CBoundField>& fields,
    const CGenericData* generic_ptr, bool binary_opaque_bool, CCallStackDebugContext& ctx) {
    memory::Vector<CWriteOrderEntry> plan;
    memory::Vector<bool> emitted(fields.size());
    memory::Vector<bool> opaque_emitted(generic_ptr ? generic_ptr->m_properties.size() : 0);
    for (const auto& name : order) {
        bool found = false;
        for (std::size_t i = 0; i < fields.size(); ++i)
            if (!emitted[i] && fields[i].m_name == name) {
                plan.push_back({false, i});
                emitted[i] = true;
                found = true;
                break;
            }
        if (!found && binary_opaque_bool && generic_ptr)
            for (std::size_t i = 0; i < generic_ptr->m_properties.size(); ++i)
                if (!opaque_emitted[i] && generic_ptr->m_properties[i].m_key ==
                                              std::string_view(name)) {
                    plan.push_back({true, i});
                    opaque_emitted[i] = true;
                    found = true;
                    break;
                }
        if (!found)
            LO6RS_FAIL(ctx, CError("missing retained binary field: " + name));
    }
    if (std::find(emitted.begin(), emitted.end(), false) != emitted.end() ||
        std::find(opaque_emitted.begin(), opaque_emitted.end(), false) != opaque_emitted.end())
        LO6RS_FAIL(ctx, CError("cannot change retained binary class layout"));
    return plan;
}
} // namespace detail

/// Emit an object body; reference identities and outer framing belong to its caller.
inline void write_object(std::ostream& s, const CObject& o, const CFormat& f,
                         const CContext& c = {}) {
    CCallStackDebugContext write_context;
    (void)detail::legacy_result_value(detail::validate_object_write_impl(o, f, c, write_context));
    // Profiles can project a member through an entirely different CType. The
    // native property constraint still applies, even to fields omitted by a
    // profile, just as it does at the end of a reflected read transaction.
    for (auto cls_ptr = &o.GetClassInfo(); cls_ptr; cls_ptr = cls_ptr->parent())
        for (const auto& property : cls_ptr->ownProperties())
            property.validateConstraint(o);
    detail::require_text_body_format(f, c);
    detail::require_binary_inline_format(f, c);
    if (detail::context_execution(c).m_pTextClassBodies && o.genericData())
        throw CLegacyException(
            "selected Text document bodies cannot preserve retained generic data");
    if (detail::context_execution(c).m_pTextClassBodies &&
        detail::context_execution(c).m_pTextClassBodies->write(s, o, c))
        return;
    // Reflected bodies include the tagged dynamic section. Check its reader
    // vocabulary before emitting fields or invoking layout observers.
    CObjectMetadataCoverage::reflectedFields(RetainedDataCoverage::NONE)
        .requireDynamicProperties(o);
    if (detail::context_execution(c).m_observeObjectLayout)
        detail::context_execution(c).m_observeObjectLayout(o, c);
    (void)detail::legacy_result_value(detail::validate_profile_write_impl(o, c, write_context));
    auto fields = detail::fields(o.GetClassInfo(), c);
    detail::CTranslationSources translated;
    for (auto& field : fields)
        if (field.m_pTranslationProfile)
            translated.prepareWrite(*field.m_pTranslationProfile, o);
    auto* binary_ptr = f.m_type == ilcpl::type_id<CBinary>()
                           ? detail::context_execution(c).m_pBinaryDocument
                           : nullptr;
    if (binary_ptr)
        binary_ptr->registerObject(o.GetClassInfo(), c);
    detail::check_dynamic_schema(o.GetClassInfo(), fields);
    const bool dynamic_section_bool =
        dynamic_property_schema() && (!f.m_pNextField || !o.dynamicProperties().empty());
    const auto* generic_ptr = o.genericData();
    const bool binary_opaque_bool =
        binary_ptr && generic_ptr && binary_ptr->acceptsOpaque(*generic_ptr);
    // Reject incompatible provenance before resolving the retained class layout.
    (void)detail::legacy_result_value(
        detail::validate_write_provenance_impl(o, binary_opaque_bool, write_context));
    const auto* binary_order_ptr = binary_ptr ? binary_ptr->writeOrder(o, c) : nullptr;
    (void)detail::legacy_result_value(detail::validate_retained_write_context_impl(
        o, f, c, binary_opaque_bool, binary_order_ptr != nullptr, write_context));
    if (generic_ptr && (!generic_ptr->m_properties.empty() || generic_ptr->m_unknownClassName)) {
        if (c.knowledge().m_pAssetContext && c.knowledge().m_pAssetContext->frozen())
            c.validateObservation(detail::object_observation(o));
        if (!binary_opaque_bool)
            require_opaque_context(*generic_ptr, f, c);
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(detail::validate_retained_fields_impl(
            o, *generic_ptr, fields, binary_opaque_bool, f, c, ctx));
    }
    auto schema = detail::field_schema(fields);
    // An override occupies the original serialized slot, not a second property.
    if (generic_ptr)
        std::erase_if(fields, [&](const auto& field) {
            return std::any_of(generic_ptr->m_properties.begin(), generic_ptr->m_properties.end(),
                               [&](const auto& p) {
                                   return p.m_pOverrideNative &&
                                          p.m_pOverrideNative == field.m_pProperty;
                               });
        });
    if (generic_ptr && generic_ptr->m_unknownClassName && generic_ptr->m_schema != schema)
        throw CLegacyException("unknown object cannot change its original schema");
    (void)detail::legacy_result_value(detail::validate_field_budget_impl(
        fields, generic_ptr, dynamic_section_bool, f, c, write_context));
    memory::Vector<detail::CWriteOrderEntry> binary_order;
    if (binary_order_ptr)
        binary_order = detail::legacy_result_value(detail::plan_retained_write_order_impl(
            *binary_order_ptr, fields, generic_ptr, binary_opaque_bool, write_context));
    const auto* layout_ptr = generic_ptr && generic_ptr->m_format == f.m_id &&
                                     generic_ptr->m_schema == schema && generic_ptr->m_layout &&
                                     f.m_pFieldLayout
                                 ? &*generic_ptr->m_layout
                                 : nullptr;
    // Temporary adapter: the result framing table is shared with the new
    // traversal contract; this legacy object operation still throws.
    CCallStackDebugContext framing_context;
    const auto* result_layout_ptr = f.m_pResultFields ? f.m_pResultFields->m_pLayout : nullptr;
    auto start_field = [&](std::string_view name, std::string_view spelling, bool opaque_bool) {
        if (layout_ptr) {
            auto it = layout_ptr->m_fields.find(memory::String(name));
            if (it == layout_ptr->m_fields.end() && f.m_pFieldLayout->m_pNewField &&
                spelling.empty()) {
                if (result_layout_ptr && result_layout_ptr->m_pNewField)
                    (void)detail::legacy_result_value(
                        result_layout_ptr->m_pNewField(s, name, framing_context));
                else
                    f.m_pFieldLayout->m_pNewField(s, name);
                return;
            }
            auto prefix = it == layout_ptr->m_fields.end() ? std::string_view("\n  ")
                                                           : std::string_view(it->second.m_prefix);
            if (!opaque_bool && it != layout_ptr->m_fields.end())
                spelling = it->second.m_header;
            if (result_layout_ptr)
                (void)detail::legacy_result_value(
                    result_layout_ptr->m_pField(s, name, prefix, spelling, c, framing_context));
            else
                f.m_pFieldLayout->m_pField(s, name, prefix, spelling, c);
        } else if (opaque_bool && f.m_pWritePreservedHeader && !spelling.empty()) {
            if (f.m_pResultFields && f.m_pResultFields->m_pPreservedHeader)
                (void)detail::legacy_result_value(
                    detail::object_preserved_header_impl(s, f, name, spelling, c, framing_context));
            else
                f.m_pWritePreservedHeader(s, name, spelling, c);
        } else if (f.m_pResultFields)
            (void)detail::legacy_result_value(
                detail::object_field_write_impl(s, f, name, c, framing_context));
        else if (f.m_type == ilcpl::type_id<CText>() &&
                 detail::context_execution(c).m_pStreamTextSyntax)
            detail::text_object_field(s, name, c);
        else
            f.m_pFieldWrite(s, name);
    };
    auto end_field = [&] {
        if (layout_ptr && result_layout_ptr)
            (void)detail::legacy_result_value(result_layout_ptr->m_pFieldEnd(s, framing_context));
        else if (layout_ptr)
            f.m_pFieldLayout->m_pFieldEnd(s);
        else if (f.m_pResultFields)
            (void)detail::legacy_result_value(
                detail::object_field_end_write_impl(s, f, c, framing_context));
        else if (f.m_type == ilcpl::type_id<CText>() &&
                 detail::context_execution(c).m_pStreamTextSyntax)
            detail::put(s, detail::text_syntax(c).m_separator);
        else
            f.m_pFieldEndWrite(s);
    };
    auto write_field = [&](const detail::CBoundField& field) {
        if (binary_order_ptr) {
            auto representation = binary_ptr->recoveredField(o.GetClassInfo(), field.m_name);
            if (representation && representation->m_bDifferentLayout)
                throw CLegacyException("missing typed override for retained binary layout");
        }
        start_field(field.m_name, {}, false);
        auto scoped = detail::field_context(f, c, o.GetClassInfo(), field);
        const auto& field_options = scoped ? *scoped : c;
        auto write = [&](std::ostream& target) {
            auto value = [&] {
                if (field.m_pAdapter) {
                    const auto& source = field.m_pTranslationProfile
                                             ? translated.source(*field.m_pTranslationProfile)
                                             : o;
                    field.m_pAdapter->m_customWrite(target, source, f, field_options);
                } else {
                    auto* property_ptr = field.m_pProperty;
                    if (property_ptr->hasFieldType())
                        property_ptr->type().validate(property_ptr->address(o));
                    if (field.type().supportsResultIO(f, field_options))
                        (void)::lo6rs::detail::legacy_property_result(field.type().writeImpl(
                            target, property_ptr->address(o), f, field_options, framing_context));
                    else
                        field.type().write(target, property_ptr->address(o), f, field_options);
                }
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
            if (p.m_value.m_kind != CGenericValue::Kind::FRAGMENT || !p.m_value.m_children.empty())
                throw CLegacyException("invalid opaque binary field representation");
            if (p.m_bTypedBinary) {
                auto representation = binary_ptr->recoveredField(o.GetClassInfo(), p.m_key);
                if (!p.m_pPromoted || !representation ||
                    std::none_of(representation->m_types.begin(), representation->m_types.end(),
                                 [&](const auto& type_ptr) {
                                     return type_ptr->equals(p.m_pPromoted->type());
                                 }))
                    throw CLegacyException(
                        "typed binary field does not match retained source layout");
                binary_ptr->writePayload(
                    s, c, [&](std::ostream& target) { p.m_pPromoted->write(target, f, c); });
            } else {
                if (p.m_pPromoted)
                    throw CLegacyException("invalid opaque binary field representation");
                binary_ptr->writePayload(s, c, [&](std::ostream& target) {
                    detail::literal(target, std::string_view(p.m_value.m_spelling));
                });
            }
        } else
            f.m_pWriteGeneric(s, p.m_value, c);
        end_field();
    };
    if (layout_ptr && result_layout_ptr)
        (void)detail::legacy_result_value(result_layout_ptr->m_pBegin(s, framing_context));
    else if (layout_ptr)
        f.m_pFieldLayout->m_pBegin(s);
    else if (f.m_pResultFields)
        (void)detail::legacy_result_value(
            detail::object_begin_write_impl(s, f, c, framing_context));
    else if (f.m_type == ilcpl::type_id<CText>() &&
             detail::context_execution(c).m_pStreamTextSyntax)
        detail::text_object_begin(s, c);
    else
        f.m_pBeginWrite(s);
    memory::Vector<bool> emitted(fields.size());
    memory::Vector<bool> opaque_emitted(generic_ptr ? generic_ptr->m_properties.size() : 0);
    if (binary_order_ptr) {
        for (const auto& entry : binary_order) {
            if (entry.m_bOpaque) {
                write_generic(generic_ptr->m_properties[entry.m_index]);
                opaque_emitted[entry.m_index] = true;
            } else {
                write_field(fields[entry.m_index]);
                emitted[entry.m_index] = true;
            }
        }
    } else if (generic_ptr && generic_ptr->m_format == f.m_id && generic_ptr->m_schema == schema) {
        for (auto& name : generic_ptr->m_order) {
            for (std::size_t i = 0; i < fields.size(); ++i)
                if (!emitted[i] && fields[i].m_name == name) {
                    write_field(fields[i]);
                    emitted[i] = true;
                }
            for (std::size_t i = 0; i < generic_ptr->m_properties.size(); ++i)
                if (!opaque_emitted[i] && generic_ptr->m_properties[i].m_key == name) {
                    write_generic(generic_ptr->m_properties[i]);
                    opaque_emitted[i] = true;
                }
        }
    }
    for (std::size_t i = 0; i < fields.size(); ++i)
        if (!emitted[i] && !(generic_ptr && generic_ptr->m_unknownClassName))
            write_field(fields[i]);
    if (generic_ptr)
        for (std::size_t i = 0; i < generic_ptr->m_properties.size(); ++i)
            if (!opaque_emitted[i])
                write_generic(generic_ptr->m_properties[i]);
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
    if (layout_ptr && result_layout_ptr)
        (void)detail::legacy_result_value(
            result_layout_ptr->m_pEnd(s, layout_ptr->m_closing, c, framing_context));
    else if (layout_ptr)
        f.m_pFieldLayout->m_pEnd(s, layout_ptr->m_closing, c);
    else if (f.m_pResultFields)
        (void)detail::legacy_result_value(detail::object_end_write_impl(s, f, c, framing_context));
    else if (f.m_type == ilcpl::type_id<CText>() &&
             detail::context_execution(c).m_pStreamTextSyntax)
        detail::text_object_end(s, c);
    else
        f.m_pEndWrite(s);
    if (!s)
        throw CLegacyException("write failed");
}
} // namespace lo6rs::serialization
