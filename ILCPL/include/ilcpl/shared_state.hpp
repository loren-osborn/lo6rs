#pragma once

#include <ilcpl/boundary_value.hpp>

#include <string_view>
#include <vector>

namespace ilcpl {

/// Opt-in shared application variables. Cooperating bindings share this store
/// and an ObjectRegistry; engine-private variables and closures stay private.
/// The memory resource outlives the store and any values moved out of it.
class SharedState {
public:
    explicit SharedState(std::pmr::memory_resource* resource = std::pmr::get_default_resource())
        : entries_(resource) {}
    SharedState(const SharedState&) = delete;
    SharedState& operator=(const SharedState&) = delete;

    [[nodiscard]] std::size_t size() const noexcept {
        return entries_.size();
    }
    bool set(std::string_view name, const BoundaryValue& value) {
        if (name.empty() || !valid(value))
            return false;
        auto replacement = copy(value, entries_.get_allocator().resource());
        for (auto& entry : entries_) {
            if (entry.name == name) {
                auto old = std::move(entry.value);
                entry.value = std::move(replacement);
                return true;
            }
        }
        entries_.push_back(
            {std::pmr::string(name, entries_.get_allocator().resource()), std::move(replacement)});
        return true;
    }
    [[nodiscard]] std::optional<BoundaryValue>
    get(std::string_view name,
        std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        for (const auto& entry : entries_)
            if (entry.name == name)
                return copy(entry.value, resource);
        return {};
    }
    /// Remove the name and transfer its retained value to the caller. A moved
    /// string keeps the store's allocator; this does not move a native object.
    [[nodiscard]] std::optional<BoundaryValue> take(std::string_view name) {
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->name == name) {
                auto result = std::move(it->value);
                entries_.erase(it);
                return result;
            }
        }
        return {};
    }
    bool erase(std::string_view name) {
        return take(name).has_value();
    }

private:
    static bool valid(const BoundaryValue& value) noexcept {
        if (const auto* object = std::get_if<ObjectHandle>(&value))
            return static_cast<bool>(*object);
        if (const auto* callable = std::get_if<CallableHandle>(&value))
            return static_cast<bool>(*callable);
        return !value.valueless_by_exception();
    }
    static BoundaryValue copy(const BoundaryValue& value, std::pmr::memory_resource* resource) {
        if (const auto* text = std::get_if<std::pmr::string>(&value))
            return std::pmr::string(*text, resource);
        return value;
    }
    struct Entry {
        std::pmr::string name;
        BoundaryValue value;
    };
    std::pmr::vector<Entry> entries_;
};

} // namespace ilcpl
