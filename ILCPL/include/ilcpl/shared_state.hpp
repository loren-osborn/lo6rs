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
    explicit CSharedState(std::pmr::memory_resource* pResource = std::pmr::get_default_resource())
        : m_entries(pResource) {}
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
        std::pmr::memory_resource* pResource = std::pmr::get_default_resource()) const {
        for (const auto& entry : m_entries)
            if (entry.m_name == name)
                return copy(entry.m_value, pResource);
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
        if (const auto* pObject = std::get_if<CObjectHandle>(&value))
            return static_cast<bool>(*pObject);
        if (const auto* pCallable = std::get_if<CCallableHandle>(&value))
            return static_cast<bool>(*pCallable);
        return !value.valueless_by_exception();
    }
    static BoundaryValue copy(const BoundaryValue& value, std::pmr::memory_resource* pResource) {
        if (const auto* pText = std::get_if<std::pmr::string>(&value))
            return std::pmr::string(*pText, pResource);
        return value;
    }
    struct CEntry {
        std::pmr::string m_name;
        BoundaryValue m_value;
    };
    std::pmr::vector<CEntry> m_entries;
};

} // namespace ilcpl
