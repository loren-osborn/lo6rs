/** @file
 * @brief Selection, identity bindings, object creation and reference navigation.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>
#include <lo6rs/editor/detail/collection_path.hpp>
#include <lo6rs/lists.hpp>
#include <lo6rs/reflection/unknown_object.hpp>

namespace lo6rs::editor {
inline CObject& CSession::publishOwned(std::string id, std::shared_ptr<CObject> object_ptr) {
    // The identity is the last potentially allocating publication step.
    // Prepare the lifetime token and both vector capacities before binding.
    CObjectView view(*object_ptr);
    m_owned.reserve(m_owned.size() + 1);
    if (m_selected.alive())
        m_navigation.reserve(m_navigation.size() + 1);
    bindView(std::move(id), view);
    m_owned.push_back(std::move(object_ptr));
    selectView(view);
    return *m_owned.back();
}

inline void CSession::bindView(std::string id, CObjectView view) {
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
    bindView(std::move(id), CObjectView(o));
}

inline void CSession::bind(std::string id, const CObject& o) {
    bindView(std::move(id), CObjectView(o));
}

inline std::vector<std::string> CSession::objectNames() const {
    std::vector<std::string> result;
    for (auto& [id, v] : m_objects)
        if (v.alive())
            result.push_back(id);
    std::sort(result.begin(), result.end());
    return result;
}

inline CObject& CSession::create(std::string_view class_name, std::string id) {
    m_history.requireNoGroup();
    if (auto cls_ptr = serialization::detail::graph_class(
            class_name, serialization::format<serialization::CBinary>(), m_compatibilityContext))
        return publishOwned(std::move(id), memory::share(cls_ptr->create()));
    throw std::out_of_range("unknown class");
}

inline CObject& CSession::duplicate(std::string id) {
    m_history.requireNoGroup();
    auto& source = inspect();
    const auto* recovered_ptr = source.genericData();
    auto obj_ptr = memory::share(recovered_ptr && recovered_ptr->m_unknownClassName &&
                                         recovered_ptr->m_unknownBase.get()
                                     ? ::lo6rs::detail::make_unknown(*recovered_ptr->m_unknownBase.get())
                                     : source.GetClassInfo().create());
    for (auto property_ptr : source.GetClassInfo().properties()) {
        auto v = property_ptr->type().copyValue(property_ptr->address(source));
        property_ptr->assign(*obj_ptr, v);
    }
    if (auto data_ptr = source.genericData())
        obj_ptr->replaceGenericData(std::make_unique<serialization::CGenericData>(*data_ptr));
    obj_ptr->setDynamicProperties(source.dynamicSnapshot());
    return publishOwned(std::move(id), std::move(obj_ptr));
}

inline std::vector<std::pair<std::int32_t, CName>> CSession::listChoices(std::string_view n) const {
    const auto& p = property(n);
    auto& t = p.interactionType();
    if (t.kind() != TypeKind::LIST_ITEM)
        throw std::invalid_argument("not a list reference");
    auto list_ptr = t.targetListFor(t.copyValue(p.address(inspect())));
    std::vector<std::pair<std::int32_t, CName>> result;
    for (auto id : list_ptr->ids())
        result.emplace_back(id, list_ptr->itemName(id));
    return result;
}

inline void CSession::chooseListItem(std::string_view n, std::int32_t id) {
    auto& p = property(n);
    commit(p, p.interactionType().listValueLike(
                  id, p.interactionType().copyValue(p.address(inspect()))));
}

inline std::vector<std::string> CSession::objectChoices(std::string_view n) const {
    auto& t = property(n).interactionType();
    if (t.kind() != TypeKind::POINTER || !t.classAccessor())
        throw std::invalid_argument("not an object reference");
    std::vector<std::string> result;
    for (auto& [id, v] : m_objects)
        if (v.alive() && (!v.readOnly() || t.pointeeConst()) &&
            v.read().GetClassInfo().isA(*t.referencedClass()))
            result.push_back(id);
    std::sort(result.begin(), result.end());
    return result;
}

inline void CSession::chooseObject(std::string_view n, std::optional<std::string_view> id) {
    auto& p = property(n);
    if (!id) {
        commit(p, p.interactionType().objectValue(nullptr));
        return;
    }
    auto& v = m_objects.at(std::string(*id));
    commit(p, p.interactionType().objectValue(&v.read(), v.readOnly()));
}

inline void CSession::selectView(CObjectView view) {
    if (!m_compatibilityContext.classVisible(view.read().GetClassInfo()))
        throw std::invalid_argument("class not visible in editor context");
    if (m_selected.alive())
        m_navigation.push_back(m_selected);
    m_selected = view;
}

inline void CSession::select(CObject& o) {
    selectView(CObjectView(o));
}

inline void CSession::select(const CObject& o) {
    selectView(CObjectView(o));
}

inline void CSession::select(std::string_view id) {
    selectView(m_objects.at(std::string(id)));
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

inline void CSession::followPath(std::string_view n, std::span<const std::size_t> path) {
    auto& p = property(n);
    auto [type, value] = internal::locate_value(p.interactionType(), p.address(inspect()), path);
    auto target_ptr = type->objectTarget(value);
    if (!target_ptr)
        throw std::invalid_argument("no object reference");
    // A standalone edit of an embedded child cannot revalidate its parent.
    const bool constrained_child_bool = p.hasConstraint() && type->kind() == TypeKind::OBJECT;
    for (auto& [id, v] : m_objects)
        if (v.alive() && v.identity() == target_ptr) {
            if (readOnly() || p.presentation() != PropertyPresentation::NORMAL ||
                constrained_child_bool || type->pointeeConst() || v.readOnly())
                select(v.read());
            else
                selectView(v);
            return;
        }
    if (type->canFollowUnboundObject()) {
        if (readOnly() || p.presentation() != PropertyPresentation::NORMAL ||
            constrained_child_bool || type->pointeeConst())
            select(*target_ptr);
        else
            select(*const_cast<CObject*>(target_ptr));
        return;
    }
    throw std::invalid_argument("reference is not a bound live object");
}

inline void CSession::followPath(std::string_view n, std::initializer_list<std::size_t> path) {
    followPath(n, std::span<const std::size_t>(path.begin(), path.size()));
}

inline void CSession::follow(std::string_view n) {
    followPath(n, {});
}
} // namespace lo6rs::editor
