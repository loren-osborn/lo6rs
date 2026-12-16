/** @file
 * @brief Reversible reflected edit targets and value snapshots.
 */
#pragma once
#include <lo6rs/serialization/generic_edits.hpp>
#include <lo6rs/reflection/object_view.hpp>
#include <lo6rs/detail/property_snapshot.hpp>
#include <variant>

namespace lo6rs::editor::internal {
using EditStatus = CResult<std::monostate>;
struct CGenericStructure {};
struct CDynamicStructure {};

// Temporary bridge for legacy application callbacks. Keep their exact native
// exception separately from result diagnostics; native failures need no catch.
struct CEditFailure {
    EditStatus m_status;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::exception_ptr m_pLegacy;
#endif
    std::shared_ptr<const CEditFailure> m_pPrimary, m_pRestoration;
};

template <class T> struct CEditAttempt {
    CResult<T> m_result;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::exception_ptr m_pLegacy{};
#endif

    explicit CEditAttempt(CResult<T> result) : m_result(std::move(result)) {}
    CEditFailure failure() const {
        return {EditStatus::propagateFailure(m_result),
#if LO6RS_HAS_EXCEPTIONS
                m_pLegacy,
#endif
                {},
                {}};
    }
};

#if LO6RS_HAS_EXCEPTIONS
// Only call this at a legacy callback/descriptor boundary. Never use it to
// turn a native result operation into a throwing operation and back again.
/// @exceptionsonly
template <class T, bool CaptureNonStandard = true, class Operation>
CEditAttempt<T> legacy_edit_attempt(CCallStackDebugContext& ctx, Operation&& operation) {
    try {
        return CEditAttempt<T>(CResult<T>(std::invoke(std::forward<Operation>(operation))));
    } catch (const CLegacyException& error) {
        auto diagnostic = ::lo6rs::detail::prepare_failure(
            ctx, CError(error.code(), error.what(), error.shareError()));
        CEditAttempt<T> attempt{static_cast<CResult<T>>(diagnostic)};
        attempt.m_pLegacy = std::current_exception();
        return attempt;
    } catch (const std::exception& error) {
        auto diagnostic = ::lo6rs::detail::prepare_failure(ctx, CError(error.what()));
        CEditAttempt<T> attempt{static_cast<CResult<T>>(diagnostic)};
        attempt.m_pLegacy = std::current_exception();
        return attempt;
    } catch (...) {
        if constexpr (!CaptureNonStandard)
            throw;
        auto diagnostic =
            ::lo6rs::detail::prepare_failure(ctx, CError("legacy editor callback failed"));
        CEditAttempt<T> attempt{static_cast<CResult<T>>(diagnostic)};
        attempt.m_pLegacy = std::current_exception();
        return attempt;
    }
}

// Legacy callers still catch runtime_error. Both original failures survive a
// failed rollback, including typed native diagnostics and arbitrary exceptions.
/// @exceptionsonly
class CEditRollbackException final : public CLegacyException {
    /// @exceptionsonly
    CEditFailure m_failure;

public:
    /// @exceptionsonly
    explicit CEditRollbackException(CEditFailure failure)
        : CLegacyException(failure.m_status.shareError(), failure.m_status.shareContext()),
          m_failure(std::move(failure)) {}
    /// @exceptionsonly
    const CEditFailure& failure() const noexcept {
        return m_failure;
    }
};

/// @exceptionsonly
[[noreturn]] inline void raise_edit_failure(CEditFailure failure) {
    if (failure.m_pRestoration)
        throw CEditRollbackException(std::move(failure));
    if (failure.m_pLegacy)
        std::rethrow_exception(failure.m_pLegacy);
    if (failure.m_status.getError()->code() == ErrorCode::UNKNOWN_PROPERTY)
        throw std::out_of_range(failure.m_status.getError()->what());
    // Preserve legacy range/type categories until the public editor API migrates.
    (void)::lo6rs::detail::legacy_property_result(failure.m_status);
    std::terminate(); // failure() is only called for a failed result.
}
#endif

inline CEditFailure edit_rollback_failure(CEditFailure primary, CEditFailure restoration,
                                          CCallStackDebugContext& ctx, std::string_view message) {
    auto diagnostic = ::lo6rs::detail::prepare_failure(
        ctx, CError(ErrorCode::UNSPECIFIED,
                    std::string(message) + ": " + restoration.m_status.describeError(),
                    primary.m_status.shareError()));
    return {static_cast<EditStatus>(diagnostic),
#if LO6RS_HAS_EXCEPTIONS
            {},
#endif
            std::make_shared<const CEditFailure>(std::move(primary)),
            std::make_shared<const CEditFailure>(std::move(restoration))};
}

/// A change owns snapshots but only borrows the target object. The target kind
/// determines the snapshot type; structural changes use whole-bag snapshots.
struct CChange {
    CObjectView m_object;
    std::variant<const CProperty*, std::string, CGenericStructure, CDynamicStructure> m_target;
    memory::any m_before, m_after;

