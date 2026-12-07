/** @file
 * @brief Non-owning lifetime-checked native object views.
 */
#pragma once
#include <lo6rs/reflection/object.hpp>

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
    const CObject& read() const {
        if (!alive())
            throw std::runtime_error("object no longer alive");
        return *m_pPtr;
    }
    CObject& get() const {
        if (m_bReadOnly)
            throw std::invalid_argument("read-only object");
        return const_cast<CObject&>(read());
    }
};
} // namespace lo6rs
