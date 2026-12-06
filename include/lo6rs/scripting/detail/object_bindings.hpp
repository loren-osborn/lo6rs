/** @file
 * @brief Borrowed object identity and access checks for one scripting session.
 */
#pragma once
#include <lo6rs/scripting/value.hpp>
#include <lo6rs/reflection/object_view.hpp>

namespace lo6rs::scripting::detail {
/// Keeps stable token indices and never recycles an expired entry.
class CObjectBindings {
    mutable memory::Vector<CObjectView> m_objects;

public:
    CObjectToken bind(CObjectView view) {
        for (std::size_t i = 0; i < m_objects.size(); ++i)
            if (m_objects[i].alive() && m_objects[i].identity() == view.identity() &&
                m_objects[i].readOnly() == view.readOnly())
                return {i};
        m_objects.push_back(std::move(view));
        return {m_objects.size() - 1};
    }
    const CObjectView& view(CObjectToken t) const {
        if (t.m_id >= m_objects.size())
            throw std::out_of_range("invalid script object token");
        return m_objects[t.m_id];
    }
    const CObject& object(CObjectToken t) const {
        return view(t).read();
    }
    CObjectToken find(const CObject* o_ptr, bool read_only_bool = false) const {
        bool exposed_bool = false;
        for (std::size_t i = 0; i < m_objects.size(); ++i)
            if (m_objects[i].alive() && m_objects[i].identity() == o_ptr) {
                exposed_bool = true;
                if (m_objects[i].readOnly() == read_only_bool)
                    return {i};
            }
        if (exposed_bool && read_only_bool) {
            m_objects.emplace_back(*o_ptr);
            return {m_objects.size() - 1};
        }
        throw std::invalid_argument("object is not exposed with requested access");
    }
};
} // namespace lo6rs::scripting::detail
