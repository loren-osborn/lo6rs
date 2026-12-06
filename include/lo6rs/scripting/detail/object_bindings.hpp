/** @file
 * @brief Session-local script tokens backed by ILCPL guarded object handles.
 */
#pragma once
#include <lo6rs/scripting/value.hpp>
#include <lo6rs/reflection/object_view.hpp>
#include <ilcpl/object_handles.hpp>

namespace lo6rs::scripting::detail {
/// The ILCPL registry owns identity records, not the CObjects. A session copy
/// shares the backing registry but copies its token table, so new tokens in
/// either copy remain private to that table. Expired indices are never reused.
class CObjectBindings {
    std::shared_ptr<ilcpl::CObjectRegistry> m_pRegistry =
        memory::make_shared<ilcpl::CObjectRegistry>(memory::resource());
    mutable memory::Vector<ilcpl::CObjectHandle> m_objects;

public:
    // The application supplies the reflected native exposure callback so
    // this token table stays independent of configured format headers.
    template <class Borrow> CObjectToken bind(CObjectView view, Borrow&& borrow) {
        auto handle = borrow(*m_pRegistry, view);
        if (!handle)
            throw std::runtime_error("unable to register script object identity");
        for (std::size_t i = 0; i < m_objects.size(); ++i)
            if (m_objects[i] && m_objects[i].id() == handle.id() &&
                m_objects[i].isConst() == handle.isConst())
                return {i};
        m_objects.push_back(std::move(handle));
        return {m_objects.size() - 1};
    }
    ilcpl::CObjectRegistry& registry() noexcept {
        return *m_pRegistry;
    }
    // Cooperating ILCPL bindings can retain the registry independently of
    // this token table. The guarded entries still never own a CObject.
    std::shared_ptr<ilcpl::CObjectRegistry> registryOwner() const noexcept {
        return m_pRegistry;
    }
    CObjectToken nativeToken(const ilcpl::CObjectHandle& handle) const {
        if (!m_pRegistry->contains(handle))
            throw std::invalid_argument("expired or foreign native object handle");
        // Never import an arbitrary ILCPL object or unguarded borrowed handle:
        // only previously exposed CObjects have the LO6RS lifetime contract.
        bool known_bool = false;
        for (std::size_t i = 0; i < m_objects.size(); ++i) {
            const auto& existing = m_objects[i];
            if (!existing || existing.id() != handle.id())
                continue;
            if (existing.isConst() == handle.isConst())
                return {i};
            known_bool = true;
        }
        if (known_bool && handle.isConst()) {
            m_objects.push_back(handle);
            return {m_objects.size() - 1};
        }
        throw std::invalid_argument("native object is not exposed with requested access");
    }
    ilcpl::CObjectHandle nativeHandle(CObjectToken token) const {
        if (token.m_id >= m_objects.size())
            throw std::out_of_range("invalid script object token");
        const auto& handle = m_objects[token.m_id];
        if (!handle)
            throw std::runtime_error("object no longer alive");
        return handle;
    }
    CObjectView view(CObjectToken token) const {
        const auto handle = nativeHandle(token);
        if (auto* object_ptr = handle.getCompatible<CObject>())
            return CObjectView(*object_ptr);
        return CObjectView(*handle.getCompatible<const CObject>());
    }
    const CObject& object(CObjectToken token) const {
        return *nativeHandle(token).getCompatible<const CObject>();
    }
    CObjectToken find(const CObject* object_ptr, bool read_only_bool = false) const {
        ilcpl::CObjectHandle exposed;
        for (std::size_t i = 0; i < m_objects.size(); ++i) {
            const auto& handle = m_objects[i];
            if (handle && handle.getCompatible<const CObject>() == object_ptr) {
                exposed = handle;
                if (handle.isConst() == read_only_bool)
                    return {i};
            }
        }
        if (exposed && read_only_bool) {
            m_objects.push_back(exposed.asConst());
            return {m_objects.size() - 1};
        }
        throw std::invalid_argument("object is not exposed with requested access");
    }
};
} // namespace lo6rs::scripting::detail
