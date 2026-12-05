/** @file
 * @brief Non-owning lifetime-checked native object views.
 */
#pragma once
#include <lo6rs/reflection/object.hpp>

namespace lo6rs {
/// Non-retaining view; read/get reject expired identity and get rejects const views.
class CObjectView {
    const CObject* ptr_{};
    std::weak_ptr<int> life_;
    bool read_only_{};

public:
    CObjectView() = default;
    explicit CObjectView(CObject& obj) : ptr_(&obj), life_(obj.lifetime()) {}
    explicit CObjectView(const CObject& obj) : ptr_(&obj), life_(obj.lifetime()), read_only_(true) {}
    bool alive() const noexcept {
        return ptr_ && !life_.expired();
    }
    const CObject* identity() const noexcept {
        return ptr_;
    }
    bool read_only() const noexcept {
        return read_only_;
    }
    const CObject& read() const {
        if (!alive())
            throw std::runtime_error("object no longer alive");
        return *ptr_;
    }
    CObject& get() const {
        if (read_only_)
            throw std::invalid_argument("read-only object");
        return const_cast<CObject&>(read());
    }
};
} // namespace lo6rs
