/** @file
 * @brief Non-owning lifetime-checked native object views.
 */
#pragma once
#include <lo6rs/reflection/object_base.hpp>
#include <lo6rs/failure_reporting.hpp>
#include <stdexcept>

namespace lo6rs {
/// Non-retaining view; read/get reject expired identity and get rejects const views.
class CObjectView {
    const CObject* m_pPtr{};
    std::weak_ptr<int> m_pLife;
    bool m_bReadOnly{};

public:
    CObjectView() = default;
    explicit CObjectView(CObject& obj)
        : m_pPtr(&obj), m_pLife(obj.lifetime()), m_bReadOnly(obj.definitionObject()) {}
    explicit CObjectView(const CObject& obj)
        : m_pPtr(&obj), m_pLife(obj.lifetime()), m_bReadOnly(true) {}
    /// Non-owning sentinel for an external lifetime-checked handle registry.
    std::weak_ptr<const void> lifetimeToken() const noexcept {
        return m_pLife;
    }
    bool alive() const noexcept {
        return m_pPtr && !m_pLife.expired();
    }
    const CObject* identity() const noexcept {
        return m_pPtr;
    }
    bool readOnly() const noexcept {
        return m_bReadOnly;
    }
    /// Inspect a live object without requiring a native exception or retaining it.
    CResult<const CObject*> readImpl(CCallStackDebugContext& ctx) const {
        if (!alive())
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "object no longer alive"));
        return m_pPtr;
    }
    /// Mutable access additionally rejects definition and const views.
    CResult<CObject*> getImpl(CCallStackDebugContext& ctx) const {
        if (m_bReadOnly)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "read-only object"));
        const auto result = readImpl(ctx);
        if (result.encounteredError())
            return CResult<CObject*>::propagateFailure(result);
        return const_cast<CObject*>(result.value());
    }
    [[nodiscard]] CResult<const CObject*> tryRead() const {
        CCallStackDebugContext ctx;
        return readImpl(ctx);
    }
    [[nodiscard]] CResult<CObject*> tryGet() const {
        CCallStackDebugContext ctx;
        return getImpl(ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Transitional adapters preserve the historical exception categories.
    /// @exceptionsonly
    const CObject& read() const {
        const auto result = tryRead();
        if (result.encounteredError())
            throw std::runtime_error(result.getError()->what());
        return *result.value();
    }
    /// @exceptionsonly
    CObject& get() const {
        const auto result = tryGet();
        if (result.encounteredError()) {
            if (m_bReadOnly)
                throw std::invalid_argument(result.getError()->what());
            throw std::runtime_error(result.getError()->what());
        }
        return *result.value();
    }
#endif
};
} // namespace lo6rs
