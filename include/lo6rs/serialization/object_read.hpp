/** @file
 * @brief Staged reflected object decoding and transactional native publication.
 */
#pragma once
#include <lo6rs/serialization/population.hpp>
#include <lo6rs/detail/property_snapshot.hpp>
#include <lo6rs/serialization/dynamic_fields.hpp>
#include <lo6rs/serialization/text_body_dispatch.hpp>
#include <lo6rs/serialization/binary_inline_dispatch.hpp>
#include <lo6rs/serialization/read_options.hpp>
#include <lo6rs/serialization/asset_values.hpp>

namespace lo6rs::serialization {
namespace detail {
// Optional outer extent validation runs before native values are committed.
// Transitional: native failures are returned to the enclosing transaction;
// legacy custom format/translation callbacks still use their throwing contract.
inline CType::OperationResult read_object_checked_impl(std::istream& s, CObject& o,
                                const CFormat& f, const CContext& input_options,
                                CCallStackDebugContext& framing_context,
                                const std::function<void()>& check_end = {},
                                const std::function<void()>& finalize = {}) {
    using Status = CType::OperationResult;
    CCallStackDebugContext::CFrame body_frame(framing_context, {"read reflected object"});
    if (o.definitionObject() || o.GetClassInfo().inspectionOnly())
        LO6RS_FAIL(framing_context, CError("live metadata definitions are inspection-only"));
    CAssetReadScope asset_scope(input_options);
    const auto& options = asset_scope.options();
    if (const auto checked = detail::check_format_impl(f, framing_context); checked.encounteredError())
        return checked;
    // The outer transaction aggregates final native locations only after all
    // nested temporary values have been assigned. Graph/tree readers defer
    // this step until their complete population is available.
    std::optional<CContext> deferred;
    if (!detail::context_execution(options).m_bDeferUnknownPopulation &&
        (options.knowledge().m_pAssetContext || options.requestsUnknownRecovery() ||
         (o.genericData() && o.genericData()->m_unknownClassName))) {
        deferred = options;
        detail::context_execution(*deferred).m_bDeferUnknownPopulation = true;
    }
    const CContext& c = deferred ? *deferred : options;
    if (!c.limits().m_maxDepth)
        LO6RS_FAIL(framing_context, CError("object depth limit exceeded"));
    if (!c.classVisible(o.GetClassInfo()) ||
        (c.knowledge().m_pAssetContext && o.genericData() && o.genericData()->m_unknownClassName &&
         !c.acceptsDiscoveredFields()))
        LO6RS_FAIL(framing_context, CError("object class is not available in this asset context"));
    if (const auto checked = require_text_body_format_impl(f, c, framing_context); checked.encounteredError())
        return checked;
    if (const auto checked = require_binary_inline_format_impl(f, c, framing_context); checked.encounteredError())
        return checked;
    if (detail::context_execution(c).m_pTextClassBodies && o.genericData())
        LO6RS_FAIL(framing_context, CError("selected Text document bodies cannot preserve retained generic data"));
    if (detail::context_execution(c).m_pTextClassBodies &&
        detail::context_execution(c).m_pTextClassBodies->read(s, o, c, check_end, finalize)) {
        asset_scope.commit();
        return std::monostate{};
    }
    if (detail::context_execution(c).m_observeObjectLayout)
        detail::context_execution(c).m_observeObjectLayout(o, c);
    const bool shim_bool = detail::has_selected_profile(o.GetClassInfo(), c);
    auto selected = detail::fieldsImpl(o.GetClassInfo(), c, framing_context);
    if (selected.encounteredError())
        return Status::propagateFailure(selected);
    auto fields = ::lo6rs::detail::take_fresh_success(std::move(selected));
    auto* binary_ptr = f.m_type == ilcpl::type_id<CBinary>()
                           ? detail::context_execution(c).m_pBinaryDocument
                           : nullptr;
    const auto* binary_order_ptr = binary_ptr ? binary_ptr->readOrder(o.GetClassInfo(), c) : nullptr;
    detail::check_dynamic_schema(o.GetClassInfo(), fields);
    CDynamicPropertyBag dynamic;
    CTranslationSources translated;
    // Prepare in schema order, even when named fields arrive out of order.
    for (auto& field : fields)
        if (field.m_pTranslationProfile)
            translated.prepareRead(*field.m_pTranslationProfile);
    memory::Vector<std::function<Status()>> staged;
    staged.reserve(fields.size());
    auto stage_native = [&](const CProperty* property_ptr, memory::any value) {
        staged.push_back([property_ptr, &o, &framing_context, value = std::move(value)]() -> Status {
            if (property_ptr->supportsResultOperations())
                return property_ptr->assignImpl(o, value, framing_context);
            property_ptr->assign(o, value);
            return std::monostate{};
        });
    };
    auto stage = [&](const detail::CBoundField& field, std::istream& source) -> Status {
        CCallStackDebugContext::CFrame field_frame(framing_context, {"stage reflected field", {}, std::string(field.m_name)});
        auto scoped = detail::field_context(f, c, o.GetClassInfo(), field);
        const auto& field_options = scoped ? *scoped : c;
        auto read = [&]() -> Status {
            if (field.m_pAdapter) {
                auto& target = field.m_pTranslationProfile
                                   ? translated.source(*field.m_pTranslationProfile)
                                   : o;
                staged.push_back([apply = field.m_pAdapter->m_customStage(source, target, f, field_options)]() -> Status {
                    apply();
                    return std::monostate{};
                });
            } else {
                auto ptr = field.m_pProperty;
                if (ptr->hasFieldType())
                    ptr->type().requireReadReplacement(ptr->address(o));
                if (field.type().supportsResultIO(f, field_options)) {
                    auto value = field.type().readValueImpl(source, ptr->address(o), f, field_options, framing_context);
                    if (value.encounteredError())
                        return Status::propagateFailure(value);
                    stage_native(ptr, ::lo6rs::detail::take_fresh_success(std::move(value)));
                } else
                    stage_native(ptr, field.type().readValue(source, ptr->address(o), f, field_options));
            }
            return std::monostate{};
        };
        if (f.m_pFieldPayloadRead) {
            detail::reflected_body(
                [&](const auto& next) { f.m_pFieldPayloadRead(source, field_options, next); },
                [&] { (void)::lo6rs::detail::legacy_property_result(read()); });
            if (source.bad() || source.fail())
                LO6RS_FAIL(framing_context, CError(ErrorCode::INPUT_FAILURE, "field payload read failed"));
            return std::monostate{};
        }
        return read();
    };
    auto unknown_class =
        o.genericData() ? o.genericData()->m_unknownClassName : std::optional<memory::String>{};
    auto unknown_base = o.genericData() ? o.genericData()->m_unknownBase : CClassReference{};
    if (shim_bool && unknown_class)
        LO6RS_FAIL(framing_context, CError("selected class profile cannot reconstruct an unknown class"));
    if (!f.m_pNextField &&
        (fields.size() > c.limits().m_maxCollection ||
         (dynamic_property_schema() && fields.size() == c.limits().m_maxCollection)))
        LO6RS_FAIL(framing_context, CError("object field limit exceeded"));
    auto field_policy = [&] {
        return shim_bool       ? UnknownFieldPolicy::REJECT
               : unknown_class ? UnknownFieldPolicy::PRESERVE
                               : c.unknownFields();
    };
    if (unknown_class && !f.m_pNextField)
        LO6RS_FAIL(framing_context, CError("unknown object requires a named-field format"));
    std::unique_ptr<CGenericData> generic_ptr;
    memory::Vector<CGenericProperty> unknown;
    const bool configured_text_bool =
        f.m_type == ilcpl::type_id<CText>() && detail::context_execution(c).m_pStreamTextSyntax;
    if (f.m_pResultFields) {
        const auto status = detail::object_begin_read_impl(s, f, c, framing_context);
        if (status.encounteredError()) return status;
    } else if (configured_text_bool)
        detail::expect(s, detail::text_syntax(c).m_objectOpen);
    else
        f.m_pBeginRead(s);
    if (f.m_pNextField) {
        memory::Vector<bool> seen(fields.size());
        memory::Vector<memory::String> order;
        memory::UnorderedMap<std::string, bool> keys;
        auto next_header = [&]() -> CResult<std::optional<CFieldHeader>> {
            if (f.m_pResultFields && f.m_pResultFields->m_pNextHeader)
                return detail::object_next_header_impl(s, f, c, framing_context);
            if (configured_text_bool)
                return detail::text_object_header(s, c);
            if (f.m_pNextFieldHeader)
                return f.m_pNextFieldHeader(s, c);
            auto key = f.m_pNextField(s, c);
            if (!key)
                return std::optional<CFieldHeader>{};
            return std::optional<CFieldHeader>{CFieldHeader{std::move(*key), {}}};
        };
        std::optional<CObjectLayout> layout;
        if (f.m_pFieldLayout && f.m_pNextFieldHeader &&
            (field_policy() == UnknownFieldPolicy::PRESERVE ||
             field_policy() == UnknownFieldPolicy::DELEGATE))
            layout.emplace();
        auto layout_budget = c.limits().m_maxGraphBytes;
        for (;;) {
            std::string prefix;
            if (layout) {
                const auto* result_layout_ptr = f.m_pResultFields ? f.m_pResultFields->m_pLayout : nullptr;
                if (result_layout_ptr) {
                    auto space = result_layout_ptr->m_pReadSpace(s, layout_budget, framing_context);
                    if (space.encounteredError()) return Status::propagateFailure(space);
                    prefix = ::lo6rs::detail::take_fresh_success(std::move(space));
                } else
                    prefix = f.m_pFieldLayout->m_pReadSpace(s, layout_budget);
                layout_budget -= prefix.size();
            }
            auto next = next_header();
            if (next.encounteredError()) return Status::propagateFailure(next);
            auto header = ::lo6rs::detail::take_fresh_success(std::move(next));
            if (!header) {
                if (layout)
                    layout->m_closing = std::move(prefix);
                break;
            }
            if (layout) {
                if (header->m_spelling.size() > layout_budget)
                    LO6RS_FAIL(framing_context, CError("field layout byte limit exceeded"));
                layout_budget -= header->m_spelling.size();
                layout->m_fields.emplace(memory::String(header->m_key),
                                         CFieldLayout{std::move(prefix), header->m_spelling});
            }
            auto* key_ptr = &header->m_key;
            if (order.size() >= c.limits().m_maxCollection)
                LO6RS_FAIL(framing_context, CError("object field limit exceeded"));
            if (!keys.emplace(*key_ptr, true).second)
                LO6RS_FAIL(framing_context, CError("duplicate serialized field: " + *key_ptr));
            order.emplace_back(*key_ptr);
            auto i = std::find_if(fields.begin(), fields.end(),
                                  [&](auto& field) { return field.m_name == *key_ptr; });
            if (i != fields.end()) {
                seen[static_cast<std::size_t>(i - fields.begin())] = true;
                if (!shim_bool && asset_override_field(*i, f, c, o.GetClassInfo())) {
                    auto raw = f.m_pReadGeneric(s, c);
                    auto probe = value_probe_context(c);
                    std::optional<memory::any> native;
                    try {
                        std::istringstream captured(raw.render());
                        native =
                            i->type().readValue(captured, i->m_pProperty->address(o), f, probe);
                        i->type().validateBoxed(*native);
                        if (!f.m_pCompleteGenericValue(captured))
                            native.reset();
                    } catch (const CLegacyException&) {
                        native.reset();
                    } catch (const std::out_of_range&) {
                        native.reset();
                    } catch (const std::invalid_argument&) {
                        native.reset();
                    }
                    if (native) {
                        auto* property_ptr = i->m_pProperty;
                        stage_native(property_ptr, std::move(*native));
                    } else {
                        auto alternate_ptr =
                            asset_property_alternative(o.GetClassInfo(), *i->m_pProperty, raw, f, c);
                        if (!alternate_ptr)
                            throw CLegacyException("no lossless override for field: " + *key_ptr);
                        CGenericProperty override_field(*key_ptr, std::move(raw),
                                                        header->m_spelling);
                        override_field.m_pOverrideNative = i->m_pProperty;
                        override_field.m_pPromoted = std::move(alternate_ptr);
                        unknown.push_back(std::move(override_field));
                    }
                } else {
                    const auto status = stage(*i, s);
                    if (status.encounteredError()) return status;
                }
            } else if (*key_ptr == DYNAMIC_SECTION_NAME && dynamic_property_schema()) {
                dynamic = detail::read_dynamic_section(s, f, c);
            } else {
                if (*key_ptr == DYNAMIC_SECTION_NAME &&
                    field_policy() != UnknownFieldPolicy::PRESERVE)
                    throw CLegacyException("dynamic property section requires enabled title mode or explicit "
                                 "opaque preservation");
                if (field_policy() == UnknownFieldPolicy::REJECT)
                    LO6RS_FAIL(framing_context, CError("unknown serialized field: " + *key_ptr));
                auto value = f.m_pReadGeneric(s, c);
                if (field_policy() != UnknownFieldPolicy::IGNORE) {
                    CGenericProperty retained(*key_ptr, std::move(value),
                                              std::move(header->m_spelling));
                    if (asset_text_recovery(f, c))
                        retained.m_pPromoted = asset_scalar_alternative(retained.m_value, f, c);
                    unknown.push_back(std::move(retained));
                }
            }
            if (f.m_pResultFields) {
                const auto status = detail::object_field_end_read_impl(s, f, c, framing_context);
                if (status.encounteredError()) return status;
            } else if (configured_text_bool)
                detail::expect(s, detail::text_syntax(c).m_separator);
            else
                f.m_pFieldEndRead(s);
        }
        for (std::size_t i = 0; i < fields.size(); ++i)
            if (!seen[i] && (!unknown_class || shim_bool))
                LO6RS_FAIL(framing_context, CError("missing serialized field: " + std::string(fields[i].m_name)));
        if (!unknown.empty() || unknown_class) {
            generic_ptr = std::make_unique<CGenericData>();
            generic_ptr->m_format = f.m_id;
            generic_ptr->m_opaqueContext = opaque_context_key(f, c);
            generic_ptr->m_bGraphIdentityContext = c.hasReadIdentityContext();
            generic_ptr->m_unknownClassName = unknown_class;
            generic_ptr->m_unknownBase = std::move(unknown_base);
            generic_ptr->m_order = std::move(order);
            generic_ptr->m_layout = std::move(layout);
            generic_ptr->m_schema = field_schema(fields);
        }
    } else {
        // A retained Binary layout is a document-level contract. Capture the
        // original field order once, only if a field actually needs recovery.
        auto ensure_generic = [&] {
            if (generic_ptr)
                return;
            auto provenance_ptr = binary_ptr->opaqueProvenance();
            if (!provenance_ptr)
                throw CLegacyException("binary opaque recovery is unavailable");
            generic_ptr = std::make_unique<CGenericData>();
            generic_ptr->m_format = binary_ptr->opaqueFormatId();
            generic_ptr->m_bGraphIdentityContext = c.hasReadIdentityContext();
            generic_ptr->m_pStreamProvenance = std::move(provenance_ptr);
            generic_ptr->m_schema = field_schema(fields);
            for (const auto& key : *binary_order_ptr)
                generic_ptr->m_order.emplace_back(key);
        };
        auto recover_value = [&](std::string_view name, const CBinaryRecoveredField& representation,
                                 const CProperty* native_ptr) {
            // Framing and extent checks are independent of schema permissiveness.
            // Read the full bounded payload without interpreting it twice in the
            // original stream; the standard dictionary session stays available.
            CGenericValue raw;
            raw.m_kind = CGenericValue::Kind::FRAGMENT;
            binary_ptr->readPayload(s, c, [&](std::istream& source) {
                for (auto ch = source.rdbuf()->sbumpc(); ch != EOF; ch = source.rdbuf()->sbumpc()) {
                    if (raw.m_spelling.size() >= c.limits().m_maxGraphBytes)
                        throw CLegacyException("binary recovered field byte limit exceeded");
                    raw.m_spelling.push_back(static_cast<char>(ch));
                }
            });
            // Reuse only the physical value/dictionary services; the probe
            // must not resolve objects or publish new contextual definitions.
            auto probe = value_probe_context(c);
            detail::context_execution(probe).m_pBinaryDocument =
                detail::context_execution(c).m_pBinaryDocument;
            detail::context_execution(probe).m_pStreamValues =
                detail::context_execution(c).m_pStreamValues;
            detail::context_execution(probe).m_pStreamCollections =
                detail::context_execution(c).m_pStreamCollections;
            auto decode = [&](const CType& type, const void* current_ptr = nullptr) {
                std::istringstream source(std::string(raw.m_spelling));
                auto value = current_ptr ? type.readValue(source, current_ptr, f, probe)
                                         : type.readDefault(source, f, probe);
                type.validateBoxed(value);
                if (source.bad() || source.fail() || source.rdbuf()->sgetc() != EOF)
                    throw CLegacyException("binary recovered field extent mismatch");
                return value;
            };
            if (native_ptr && !representation.m_bDifferentLayout) {
                std::optional<memory::any> native;
                try {
                    native = decode(native_ptr->type(), native_ptr->address(o));
                } catch (const CLegacyException&) {
                } catch (const std::out_of_range&) {
                } catch (const std::invalid_argument&) {
                }
                if (native) {
                    stage_native(native_ptr, std::move(*native));
                    return;
                }
            }
            std::shared_ptr<const CFallbackValue> value_ptr;
            for (const auto& type_ptr : representation.m_types) {
                std::optional<memory::any> value;
                try {
                    value = decode(*type_ptr);
                } catch (const CLegacyException&) {
                } catch (const std::out_of_range&) {
                } catch (const std::invalid_argument&) {
                }
                if (value) {
                    value_ptr = memory::make_shared<CFallbackValue>(type_ptr, *value);
                    break;
                }
            }
            if (!value_ptr)
                throw CLegacyException("no valid descriptor for recovered binary field: " +
                             std::string(name));
            CGenericProperty retained(name, std::move(raw));
            retained.m_pOverrideNative = native_ptr;
            retained.m_pPromoted = std::move(value_ptr);
            retained.m_bTypedBinary = true;
            ensure_generic();
            binary_ptr->noteTypedRecovery();
            unknown.push_back(std::move(retained));
        };
        auto read_field = [&](const detail::CBoundField& field) -> Status {
            if (f.m_pResultFields) {
                const auto status = detail::object_field_read_impl(s, f, field.m_name, c, framing_context);
                if (status.encounteredError()) return status;
            } else
                f.m_pFieldRead(s, field.m_name);
            if (binary_ptr) {
                const auto representation =
                    c.acceptsDiscoveredFields()
                        ? binary_ptr->recoveredField(o.GetClassInfo(), field.m_name)
                        : nullptr;
                if (representation)
                    recover_value(field.m_name, *representation, field.m_pProperty);
                else
                    binary_ptr->readPayload(s, c,
                                            [&](std::istream& source) { (void)::lo6rs::detail::legacy_property_result(stage(field, source)); });
            } else {
                const auto status = stage(field, s);
                if (status.encounteredError()) return status;
            }
            if (f.m_pResultFields) {
                const auto status = detail::object_field_end_read_impl(s, f, c, framing_context);
                if (status.encounteredError()) return status;
            } else
                f.m_pFieldEndRead(s);
            return std::monostate{};
        };
        if (binary_order_ptr) {
            for (auto& name : *binary_order_ptr) {
                auto it = std::find_if(fields.begin(), fields.end(),
                                       [&](const auto& field) { return field.m_name == name; });
                if (it == fields.end()) {
                    if (field_policy() == UnknownFieldPolicy::PRESERVE) {
                        auto representation = c.acceptsDiscoveredFields()
                                                  ? binary_ptr->recoveredField(o.GetClassInfo(), name)
                                                  : nullptr;
                        if (representation)
                            recover_value(name, *representation, nullptr);
                        else {
                            ensure_generic();
                            unknown.emplace_back(name, binary_ptr->captureOpaque(s, c));
                        }
                    } else
                        binary_ptr->skipPayload(s, c);
                } else {
                    const auto status = read_field(*it);
                    if (status.encounteredError()) return status;
                }
            }
        } else
            for (auto& field : fields) {
                const auto status = read_field(field);
                if (status.encounteredError()) return status;
            }
        if (dynamic_property_schema()) {
            if (f.m_pResultFields) {
                const auto status = detail::object_field_read_impl(s, f, DYNAMIC_SECTION_NAME, c, framing_context);
                if (status.encounteredError()) return status;
            } else
                f.m_pFieldRead(s, DYNAMIC_SECTION_NAME);
            if (binary_ptr)
                binary_ptr->readPayload(s, c, [&](std::istream& source) {
                    dynamic = detail::read_dynamic_section(source, f, c);
                });
            else
                dynamic = detail::read_dynamic_section(s, f, c);
            if (f.m_pResultFields) {
                const auto status = detail::object_field_end_read_impl(s, f, c, framing_context);
                if (status.encounteredError()) return status;
            } else
                f.m_pFieldEndRead(s);
        }
    }
    if (f.m_pResultFields) {
        const auto status = detail::object_end_read_impl(s, f, c, framing_context);
        if (status.encounteredError()) return status;
    } else if (configured_text_bool)
        detail::expect(s, detail::text_syntax(c).m_objectClose);
    else
        f.m_pEndRead(s);
    if (shim_bool && !dynamic.empty())
        LO6RS_FAIL(framing_context, CError("selected class profile cannot reconstruct undeclared dynamic properties"));
    if (check_end)
        check_end();
    // Parse first, then commit. Generic values are installed only after the
    // native fields and delegated callbacks have succeeded.
    memory::Vector<::lo6rs::detail::CPropertySnapshot> snapshots;
    for (auto property_ptr : o.GetClassInfo().properties()) {
        if (property_ptr->supportsResultOperations()) {
            auto captured = ::lo6rs::detail::CPropertySnapshot::captureImpl(*property_ptr, o, framing_context);
            if (captured.encounteredError()) return Status::propagateFailure(captured);
            snapshots.push_back(::lo6rs::detail::take_fresh_success(std::move(captured)));
        } else
            snapshots.push_back(::lo6rs::detail::CPropertySnapshot::capture(*property_ptr, o));
    }
    auto previous_ptr =
        o.genericData() ? std::make_unique<CGenericData>(*o.genericData()) : nullptr;
    auto previous_dynamic_ptr = o.copyDynamicData();
    auto rollback = [&]() -> Status {
        LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(framing_context);
        CCallStackDebugContext::CFrame frame(framing_context, {"rollback object properties"});
        std::optional<Status> first_failure;
        for (const auto& snapshot : snapshots) {
            try {
                if (snapshot.m_pProperty->supportsResultOperations()) {
                    const auto restored = snapshot.restoreImpl(o, framing_context);
                    if (restored.encounteredError() && !first_failure)
                        first_failure.emplace(restored);
                } else
                    snapshot.restore(o);
            } catch (...) {
                if (!first_failure)
                    first_failure.emplace(::lo6rs::detail::prepare_failure(framing_context,
                        CError("native assignment threw")));
            }
        }
        // Restore retained state even when an independent native setter failed.
        o.replaceGenericData(std::move(previous_ptr));
        o.replaceDynamicData(std::move(previous_dynamic_ptr));
        if (first_failure)
            return *first_failure;
        return std::monostate{};
    };
    auto apply_transaction = [&]() -> Status {
        for (auto& apply : staged) {
            const auto status = apply();
            if (status.encounteredError())
                return status;
        }
        translated.apply(o);
        for (auto& p : unknown) {
            auto policy = field_policy();
            if (policy == UnknownFieldPolicy::DELEGATE) {
                if (o.handleUnknownProperty(p.m_key, p.m_value))
                    continue;
                policy = c.policy().m_unknownFallback;
            }
            if (policy == UnknownFieldPolicy::PRESERVE) {
                if (!p.m_pOverrideNative && declared_property_name(o.GetClassInfo(), p.m_key))
                    LO6RS_FAIL(framing_context, CError("generic property collides with declared property"));
                generic_ptr->m_properties.push_back(std::move(p));
            } else if (policy != UnknownFieldPolicy::IGNORE)
                LO6RS_FAIL(framing_context, CError("unhandled unknown property: " + std::string(p.m_key)));
        }
        for (auto property_ptr : o.GetClassInfo().properties()) {
            if (property_ptr->supportsResultOperations()) {
                const auto valid = property_ptr->validateImpl(o, framing_context);
                if (valid.encounteredError())
                    return valid;
            } else
                property_ptr->validate(o);
        }
        if (generic_ptr && generic_ptr->m_properties.empty() && !generic_ptr->m_unknownClassName)
            generic_ptr.reset();
        o.replaceGenericData(std::move(generic_ptr));
        o.setDynamicProperties(std::move(dynamic));
        if (deferred) {
            CObject* roots[] = {&o};
            auto root_span = std::span(roots);
            memory::Vector<std::shared_ptr<const CUnknownClass>> classes;
            memory::Vector<std::shared_ptr<const CUnknownPropertySet>> properties;
            detail::CUnknownPopulationBuilder::finalize(root_span, f, c, classes, properties);
        }
        if (finalize)
            finalize();
        asset_scope.commit();
        return std::monostate{};
    };
    // Legacy application callbacks can still throw. Native result failures
    // instead reach rollback as values; do not throw between property apply
    // and rollback, or run rollback twice when the result is finally adapted.
    std::optional<Status> failure;
    try {
        const auto applied = apply_transaction();
        if (applied.hasValue())
            return applied;
        failure.emplace(applied);
    } catch (...) {
        std::optional<Status> restored;
        try {
            restored.emplace(rollback());
        } catch (...) {
            throw CLegacyException("rollback failed: native assignment threw");
        }
        if (restored->encounteredError())
            throw CLegacyException(ErrorCode::UNSPECIFIED,
                "rollback failed: " + restored->describeError(), restored->shareError());
        throw;
    }
    std::optional<Status> restored;
    try {
        restored.emplace(rollback());
    } catch (...) {
        throw CLegacyException(ErrorCode::UNSPECIFIED,
            "rollback failed: native assignment threw", failure->shareError());
    }
    if (restored->encounteredError())
        LO6RS_FAIL(framing_context, CError(ErrorCode::UNSPECIFIED,
            "rollback failed: " + restored->describeError(), failure->shareError()));
    return *failure;
}
// Legacy public and configured-document adapters retain the historical catches.
inline void read_object_checked(std::istream& s, CObject& o, const CFormat& f,
                                const CContext& input_options,
                                const std::function<void()>& check_end,
                                const std::function<void()>& finalize = {}) {
    CCallStackDebugContext context;
    const auto status = read_object_checked_impl(s, o, f, input_options, context, check_end, finalize);
    if (status.encounteredError() && status.getError()->code() == ErrorCode::INVALID_PROPERTY_STORAGE)
        throw std::invalid_argument(status.describeError());
    (void)::lo6rs::detail::legacy_property_result(status);
}
} // namespace detail
/// Parse and validate a body before publishing native values. Roll back registered
/// state on failure; arbitrary external side effects of user callbacks are not reversible.
inline void read_object(std::istream& s, CObject& o, const CFormat& f,
                        const CContext& options = {}) {
    detail::read_object_checked(s, o, f, options, {});
}
} // namespace lo6rs::serialization
