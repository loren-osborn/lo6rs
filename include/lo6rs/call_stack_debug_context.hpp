/** @file
 * @brief Operation-local diagnostic scopes and scoped failure reporting policy.
 */
#pragma once
#include <lo6rs/config.hpp>
#include <lo6rs/error.hpp>
#include <exception>
#include <memory>
#include <utility>

namespace lo6rs {
/// The public entry point selects the initial reporting policy.
enum class ErrorPropagation { RETURN_ERROR, THROW_EXCEPTION };

/// Explicitly passed, operation-local semantic call stack. Neither copyable nor
/// movable: active guards borrow this context. Do not share across concurrent calls.
class CCallStackDebugContext {
public:
    class CFrame;
    class CPropagationScope;

private:
    ErrorPropagation m_propagation;
    CFrame* m_pTop{};
    CPropagationScope* m_pModeScope{};

    static void validateMode(ErrorPropagation propagation) noexcept {
        if (propagation == ErrorPropagation::RETURN_ERROR)
            return;
#if LO6RS_ENABLE_EXCEPTIONS
        if (propagation == ErrorPropagation::THROW_EXCEPTION)
            return;
#endif
        std::terminate();
    }

public:
    explicit CCallStackDebugContext(
        ErrorPropagation propagation = ErrorPropagation::RETURN_ERROR) noexcept
        : m_propagation(propagation) {
        validateMode(propagation);
    }
    CCallStackDebugContext(const CCallStackDebugContext&) = delete;
    CCallStackDebugContext& operator=(const CCallStackDebugContext&) = delete;
    ~CCallStackDebugContext() {
        if (m_pTop || m_pModeScope)
            std::terminate();
    }
    [[nodiscard]] ErrorPropagation propagation() const noexcept {
        return m_propagation;
    }

    /// Add one semantic frame until scope exit. The link itself does not allocate.
    class CFrame {
        friend class CCallStackDebugContext;
        CCallStackDebugContext& m_context;
        CFrame* const m_pPrevious;
        CErrorFrame m_frame;

    public:
        CFrame(CCallStackDebugContext& context, CErrorFrame frame)
            : m_context(context), m_pPrevious(context.m_pTop), m_frame(std::move(frame)) {
            m_context.m_pTop = this;
        }
        CFrame(const CFrame&) = delete;
        CFrame& operator=(const CFrame&) = delete;
        ~CFrame() {
            if (m_context.m_pTop != this)
                std::terminate();
            m_context.m_pTop = m_pPrevious;
        }
        /// Update evidence while this scope is active; snapshots remain unchanged.
        void setBytesConsumed(std::size_t count) noexcept {
            m_frame.m_bytesConsumed = count;
        }
    };

    /// Temporarily override mode without losing active diagnostic frames.
    /// Requesting throw mode in a disabled build is a programming violation.
    class CPropagationScope {
        CCallStackDebugContext& m_context;
        CPropagationScope* const m_pPrevious;
        const ErrorPropagation m_previous;

    public:
        CPropagationScope(CCallStackDebugContext& context, ErrorPropagation propagation) noexcept
            : m_context(context), m_pPrevious(context.m_pModeScope),
              m_previous(context.m_propagation) {
            validateMode(propagation);
            m_context.m_propagation = propagation;
            m_context.m_pModeScope = this;
        }
        CPropagationScope(const CPropagationScope&) = delete;
        CPropagationScope& operator=(const CPropagationScope&) = delete;
        ~CPropagationScope() {
            if (m_context.m_pModeScope != this)
                std::terminate();
            m_context.m_propagation = m_previous;
            m_context.m_pModeScope = m_pPrevious;
        }
    };

    /// Capture owned, immutable frames in outer-to-inner order, optionally
    /// surrounding existing evidence. The active reporting policy is not evidence.
    [[nodiscard]] std::shared_ptr<const CErrorContext>
    snapshot(std::shared_ptr<const CErrorContext> inner_ptr = {}) const {
        for (auto* ptr = m_pTop; ptr; ptr = ptr->m_pPrevious)
            inner_ptr = std::make_shared<const CErrorContext>(
                CErrorContext{ptr->m_frame, std::move(inner_ptr)});
        return inner_ptr;
    }
};
} // namespace lo6rs
