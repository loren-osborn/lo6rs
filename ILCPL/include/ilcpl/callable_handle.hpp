#pragma once

#include <cstdint>
#include <memory>
#include <utility>

namespace ilcpl {

using CallableId = std::uint64_t;
namespace callable_detail {
class Target;
struct Access;
} // namespace callable_detail

/// A retained callable identity. The target owns its closure or engine lease.
class CallableHandle {
public:
    CallableHandle() = default;
    [[nodiscard]] explicit operator bool() const noexcept {
        return static_cast<bool>(target_);
    }
    [[nodiscard]] CallableId id() const noexcept {
        return target_ ? id_ : 0;
    }
    bool operator==(const CallableHandle& other) const noexcept {
        return target_ == other.target_;
    }

private:
    friend struct callable_detail::Access;
    CallableHandle(std::shared_ptr<callable_detail::Target> target, CallableId id) noexcept
        : target_(std::move(target)), id_(id) {}
    std::shared_ptr<callable_detail::Target> target_;
    CallableId id_ = 0;
};

} // namespace ilcpl
