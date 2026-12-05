/** @file
 * @brief Selection, identity bindings, object creation and reference navigation.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>
#include <lo6rs/editor/detail/collection_path.hpp>
#include <lo6rs/lists.hpp>
#include <lo6rs/reflection/unknown_object.hpp>

namespace lo6rs::editor {
inline CObject& CSession::publish_owned(std::string id, std::shared_ptr<CObject> pObject) {
    // The identity is the last potentially allocating publication step.
    // Prepare the lifetime token and both vector capacities before binding.
    CObjectView view(*pObject);
    m_owned.reserve(m_owned.size() + 1);
    if (m_selected.alive())
        m_navigation.reserve(m_navigation.size() + 1);
    bind_view(std::move(id), view);
    m_owned.push_back(std::move(pObject));
    select_view(view);
    return *m_owned.back();
}

inline void CSession::bind_view(std::string id, CObjectView view) {
    auto& o = view.read();
    if (id.empty())
        throw std::invalid_argument("empty object identity");
    if (auto i = m_objects.find(id); i != m_objects.end() && i->second.alive())
        throw std::invalid_argument("duplicate object identity");
    for (auto& [key, v] : m_objects)
        if (v.alive() && v.identity() == &o)
            throw std::invalid_argument("object already bound");
    m_objects.insert_or_assign(std::move(id), view);
}

inline void CSession::bind(std::string id, CObject& o) {
    bind_view(std::move(id), CObjectView(o));
}

inline void CSession::bind(std::string id, const CObject& o) {
    bind_view(std::move(id), CObjectView(o));
}

inline std::vector<std::string> CSession::object_names() const {
    std::vector<std::string> result;
    for (auto& [id, v] : m_objects)
        if (v.alive())
            result.push_back(id);
    std::sort(result.begin(), result.end());
    return result;
}

inline CObject& CSession::create(std::string_view class_name, std::string id) {
    m_history.require_no_group();
    for (auto pCls : class_registry())
        if (pCls->name().programmatic == class_name)
            return publish_owned(std::move(id), memory::share(pCls->create()));
    throw std::out_of_range("unknown class");
}

inline CObject& CSession::duplicate(std::string id) {
    m_history.require_no_group();
    auto& source = inspect();
    const auto* pRecovered = source.genericData();
    auto pObj = memory::share(pRecovered && pRecovered->unknown_class_name && pRecovered->unknown_base
                                 ? ::lo6rs::detail::make_unknown(*pRecovered->unknown_base)
                                 : source.classInfo().create());
    for (auto pP : source.classInfo().properties()) {
        auto v = pP->type().copyValue(pP->address(source));
        pP->assign(*pObj, v);
    }
    if (auto pData = source.genericData())
        pObj->replaceGenericData(std::make_unique<serialization::CGenericData>(*pData));
    pObj->setDynamicProperties(source.dynamicSnapshot());
    return publish_owned(std::move(id), std::move(pObj));
}

inline std::vector<std::pair<std::int32_t, CName>> CSession::list_choices(std::string_view n) const {
    auto& t = property(n).type();
    if (t.kind() != TypeKind::LIST_ITEM)
        throw std::invalid_argument("not a list reference");
    auto list = t.targetList();
    std::vector<std::pair<std::int32_t, CName>> result;
    for (auto id : list->ids())
        result.emplace_back(id, list->item_name(id));
    return result;
}

inline void CSession::choose_list_item(std::string_view n, std::int32_t id) {
    auto& p = property(n);
    commit(p, p.type().listValue(id));
}

inline std::vector<std::string> CSession::object_choices(std::string_view n) const {
    auto& t = property(n).type();
    if (t.kind() != TypeKind::POINTER || !t.classAccessor())
        throw std::invalid_argument("not an object reference");
    std::vector<std::string> result;
    for (auto& [id, v] : m_objects)
        if (v.alive() && (!v.readOnly() || t.pointeeConst()) &&
            v.read().classInfo().isA(*t.referencedClass()))
            result.push_back(id);
    std::sort(result.begin(), result.end());
    return result;
}

inline void CSession::choose_object(std::string_view n, std::optional<std::string_view> id) {
    auto& p = property(n);
    if (!id) {
        commit(p, p.type().objectValue(nullptr));
        return;
    }
    auto& v = m_objects.at(std::string(*id));
    commit(p, p.type().objectValue(&v.read(), v.readOnly()));
}

inline void CSession::select_view(CObjectView view) {
    (void)view.read();
    if (m_selected.alive())
        m_navigation.push_back(m_selected);
    m_selected = view;
}

inline void CSession::select(CObject& o) {
    select_view(CObjectView(o));
}

inline void CSession::select(const CObject& o) {
    select_view(CObjectView(o));
}

inline void CSession::select(std::string_view id) {
    select_view(m_objects.at(std::string(id)));
}

inline CObject& CSession::selected() const {
    return m_selected.get();
}

inline const CObject& CSession::inspect() const {
    return m_selected.read();
}

inline bool CSession::readOnly() const noexcept {
    return m_selected.readOnly();
}

inline bool CSession::back() {
    while (!m_navigation.empty()) {
        auto v = m_navigation.back();
        m_navigation.pop_back();
        if (v.alive()) {
            m_selected = v;
            return true;
        }
    }
    return false;
}

inline void CSession::follow_path(std::string_view n, std::span<const std::size_t> path) {
    auto& p = property(n);
    auto [type, value] = internal::locate_value(p.type(), p.address(inspect()), path);
    auto pTarget = type->objectTarget(value);
    if (!pTarget)
        throw std::invalid_argument("no object reference");
    for (auto& [id, v] : m_objects)
        if (v.alive() && v.identity() == pTarget) {
            if (readOnly() || p.presentation() != PropertyPresentation::NORMAL ||
                type->pointeeConst() || v.readOnly())
                select(v.read());
            else
                select_view(v);
            return;
        }
    if (type->canFollowUnboundObject()) {
        if (readOnly() || p.presentation() != PropertyPresentation::NORMAL ||
            type->pointeeConst())
            select(*pTarget);
        else
            select(*const_cast<CObject*>(pTarget));
        return;
    }
    throw std::invalid_argument("reference is not a bound live object");
}

inline void CSession::follow_path(std::string_view n, std::initializer_list<std::size_t> path) {
    follow_path(n, std::span<const std::size_t>(path.begin(), path.size()));
}

inline void CSession::follow(std::string_view n) {
    follow_path(n, {});
}
} // namespace lo6rs::editor