    /// Capture the actual current value; replay may follow external native edits.
    CEditAttempt<memory::any> snapshotImpl(CCallStackDebugContext& ctx) const;
    /// One assignment or exact restoration, without recursively rolling back a
    /// failed restoration. The transaction owner decides which snapshots to restore.
    CEditAttempt<std::monostate> applyValueImpl(const memory::any& value, bool restore_bool,
                                                CCallStackDebugContext& ctx) const;
    /// Apply a checked edit, or restore an exact snapshot during rollback.
    /// On a partially failed assignment restore the previous native value.
    std::optional<CEditFailure> applyImpl(const memory::any& value, const memory::any& current,
                                          bool restore_bool, CCallStackDebugContext& ctx) const;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void apply(const memory::any& value, const memory::any& current,
               bool restore_bool = false) const {
        CCallStackDebugContext ctx;
        if (auto failure = applyImpl(value, current, restore_bool, ctx))
            raise_edit_failure(std::move(*failure));
    }
#endif
};

inline CEditAttempt<memory::any> CChange::snapshotImpl(CCallStackDebugContext& ctx) const {
    LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(ctx);
    const auto object = m_object.getImpl(ctx);
    if (object.encounteredError())
        return CEditAttempt<memory::any>(CResult<memory::any>::propagateFailure(object));
    auto& o = *object.value();
    if (auto target_ptr = std::get_if<const CProperty*>(&m_target)) {
        const auto& p = **target_ptr;
#if LO6RS_HAS_EXCEPTIONS
        if (!p.supportsResultOperations())
            return legacy_edit_attempt<memory::any>(
                ctx, [&] { return ::lo6rs::detail::copy_property_value(p, o); });
#endif
        return CEditAttempt<memory::any>(p.copyImpl(o, ctx));
    }
    if (std::holds_alternative<CGenericStructure>(m_target))
        return CEditAttempt<memory::any>(memory::any(serialization::generic_snapshot(o)));
    if (std::holds_alternative<CDynamicStructure>(m_target)) {
        // Dynamic descriptors may still have only legacy lifetime operations.
#if LO6RS_HAS_EXCEPTIONS
        for (const auto& entry : o.dynamicProperties())
            if (!entry.m_value.descriptor()->supportsResultValueOperations())
                return legacy_edit_attempt<memory::any>(
                    ctx, [&] { return memory::any(o.dynamicSnapshot()); });
#endif
        auto snapshot = o.dynamicSnapshotImpl(ctx);
        if (snapshot.encounteredError())
            return CEditAttempt<memory::any>(CResult<memory::any>::propagateFailure(snapshot));
        return CEditAttempt<memory::any>(
            memory::any(::lo6rs::detail::take_fresh_success(std::move(snapshot))));
    }
    for (auto& field : o.genericProperties())
        if (field.m_key == std::string_view(std::get<std::string>(m_target)))
            return CEditAttempt<memory::any>(memory::any(field));
    auto diagnostic = ::lo6rs::detail::prepare_failure(
        ctx, CError(ErrorCode::UNKNOWN_PROPERTY, "unknown generic property"));
    return CEditAttempt<memory::any>(static_cast<CResult<memory::any>>(diagnostic));
}
inline CEditAttempt<std::monostate> CChange::applyValueImpl(const memory::any& value,
                                                            bool restore_bool,
                                                            CCallStackDebugContext& ctx) const {
    LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(ctx);
    const auto object = m_object.getImpl(ctx);
    if (object.encounteredError())
        return CEditAttempt<std::monostate>(EditStatus::propagateFailure(object));
    auto& o = *object.value();
    if (auto target_ptr = std::get_if<const CProperty*>(&m_target)) {
        const auto& p = **target_ptr;
#if LO6RS_HAS_EXCEPTIONS
        if (!(restore_bool ? p.supportsResultOperations() : p.supportsResultInteraction()))
            return legacy_edit_attempt<std::monostate>(ctx, [&] {
                if (restore_bool)
                    p.restore(o, value);
                else
                    p.assignInteraction(o, value);
                return std::monostate{};
            });
#endif
        return CEditAttempt<std::monostate>(restore_bool ? p.restoreImpl(o, value, ctx)
                                                         : p.assignInteractionImpl(o, value, ctx));
    }
    if (std::holds_alternative<CGenericStructure>(m_target)) {
        if (const auto* data_ptr = memory::any_cast<serialization::GenericSnapshot>(&value)) {
            serialization::replace_generic_snapshot(o, *data_ptr);
            return CEditAttempt<std::monostate>(std::monostate{});
        }
    } else if (std::holds_alternative<CDynamicStructure>(m_target)) {
        if (const auto* data_ptr = memory::any_cast<CDynamicPropertyBag>(&value)) {
#if LO6RS_HAS_EXCEPTIONS
            for (const auto& entry : data_ptr->entries())
                if (!entry.m_value.descriptor()->supportsResultValueOperations())
                    return legacy_edit_attempt<std::monostate>(ctx, [&] {
                        o.setDynamicProperties(*data_ptr);
                        return std::monostate{};
                    });
#endif
            auto copy = data_ptr->copyImpl(ctx);
            if (copy.encounteredError())
                return CEditAttempt<std::monostate>(EditStatus::propagateFailure(copy));
            return CEditAttempt<std::monostate>(o.setDynamicPropertiesImpl(
                ::lo6rs::detail::take_fresh_success(std::move(copy)), ctx));
        }
    } else if (const auto* field_ptr = memory::any_cast<serialization::CGenericProperty>(&value)) {
        return CEditAttempt<std::monostate>(o.replaceGenericPropertyImpl(*field_ptr, ctx));
    }
    auto diagnostic = ::lo6rs::detail::prepare_failure(
        ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong editor snapshot type"));
    return CEditAttempt<std::monostate>(static_cast<EditStatus>(diagnostic));
}
inline std::optional<CEditFailure> CChange::applyImpl(const memory::any& value,
                                                      const memory::any& current, bool restore_bool,
                                                      CCallStackDebugContext& ctx) const {
    const auto applied = applyValueImpl(value, restore_bool, ctx);
    if (applied.m_result.hasValue())
        return std::nullopt;
    if (std::holds_alternative<const CProperty*>(m_target) && m_object.alive() &&
        !m_object.readOnly()) {
        const auto restored = applyValueImpl(current, true, ctx);
        if (restored.m_result.encounteredError())
            return edit_rollback_failure(applied.failure(), restored.failure(), ctx,
                                         "editor rollback failed");
    }
    return applied.failure();
}
} // namespace lo6rs::editor::internal
