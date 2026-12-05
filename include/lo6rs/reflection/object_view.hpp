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
    bool m_readOnly{};

public:
    CObjectView() = default;
    explicit CObjectView(CObject& obj) : m_pPtr(&obj), m_pLife(obj.lifetime()) {}
    explicit CObjectView(const CObject& obj) : m_pPtr(&obj), m_pLife(obj.lifetime()), m_readOnly(true) {}
    bool alive() const noexcept {
        return m_pPtr && !m_pLife.expired();
    }
    const CObject* identity() const noexcept {
        return m_pPtr;
    }
    bool read_only() const noexcept {
        return m_readOnly;
    }
    const CObject& read() const {
        if (!alive())
            throw std::runtime_error("object no longer alive");
        return *m_pPtr;
    }
    CObject& get() const {
        if (m_readOnly)
            throw std::invalid_argument("read-only object");
        return const_cast<CObject&>(read());
    }
};
} // namespace lo6rs
