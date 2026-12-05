#pragma once

#include <cstdint>
#include <memory>
#include <utility>

namespace ilcpl {

using CallableId = std::uint64_t;
namespace callable_detail {
class CTarget;
struct CAccess;
} // namespace callable_detail

/// A retained callable identity. The target owns its closure or engine lease.
class CCallableHandle {
public:
    CCallableHandle() = default;
    [[nodiscard]] explicit operator bool() const noexcept {
        return static_cast<bool>(m_pTarget);
    }
    [[nodiscard]] CallableId id() const noexcept {
        return m_pTarget ? m_id : 0;
    }
    bool operator==(const CCallableHandle& other) const noexcept {
        return m_pTarget == other.m_pTarget;
    }

private:
    friend struct callable_detail::CAccess;
    CCallableHandle(std::shared_ptr<callable_detail::CTarget> target_ptr, CallableId id) noexcept
        : m_pTarget(std::move(target_ptr)), m_id(id) {}
    std::shared_ptr<callable_detail::CTarget> m_pTarget;
    CallableId m_id = 0;
};

} // namespace ilcpl
