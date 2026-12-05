/** @file
 * @brief Selection, identity bindings, object creation and reference navigation.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>
#include <lo6rs/editor/detail/collection_path.hpp>
#include <lo6rs/lists.hpp>
#include <lo6rs/reflection/unknown_object.hpp>

namespace lo6rs::editor {
inline CObject& Session::publish_owned(std::string id, std::shared_ptr<CObject> object) {
    // The identity is the last potentially allocating publication step.
    // Prepare the lifetime token and both vector capacities before binding.
    CObjectView view(*object);
    owned_.reserve(owned_.size() + 1);
    if (selected_.alive())
        navigation_.reserve(navigation_.size() + 1);
    bind_view(std::move(id), view);
    owned_.push_back(std::move(object));
    select_view(view);
    return *owned_.back();
}

inline void Session::bind_view(std::string id, CObjectView view) {
    auto& o = view.read();
    if (id.empty())
        throw std::invalid_argument("empty object identity");
    if (auto i = objects_.find(id); i != objects_.end() && i->second.alive())
        throw std::invalid_argument("duplicate object identity");
    for (auto& [key, v] : objects_)
        if (v.alive() && v.identity() == &o)
            throw std::invalid_argument("object already bound");
    objects_.insert_or_assign(std::move(id), view);
}

inline void Session::bind(std::string id, CObject& o) {
    bind_view(std::move(id), CObjectView(o));
}

inline void Session::bind(std::string id, const CObject& o) {
    bind_view(std::move(id), CObjectView(o));
}

inline std::vector<std::string> Session::object_names() const {
    std::vector<std::string> result;
    for (auto& [id, v] : objects_)
        if (v.alive())
            result.push_back(id);
    std::sort(result.begin(), result.end());
    return result;
}

inline CObject& Session::create(std::string_view class_name, std::string id) {
    history_.require_no_group();
    for (auto cls : class_registry())
        if (cls->name().programmatic == class_name)
            return publish_owned(std::move(id), memory::share(cls->create()));
    throw std::out_of_range("unknown class");
}

inline CObject& Session::duplicate(std::string id) {
    history_.require_no_group();
    auto& source = inspect();
    const auto* recovered = source.generic_data();
    auto obj = memory::share(recovered && recovered->unknown_class_name && recovered->unknown_base
                                 ? ::lo6rs::detail::make_unknown(*recovered->unknown_base)
                                 : source.class_info().create());
    for (auto p : source.class_info().properties()) {
        auto v = p->type().copy_value(p->address(source));
        p->assign(*obj, v);
    }
    if (auto data = source.generic_data())
        obj->replace_generic_data(std::make_unique<serialization::CGenericData>(*data));
    obj->set_dynamic_properties(source.dynamic_snapshot());
    return publish_owned(std::move(id), std::move(obj));
}

inline std::vector<std::pair<std::int32_t, Name>> Session::list_choices(std::string_view n) const {
    auto& t = property(n).type();
    if (t.kind() != TypeKind::list_item)
        throw std::invalid_argument("not a list reference");
    auto list = t.target_list();
    std::vector<std::pair<std::int32_t, Name>> result;
    for (auto id : list->ids())
        result.emplace_back(id, list->item_name(id));
    return result;
}

inline void Session::choose_list_item(std::string_view n, std::int32_t id) {
    auto& p = property(n);
    commit(p, p.type().list_value(id));
}

inline std::vector<std::string> Session::object_choices(std::string_view n) const {
    auto& t = property(n).type();
    if (t.kind() != TypeKind::pointer || !t.class_accessor())
        throw std::invalid_argument("not an object reference");
    std::vector<std::string> result;
    for (auto& [id, v] : objects_)
        if (v.alive() && (!v.read_only() || t.pointee_const()) &&
            v.read().class_info().is_a(*t.referenced_class()))
            result.push_back(id);
    std::sort(result.begin(), result.end());
    return result;
}

inline void Session::choose_object(std::string_view n, std::optional<std::string_view> id) {
    auto& p = property(n);
    if (!id) {
        commit(p, p.type().object_value(nullptr));
        return;
    }
    auto& v = objects_.at(std::string(*id));
    commit(p, p.type().object_value(&v.read(), v.read_only()));
}

inline void Session::select_view(CObjectView view) {
    (void)view.read();
    if (selected_.alive())
        navigation_.push_back(selected_);
    selected_ = view;
}

inline void Session::select(CObject& o) {
    select_view(CObjectView(o));
}

inline void Session::select(const CObject& o) {
    select_view(CObjectView(o));
}

inline void Session::select(std::string_view id) {
    select_view(objects_.at(std::string(id)));
}

inline CObject& Session::selected() const {
    return selected_.get();
}

inline const CObject& Session::inspect() const {
    return selected_.read();
}

inline bool Session::read_only() const noexcept {
    return selected_.read_only();
}

inline bool Session::back() {
    while (!navigation_.empty()) {
        auto v = navigation_.back();
        navigation_.pop_back();
        if (v.alive()) {
            selected_ = v;
            return true;
        }
    }
    return false;
}

inline void Session::follow_path(std::string_view n, std::span<const std::size_t> path) {
    auto& p = property(n);
    auto [type, value] = internal::locate_value(p.type(), p.address(inspect()), path);
    auto target = type->object_target(value);
    if (!target)
        throw std::invalid_argument("no object reference");
    for (auto& [id, v] : objects_)
        if (v.alive() && v.identity() == target) {
            if (read_only() || p.presentation() != PropertyPresentation::normal ||
                type->pointee_const() || v.read_only())
                select(v.read());
            else
                select_view(v);
            return;
        }
    if (type->can_follow_unbound_object()) {
        if (read_only() || p.presentation() != PropertyPresentation::normal ||
            type->pointee_const())
            select(*target);
        else
            select(*const_cast<CObject*>(target));
        return;
    }
    throw std::invalid_argument("reference is not a bound live object");
}

inline void Session::follow_path(std::string_view n, std::initializer_list<std::size_t> path) {
    follow_path(n, std::span<const std::size_t>(path.begin(), path.size()));
}

inline void Session::follow(std::string_view n) {
    follow_path(n, {});
}
} // namespace lo6rs::editor
