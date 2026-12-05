/** @file
 * @brief Scoped retaining access to a catalog-owned payload.
 */
#pragma once
#include <lo6rs/resources/policies.hpp>
#include <memory>
#include <utility>

namespace lo6rs::resources {
/// A short-lived external retain for safe payload access across explicit purge.
/// The catalog remains the sole payload owner and must outlive the borrow.
template <class List> class CResourceBorrow {
    using Payload = typename List::payload_type;
    List* list_ = nullptr;
    std::int32_t index_ = null_resource_index;
    Payload* payload_ = nullptr;

public:
    explicit CResourceBorrow(List& list, std::int32_t index) {
        list.retain(index);
        try {
            payload_ = std::addressof(list.get(index));
        } catch (...) {
            list.release(index);
            throw;
        }
        list_ = &list;
        index_ = index;
    }
    CResourceBorrow(const CResourceBorrow&) = delete;
    CResourceBorrow& operator=(const CResourceBorrow&) = delete;
    CResourceBorrow(CResourceBorrow&& other) noexcept
        : list_(std::exchange(other.list_, nullptr)),
          index_(std::exchange(other.index_, null_resource_index)),
          payload_(std::exchange(other.payload_, nullptr)) {}
    CResourceBorrow& operator=(CResourceBorrow&&) = delete;
    ~CResourceBorrow() {
        if (list_)
            list_->release(index_);
    }
    explicit operator bool() const noexcept {
        return payload_ != nullptr;
    }
    Payload& get() const& {
        if (!payload_)
            throw std::logic_error("empty resource borrow");
        return *payload_;
    }
    Payload& get() const&& = delete;
    Payload& operator*() const& {
        return get();
    }
    Payload& operator*() const&& = delete;
    Payload* operator->() const& {
        return std::addressof(get());
    }
    Payload* operator->() const&& = delete;
};
} // namespace lo6rs::resources
