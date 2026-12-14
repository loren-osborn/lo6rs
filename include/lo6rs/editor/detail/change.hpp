/** @file
 * @brief Reversible reflected edit targets and value snapshots.
 */
#pragma once
#include <lo6rs/serialization/generic_edits.hpp>
#include <lo6rs/reflection/object_view.hpp>
#include <lo6rs/detail/property_snapshot.hpp>
#include <variant>

namespace lo6rs::editor::internal {
struct CGenericStructure {};
struct CDynamicStructure {};
/// A change owns snapshots but only borrows the target object. The target kind
/// determines the snapshot type; structural changes use whole-bag snapshots.
struct CChange {
    CObjectView m_object;
    std::variant<const CProperty*, std::string, CGenericStructure, CDynamicStructure> m_target;
    memory::any m_before, m_after;
    /// Capture the actual current value; replay may follow external native edits.
    memory::any snapshot() const;
    /// Apply a checked edit, or restore an exact snapshot during rollback.
    /// Restore the current native value if the operation throws.
    void apply(const memory::any& value, const memory::any& current,
               bool restore_bool = false) const;
};

inline void assign_transaction(const CProperty& p, CObject& o, const memory::any& next,
                               const memory::any& before, bool restore_bool) {
    try {
        if (restore_bool)
            p.restore(o, next);
        else
            p.assignInteraction(o, next);
    } catch (...) {
        try {
            p.restore(o, before);
        } catch (...) {
            throw std::runtime_error("editor rollback failed: native assignment threw");
        }
        throw;
    }
}
inline memory::any CChange::snapshot() const {
    auto& o = m_object.get();
    if (auto target_ptr = std::get_if<const CProperty*>(&m_target))
        return ::lo6rs::detail::copy_property_value(**target_ptr, o);
    if (std::holds_alternative<CGenericStructure>(m_target))
        return serialization::generic_snapshot(o);
    if (std::holds_alternative<CDynamicStructure>(m_target))
        return o.dynamicSnapshot();
    for (auto& field : o.genericProperties())
        if (field.m_key == std::string_view(std::get<std::string>(m_target)))
            return field;
    throw std::out_of_range("unknown generic property");
}
inline void CChange::apply(const memory::any& value, const memory::any& current,
                           bool restore_bool) const {
    auto& o = m_object.get();
    if (auto target_ptr = std::get_if<const CProperty*>(&m_target))
        assign_transaction(**target_ptr, o, value, current, restore_bool);
    else if (std::holds_alternative<CGenericStructure>(m_target))
        serialization::replace_generic_snapshot(
            o, memory::any_cast<const serialization::GenericSnapshot&>(value));
    else if (std::holds_alternative<CDynamicStructure>(m_target))
        o.setDynamicProperties(memory::any_cast<const CDynamicPropertyBag&>(value));
    else
        ::lo6rs::detail::legacy_replace_generic_property(
            o, memory::any_cast<const serialization::CGenericProperty&>(value));
}
} // namespace lo6rs::editor::internal
