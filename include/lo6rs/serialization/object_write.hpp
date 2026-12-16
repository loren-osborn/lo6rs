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
inline CResult<std::monostate> validate_object_write_impl(const CObject& o, const CFormat& f,
                                                          const CContext& c,
                                                          CCallStackDebugContext& ctx) {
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
inline CResult<std::monostate> validate_write_provenance_impl(const CObject& object,
                                                              bool binary_opaque_bool,
                                                              CCallStackDebugContext& ctx) {
    if (object.genericData() && object.genericData()->m_pStreamProvenance && !binary_opaque_bool)
        LO6RS_FAIL(ctx, CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                               "incompatible opaque stream provenance"));
    return std::monostate{};
}
inline CResult<std::monostate>
validate_retained_write_context_impl(const CObject& object, const CFormat& f, const CContext& c,
                                     bool binary_opaque_bool, bool has_binary_order,
                                     CCallStackDebugContext& ctx) {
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
            LO6RS_FAIL(
                ctx, CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                            "opaque graph fields require the original ObjectGraph identity order"));
        if (!binary_opaque_bool && (!f.m_pWriteGeneric || generic_ptr->m_format != f.m_id))
            LO6RS_FAIL(ctx, CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                                   "opaque properties require their original named-field format"));
    }
    return std::monostate{};
}
inline CResult<std::monostate> validate_profile_write_impl(const CObject& object, const CContext& c,
                                                           CCallStackDebugContext& ctx) {
    for (auto cls_ptr = &object.GetClassInfo(); cls_ptr; cls_ptr = cls_ptr->parent()) {
        auto profile = c.selectedProfileImpl(*cls_ptr, ctx);
        if (profile.encounteredError())
            return CResult<std::monostate>::propagateFailure(profile);
        if (profile.value()) {
            if (!object.dynamicProperties().empty() ||
                (object.genericData() &&
                 (!object.genericProperties().empty() || object.genericData()->m_unknownClassName)))
                LO6RS_FAIL(
                    ctx,
                    CError(ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
                           "selected class profile cannot emit undeclared retained properties"));
            break;
        }
    }
    return std::monostate{};
}
/// Check names and overrides before filtering native fields or writing payloads.
inline CResult<std::monostate>
validate_retained_fields_impl(const CObject& o, const CGenericData& retained,
                              const memory::Vector<CBoundField>& fields, bool binary_opaque_bool,
                              const CFormat& f, const CContext& c, CCallStackDebugContext& ctx) {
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
inline CResult<std::monostate> validate_field_budget_impl(const memory::Vector<CBoundField>& fields,
                                                          const CGenericData* generic_ptr,
                                                          bool dynamic_section_bool,
                                                          const CFormat& f, const CContext& c,
                                                          CCallStackDebugContext& ctx) {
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
                if (!opaque_emitted[i] &&
                    generic_ptr->m_properties[i].m_key == std::string_view(name)) {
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

/// Emit a reflected object body. Native framing, descriptor and schema failures
/// remain results; custom legacy format hooks retain their exception contract.
inline CResult<std::monostate> write_object_impl(std::ostream& s, const CObject& o,
                                                 const CFormat& f, const CContext& c,
                                                 CCallStackDebugContext& ctx) {
    using Status = CResult<std::monostate>;
    if (auto valid = detail::validate_object_write_impl(o, f, c, ctx); valid.encounteredError())
        return valid;
    CCallStackDebugContext::CFrame frame(
        ctx,
        {"write reflected object", {}, {}, std::string(o.GetClassInfo().name().m_programmatic)});
    // Profiles can project a member through an entirely different CType. The
    // native property constraint still applies, even to fields omitted by a
    // profile, just as it does at the end of a reflected read transaction.
    for (auto cls_ptr = &o.GetClassInfo(); cls_ptr; cls_ptr = cls_ptr->parent())
        for (const auto& property : cls_ptr->ownProperties())
            if (auto valid = property.validateConstraintImpl(o, ctx); valid.encounteredError())
                return valid;
    if (auto valid = detail::require_text_body_format_impl(f, c, ctx); valid.encounteredError())
        return valid;
    if (auto valid = detail::require_binary_inline_format_impl(f, c, ctx); valid.encounteredError())
        return valid;
    if (detail::context_execution(c).m_pTextClassBodies && o.genericData())
        LO6RS_FAIL(ctx,
                   CError("selected Text document bodies cannot preserve retained generic data"));
    if (detail::context_execution(c).m_pTextClassBodies &&
        detail::context_execution(c).m_pTextClassBodies->write(s, o, c))
        return std::monostate{};
    // Reflected bodies include the tagged dynamic section. Check its reader
    // vocabulary before emitting fields or invoking layout observers.
    if (auto valid = CObjectMetadataCoverage::reflectedFields(RetainedDataCoverage::NONE)
                         .validateDynamicPropertiesImpl(o, ctx);
        valid.encounteredError())
        return valid;
    if (detail::context_execution(c).m_observeObjectLayout)
        detail::context_execution(c).m_observeObjectLayout(o, c);
    if (auto valid = detail::validate_profile_write_impl(o, c, ctx); valid.encounteredError())
        return valid;
    auto selected = detail::fieldsImpl(o.GetClassInfo(), c, ctx);
    if (selected.encounteredError())
        return Status::propagateFailure(selected);
    auto fields = ::lo6rs::detail::take_fresh_success(std::move(selected));
    detail::CTranslationSources translated;
    for (auto& field : fields)
        if (field.m_pTranslationProfile)
            translated.prepareWrite(*field.m_pTranslationProfile, o);
    auto* binary_ptr = f.m_type == ilcpl::type_id<CBinary>()
                           ? detail::context_execution(c).m_pBinaryDocument
                           : nullptr;
    if (binary_ptr)
        if (auto valid = binary_ptr->registerObjectImpl(o.GetClassInfo(), c, ctx);
            valid.encounteredError())
            return valid;
    if (auto valid = detail::check_dynamic_schema_impl(o.GetClassInfo(), fields, ctx);
        valid.encounteredError())
        return valid;
    const bool dynamic_section_bool =
        dynamic_property_schema() && (!f.m_pNextField || !o.dynamicProperties().empty());
    const auto* generic_ptr = o.genericData();
    const bool binary_opaque_bool =
        binary_ptr && generic_ptr && binary_ptr->acceptsOpaque(*generic_ptr);
    // Reject incompatible provenance before resolving the retained class layout.
    if (auto valid = detail::validate_write_provenance_impl(o, binary_opaque_bool, ctx);
        valid.encounteredError())
        return valid;
    const memory::Vector<std::string>* binary_order_ptr = nullptr;
    if (binary_ptr) {
        auto order = binary_ptr->writeOrderImpl(o, c, ctx);
        if (order.encounteredError())
            return Status::propagateFailure(order);
        binary_order_ptr = order.value();
    }
    if (auto valid = detail::validate_retained_write_context_impl(o, f, c, binary_opaque_bool,
                                                                  binary_order_ptr != nullptr, ctx);
        valid.encounteredError())
        return valid;
    if (generic_ptr && (!generic_ptr->m_properties.empty() || generic_ptr->m_unknownClassName)) {
        if (c.knowledge().m_pAssetContext && c.knowledge().m_pAssetContext->frozen())
            c.validateObservation(detail::object_observation(o));
        if (!binary_opaque_bool)
            require_opaque_context(*generic_ptr, f, c);
        if (auto valid = detail::validate_retained_fields_impl(o, *generic_ptr, fields,
                                                               binary_opaque_bool, f, c, ctx);
            valid.encounteredError())
            return valid;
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
        LO6RS_FAIL(ctx, CError("unknown object cannot change its original schema"));
    if (auto valid = detail::validate_field_budget_impl(fields, generic_ptr, dynamic_section_bool,
                                                        f, c, ctx);
        valid.encounteredError())
        return valid;
    memory::Vector<detail::CWriteOrderEntry> binary_order;
    if (binary_order_ptr) {
        auto planned = detail::plan_retained_write_order_impl(*binary_order_ptr, fields,
                                                              generic_ptr, binary_opaque_bool, ctx);
        if (planned.encounteredError())
            return Status::propagateFailure(planned);
        binary_order = ::lo6rs::detail::take_fresh_success(std::move(planned));
    }
    const auto* layout_ptr = generic_ptr && generic_ptr->m_format == f.m_id &&
                                     generic_ptr->m_schema == schema && generic_ptr->m_layout &&
                                     f.m_pFieldLayout
                                 ? &*generic_ptr->m_layout
                                 : nullptr;
    const auto* result_layout_ptr = f.m_pResultFields ? f.m_pResultFields->m_pLayout : nullptr;
    auto start_field = [&](std::string_view name, std::string_view spelling,
                           bool opaque_bool) -> Status {
        if (layout_ptr) {
            auto it = layout_ptr->m_fields.find(memory::String(name));
            if (it == layout_ptr->m_fields.end() && f.m_pFieldLayout->m_pNewField &&
                spelling.empty()) {
                if (result_layout_ptr && result_layout_ptr->m_pNewField)
                    return result_layout_ptr->m_pNewField(s, name, ctx);
                f.m_pFieldLayout->m_pNewField(s, name);
                return std::monostate{};
            }
            auto prefix = it == layout_ptr->m_fields.end() ? std::string_view("\n  ")
                                                           : std::string_view(it->second.m_prefix);
            if (!opaque_bool && it != layout_ptr->m_fields.end())
                spelling = it->second.m_header;
            if (result_layout_ptr)
                return result_layout_ptr->m_pField(s, name, prefix, spelling, c, ctx);
            f.m_pFieldLayout->m_pField(s, name, prefix, spelling, c);
        } else if (opaque_bool && f.m_pWritePreservedHeader && !spelling.empty()) {
            if (f.m_pResultFields && f.m_pResultFields->m_pPreservedHeader)
                return detail::object_preserved_header_impl(s, f, name, spelling, c, ctx);
            f.m_pWritePreservedHeader(s, name, spelling, c);
        } else if (f.m_pResultFields)
            return detail::object_field_write_impl(s, f, name, c, ctx);
        else if (f.m_type == ilcpl::type_id<CText>() &&
                 detail::context_execution(c).m_pStreamTextSyntax)
            detail::text_object_field(s, name, c);
        else
            f.m_pFieldWrite(s, name);
        return std::monostate{};
    };
    auto end_field = [&]() -> Status {
        if (layout_ptr && result_layout_ptr)
            return result_layout_ptr->m_pFieldEnd(s, ctx);
        if (layout_ptr)
            f.m_pFieldLayout->m_pFieldEnd(s);
        else if (f.m_pResultFields)
            return detail::object_field_end_write_impl(s, f, c, ctx);
        else if (f.m_type == ilcpl::type_id<CText>() &&
                 detail::context_execution(c).m_pStreamTextSyntax)
            detail::put(s, detail::text_syntax(c).m_separator);
        else
            f.m_pFieldEndWrite(s);
        return std::monostate{};
    };
    auto write_field = [&](const detail::CBoundField& field) -> Status {
        CCallStackDebugContext::CFrame field_frame(
            ctx, {"write reflected field", {}, std::string(field.m_name)});
        if (binary_order_ptr) {
            auto representation = binary_ptr->recoveredField(o.GetClassInfo(), field.m_name);
            if (representation && representation->m_bDifferentLayout)
                LO6RS_FAIL(ctx, CError("missing typed override for retained binary layout"));
        }
        if (auto started = start_field(field.m_name, {}, false); started.encounteredError())
            return started;
        auto scoped = detail::field_context(f, c, o.GetClassInfo(), field);
        const auto& field_options = scoped ? *scoped : c;
        auto write = [&](std::ostream& target) -> Status {
            auto value = [&]() -> Status {
                if (field.m_pAdapter) {
                    const auto& source = field.m_pTranslationProfile
                                             ? translated.source(*field.m_pTranslationProfile)
                                             : o;
                    field.m_pAdapter->m_customWrite(target, source, f, field_options);
                } else {
                    const auto* property_ptr = field.m_pProperty;
                    if (field.type().supportsResultIO(f, field_options)) {
                        auto address = property_ptr->addressImpl(o, ctx);
                        if (address.encounteredError())
                            return Status::propagateFailure(address);
                        if (property_ptr->hasFieldType()) {
                            if (property_ptr->type().supportsResultValueOperations()) {
                                auto valid =
                                    property_ptr->type().validateImpl(address.value(), ctx);
                                if (valid.encounteredError())
                                    return valid;
                            } else
                                property_ptr->type().validate(address.value());
                        }
                        return field.type().writeImpl(target, address.value(), f, field_options,
                                                      ctx);
                    }
                    if (property_ptr->hasFieldType())
                        property_ptr->type().validate(property_ptr->address(o));
                    field.type().write(target, property_ptr->address(o), f, field_options);
                }
                return std::monostate{};
            };
            // The legacy continuation must still unwind if a result failure occurs.
            if (f.m_pFieldPayloadWrite) {
                detail::reflected_body(
                    [&](const auto& next) { f.m_pFieldPayloadWrite(target, field_options, next); },
                    [&] { (void)::lo6rs::detail::legacy_property_result(value()); });
                return std::monostate{};
            }
            return value();
        };
        const auto written = binary_ptr ? binary_ptr->writePayloadImpl(s, c, write, ctx) : write(s);
        if (written.encounteredError())
            return written;
        return end_field();
    };
    auto write_generic = [&](const CGenericProperty& p) -> Status {
        CCallStackDebugContext::CFrame field_frame(
            ctx, {"write retained field", {}, std::string(p.m_key)});
        if (auto started = start_field(p.m_key, p.m_headerSpelling, true);
            started.encounteredError())
            return started;
        if (binary_opaque_bool) {
            if (p.m_value.m_kind != CGenericValue::Kind::FRAGMENT || !p.m_value.m_children.empty())
                LO6RS_FAIL(ctx, CError("invalid opaque binary field representation"));
            if (p.m_bTypedBinary) {
                auto representation = binary_ptr->recoveredField(o.GetClassInfo(), p.m_key);
                if (!p.m_pPromoted || !p.m_pPromoted->descriptor() || !representation ||
                    std::none_of(representation->m_types.begin(), representation->m_types.end(),
                                 [&](const auto& type_ptr) {
                                     return type_ptr->equals(*p.m_pPromoted->descriptor());
                                 }))
                    LO6RS_FAIL(ctx,
                               CError("typed binary field does not match retained source layout"));
                auto written = binary_ptr->writePayloadImpl(
                    s, c,
                    [&](std::ostream& target) -> Status {
                        p.m_pPromoted->write(target, f, c); // legacy fallback storage codec
                        return std::monostate{};
                    },
                    ctx);
                if (written.encounteredError())
                    return written;
            } else {
                if (p.m_pPromoted)
                    LO6RS_FAIL(ctx, CError("invalid opaque binary field representation"));
                auto written = binary_ptr->writePayloadImpl(
                    s, c,
                    [&](std::ostream& target) {
                        return detail::write_bytes_impl(
                            target, std::string_view(p.m_value.m_spelling), ctx);
                    },
                    ctx);
                if (written.encounteredError())
                    return written;
            }
        } else if (f.m_pResultGeneric) {
            auto written = f.m_pResultGeneric->m_pWrite(s, p.m_value, c, ctx);
            if (written.encounteredError())
                return written;
        } else
            f.m_pWriteGeneric(s, p.m_value, c);
        return end_field();
    };
    if (layout_ptr && result_layout_ptr) {
        if (auto started = result_layout_ptr->m_pBegin(s, ctx); started.encounteredError())
            return started;
    } else if (layout_ptr)
        f.m_pFieldLayout->m_pBegin(s);
    else if (f.m_pResultFields) {
        if (auto started = detail::object_begin_write_impl(s, f, c, ctx);
            started.encounteredError())
            return started;
    } else if (f.m_type == ilcpl::type_id<CText>() &&
               detail::context_execution(c).m_pStreamTextSyntax)
        detail::text_object_begin(s, c);
    else
        f.m_pBeginWrite(s);
    memory::Vector<bool> emitted(fields.size());
    memory::Vector<bool> opaque_emitted(generic_ptr ? generic_ptr->m_properties.size() : 0);
    if (binary_order_ptr) {
        for (const auto& entry : binary_order) {
            if (entry.m_bOpaque) {
                if (auto written = write_generic(generic_ptr->m_properties[entry.m_index]);
                    written.encounteredError())
                    return written;
                opaque_emitted[entry.m_index] = true;
            } else {
                if (auto written = write_field(fields[entry.m_index]); written.encounteredError())
                    return written;
                emitted[entry.m_index] = true;
            }
        }
    } else if (generic_ptr && generic_ptr->m_format == f.m_id && generic_ptr->m_schema == schema) {
        for (auto& name : generic_ptr->m_order) {
            for (std::size_t i = 0; i < fields.size(); ++i)
                if (!emitted[i] && fields[i].m_name == name) {
                    if (auto written = write_field(fields[i]); written.encounteredError())
                        return written;
                    emitted[i] = true;
                }
            for (std::size_t i = 0; i < generic_ptr->m_properties.size(); ++i)
                if (!opaque_emitted[i] && generic_ptr->m_properties[i].m_key == name) {
                    if (auto written = write_generic(generic_ptr->m_properties[i]);
                        written.encounteredError())
                        return written;
                    opaque_emitted[i] = true;
                }
        }
    }
    for (std::size_t i = 0; i < fields.size(); ++i)
        if (!emitted[i] && !(generic_ptr && generic_ptr->m_unknownClassName))
            if (auto written = write_field(fields[i]); written.encounteredError())
                return written;
    if (generic_ptr)
        for (std::size_t i = 0; i < generic_ptr->m_properties.size(); ++i)
            if (!opaque_emitted[i])
                if (auto written = write_generic(generic_ptr->m_properties[i]);
                    written.encounteredError())
                    return written;
    if (dynamic_section_bool) {
        if (auto started = start_field(DYNAMIC_SECTION_NAME, {}, false); started.encounteredError())
            return started;
        auto write = [&](std::ostream& target) -> Status {
            if (detail::has_result_sequence(f, c)) {
                auto entry = c.sequenceElementImpl(ctx);
                if (entry.encounteredError())
                    return Status::propagateFailure(entry);
                auto item = entry.value().sequenceElementImpl(ctx);
                if (item.encounteredError())
                    return Status::propagateFailure(item);
                const auto properties = o.dynamicProperties();
                if (detail::supports_dynamic_section_result(f, c, entry.value()) &&
                    std::all_of(properties.begin(), properties.end(), [&](const auto& property) {
                        return property.m_value.descriptor()->supportsResultIO(f, item.value());
                    }))
                    return detail::write_dynamic_section_impl(target, o, f, c, ctx);
            }
            detail::write_dynamic_section(target, o, f, c); // legacy descriptor/sequence callback
            return std::monostate{};
        };
        auto written = binary_ptr ? binary_ptr->writePayloadImpl(s, c, write, ctx) : write(s);
        if (written.encounteredError())
            return written;
        if (auto ended = end_field(); ended.encounteredError())
            return ended;
    }
    if (layout_ptr && result_layout_ptr) {
        if (auto ended = result_layout_ptr->m_pEnd(s, layout_ptr->m_closing, c, ctx);
            ended.encounteredError())
            return ended;
    } else if (layout_ptr)
        f.m_pFieldLayout->m_pEnd(s, layout_ptr->m_closing, c);
    else if (f.m_pResultFields) {
        if (auto ended = detail::object_end_write_impl(s, f, c, ctx); ended.encounteredError())
            return ended;
    } else if (f.m_type == ilcpl::type_id<CText>() &&
               detail::context_execution(c).m_pStreamTextSyntax)
        detail::text_object_end(s, c);
    else
        f.m_pEndWrite(s);
    if (!s)
        LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_FAILURE, "write failed"));
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void write_object(std::ostream& s, const CObject& o, const CFormat& f,
                         const CContext& c = {}) {
    CCallStackDebugContext ctx;
    (void)::lo6rs::detail::legacy_property_result(write_object_impl(s, o, f, c, ctx));
}
#endif
} // namespace lo6rs::serialization
