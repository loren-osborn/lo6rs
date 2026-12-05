/** @file
 * @brief Borrowed object identity and access checks for one scripting session.
 */
#pragma once
#include <lo6rs/scripting/value.hpp>
#include <lo6rs/reflection/object_view.hpp>

namespace lo6rs::scripting::detail {
/// Keeps stable token indices and never recycles an expired entry.
class CObjectBindings {
    mutable memory::Vector<CObjectView> objects_;

public:
    CObjectToken bind(CObjectView view) {
        for (std::size_t i = 0; i < objects_.size(); ++i)
            if (objects_[i].alive() && objects_[i].identity() == view.identity() &&
                objects_[i].read_only() == view.read_only())
                return {i};
        objects_.push_back(std::move(view));
        return {objects_.size() - 1};
    }
    const CObjectView& view(CObjectToken t) const {
        if (t.id >= objects_.size())
            throw std::out_of_range("invalid script object token");
        return objects_[t.id];
    }
    const CObject& object(CObjectToken t) const {
        return view(t).read();
    }
    CObjectToken find(const CObject* o, bool read_only = false) const {
        bool exposed = false;
        for (std::size_t i = 0; i < objects_.size(); ++i)
            if (objects_[i].alive() && objects_[i].identity() == o) {
                exposed = true;
                if (objects_[i].read_only() == read_only)
                    return {i};
            }
        if (exposed && read_only) {
            objects_.emplace_back(*o);
            return {objects_.size() - 1};
        }
        throw std::invalid_argument("object is not exposed with requested access");
    }
};
} // namespace lo6rs::scripting::detail
