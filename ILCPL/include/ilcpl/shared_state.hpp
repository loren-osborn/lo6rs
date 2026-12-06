#pragma once

#include <ilcpl/boundary_value.hpp>

#include <string_view>
#include <vector>

namespace ilcpl {

/// Opt-in shared application variables. Cooperating bindings share this store
/// and an ObjectRegistry; engine-private variables and closures stay private.
/// The memory resource outlives the store and any values moved out of it.
class CSharedState {
public:
    explicit CSharedState(
        std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource())
        : m_entries(resource_ptr) {}
    CSharedState(const CSharedState&) = delete;
    CSharedState& operator=(const CSharedState&) = delete;

    [[nodiscard]] std::size_t size() const noexcept {
        return m_entries.size();
    }
    bool set(std::string_view name, const BoundaryValue& value) {
        if (name.empty() || !valid(value))
            return false;
        auto replacement = copy(value, m_entries.get_allocator().resource());
        for (auto& entry : m_entries) {
            if (entry.m_name == name) {
                auto old = std::move(entry.m_value);
                entry.m_value = std::move(replacement);
                return true;
            }
        }
        m_entries.push_back(
            {std::pmr::string(name, m_entries.get_allocator().resource()), std::move(replacement)});
        return true;
    }
    [[nodiscard]] std::optional<BoundaryValue>
    get(std::string_view name,
        std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        for (const auto& entry : m_entries)
            if (entry.m_name == name)
                return copy(entry.m_value, resource_ptr);
        return {};
    }
    /// Remove the name and transfer its retained value to the caller. A moved
    /// string keeps the store's allocator; this does not move a native object.
    [[nodiscard]] std::optional<BoundaryValue> take(std::string_view name) {
        for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
            if (it->m_name == name) {
                auto result = std::move(it->m_value);
                m_entries.erase(it);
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
        if (const auto* object_ptr = std::get_if<CObjectHandle>(&value))
            return static_cast<bool>(*object_ptr);
        if (const auto* callable_ptr = std::get_if<CCallableHandle>(&value))
            return static_cast<bool>(*callable_ptr);
        return !value.valueless_by_exception();
    }
    static BoundaryValue copy(const BoundaryValue& value, std::pmr::memory_resource* resource_ptr) {
        if (const auto* text_ptr = std::get_if<std::pmr::string>(&value))
            return std::pmr::string(*text_ptr, resource_ptr);
        return value;
    }
    struct CEntry {
        std::pmr::string m_name;
        BoundaryValue m_value;
    };
    std::pmr::vector<CEntry> m_entries;
};

} // namespace ilcpl
