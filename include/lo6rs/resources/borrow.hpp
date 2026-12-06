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
    using Payload = typename List::PayloadType;
    std::shared_ptr<List> m_pOwner;
    List* m_pList = nullptr;
    std::int32_t m_index = NULL_RESOURCE_INDEX;
    Payload* m_pPayload = nullptr;

public:
    explicit CResourceBorrow(List& list, std::int32_t index, std::shared_ptr<List> owner_ptr = {})
        : m_pOwner(std::move(owner_ptr)) {
        list.retain(index);
        try {
            m_pPayload = std::addressof(list.get(index));
        } catch (...) {
            list.release(index);
            throw;
        }
        m_pList = &list;
        m_index = index;
    }
    CResourceBorrow(const CResourceBorrow&) = delete;
    CResourceBorrow& operator=(const CResourceBorrow&) = delete;
    CResourceBorrow(CResourceBorrow&& other) noexcept
        : m_pOwner(std::move(other.m_pOwner)),
          m_pList(std::exchange(other.m_pList, nullptr)),
          m_index(std::exchange(other.m_index, NULL_RESOURCE_INDEX)),
          m_pPayload(std::exchange(other.m_pPayload, nullptr)) {}
    CResourceBorrow& operator=(CResourceBorrow&&) = delete;
    ~CResourceBorrow() {
        if (m_pList)
            m_pList->release(m_index);
    }
    explicit operator bool() const noexcept {
        return m_pPayload != nullptr;
    }
    Payload& get() const& {
        if (!m_pPayload)
            throw std::logic_error("empty resource borrow");
        return *m_pPayload;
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
