/** @file
 * @brief Operation-local diagnostic scopes and scoped failure reporting policy.
 */
#pragma once
#include <lo6rs/config.hpp>
#include <lo6rs/error.hpp>
#include <exception>
#include <memory>
#include <utility>
#include <vector>

namespace lo6rs {
/// The public entry point selects the initial reporting policy.
enum class ErrorPropagation { RETURN_ERROR, THROW_EXCEPTION };

/// Explicitly passed, operation-local semantic call stack. Neither copyable nor
/// movable: active guards borrow this context. Do not share across concurrent calls.
class CCallStackDebugContext {
public:
    class CFrame;
#if LO6RS_ENABLE_EXCEPTIONS
    class CPropagationScope;
#endif

private:
#if LO6RS_ENABLE_EXCEPTIONS
    /// @throwingoptin
    ErrorPropagation m_propagation;
#endif
    std::vector<CErrorFrame> m_frames;
#if LO6RS_ENABLE_EXCEPTIONS
    /// @throwingoptin
    std::size_t m_modeDepth{};
#endif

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
#if LO6RS_ENABLE_EXCEPTIONS
        : m_propagation(propagation)
#endif
    {
        validateMode(propagation);
    }
    CCallStackDebugContext(const CCallStackDebugContext&) = delete;
    CCallStackDebugContext& operator=(const CCallStackDebugContext&) = delete;
    ~CCallStackDebugContext() {
        if (!m_frames.empty())
            std::terminate();
#if LO6RS_ENABLE_EXCEPTIONS
        if (m_modeDepth)
            std::terminate();
#endif
    }
    [[nodiscard]] ErrorPropagation propagation() const noexcept {
#if LO6RS_ENABLE_EXCEPTIONS
        return m_propagation;
#else
        return ErrorPropagation::RETURN_ERROR;
#endif
    }

    /// Add one semantic frame until scope exit. Context-owned storage avoids
    /// dangling borrowed links and retains capacity for subsequent scopes.
    class CFrame {
        CCallStackDebugContext& m_context;
        const std::size_t m_index;

    public:
        CFrame(CCallStackDebugContext& context, CErrorFrame frame)
            : m_context(context), m_index(context.m_frames.size()) {
            m_context.m_frames.push_back(std::move(frame));
        }
        CFrame(const CFrame&) = delete;
        CFrame& operator=(const CFrame&) = delete;
        ~CFrame() {
            if (m_context.m_frames.size() != m_index + 1)
                std::terminate();
            m_context.m_frames.pop_back();
        }
        /// Update evidence while this scope is active; snapshots remain unchanged.
        void setBytesConsumed(std::size_t count) noexcept {
            if (m_index >= m_context.m_frames.size())
                std::terminate();
            m_context.m_frames[m_index].m_bytesConsumed = count;
        }
    };

#if LO6RS_ENABLE_EXCEPTIONS
    /// Temporarily override mode without losing active diagnostic frames.
    /// @throwingoptin
    class CPropagationScope {
        /// @throwingoptin
        CCallStackDebugContext& m_context;
        /// @throwingoptin
        const std::size_t m_depth;
        /// @throwingoptin
        const ErrorPropagation m_previous;

    public:
        /// @throwingoptin
        CPropagationScope(CCallStackDebugContext& context, ErrorPropagation propagation) noexcept
            : m_context(context), m_depth(context.m_modeDepth), m_previous(context.m_propagation) {
            validateMode(propagation);
            m_context.m_propagation = propagation;
            ++m_context.m_modeDepth;
        }
        /// @throwingoptin
        CPropagationScope(const CPropagationScope&) = delete;
        /// @throwingoptin
        CPropagationScope& operator=(const CPropagationScope&) = delete;
        /// @throwingoptin
        ~CPropagationScope() {
            if (m_context.m_modeDepth != m_depth + 1)
                std::terminate();
            m_context.m_propagation = m_previous;
            --m_context.m_modeDepth;
        }
    };
#endif

    /// Capture owned, immutable frames in outer-to-inner order, optionally
    /// surrounding existing evidence. The active reporting policy is not evidence.
    [[nodiscard]] std::shared_ptr<const CErrorContext>
    snapshot(std::shared_ptr<const CErrorContext> inner_ptr = {}) const {
        for (auto it = m_frames.rbegin(); it != m_frames.rend(); ++it)
            inner_ptr =
                std::make_shared<const CErrorContext>(CErrorContext{*it, std::move(inner_ptr)});
        return inner_ptr;
    }
};
} // namespace lo6rs

/// Select return-error mode until the enclosing lexical scope exits.
/// Use as a declaration statement in a braced scope. This changes LO6RS
/// reporting policy, not compiler exception handling or foreign exceptions.
#if LO6RS_ENABLE_EXCEPTIONS
/// @throwingoptin
#define LO6RS_DETAIL_PROPAGATION_JOIN2(a, b) a##b
/// @throwingoptin
#define LO6RS_DETAIL_PROPAGATION_JOIN(a, b) LO6RS_DETAIL_PROPAGATION_JOIN2(a, b)
#define LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(context)                                                 \
    [[maybe_unused]] ::lo6rs::CCallStackDebugContext::CPropagationScope                            \
    LO6RS_DETAIL_PROPAGATION_JOIN(lo6rs_return_errors_scope_,                                      \
                                  __COUNTER__)((context), ::lo6rs::ErrorPropagation::RETURN_ERROR)
#else
#define LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(context)
#endif
