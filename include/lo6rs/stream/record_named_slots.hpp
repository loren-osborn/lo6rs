/** @file
 * @brief Ordered named slots with independent presence, name and payload codecs.
 */
#pragma once
#include <lo6rs/stream/record_values.hpp>
#include <set>

namespace lo6rs::serialization {
/// A present slot. An absent slot has neither a name nor a payload.
template <class T> struct CNamedRecordItem {
    std::string m_name;
    T m_value{};
};
template <class T> using CNamedRecordSlots = std::vector<std::optional<CNamedRecordItem<T>>>;
/// Compare names exactly, with no normalization or automatic reordering.
enum class NamedSlotDuplicates { ALLOW, REJECT };

/// A presence marker followed, only if present, by a name and a payload.
/// The optional name predicate is application-owned (e.g. a frozen catalog).
/// It must be stable throughout the operation; it executes before the payload.
template <class T>
CStreamRecordValue<std::optional<CNamedRecordItem<T>>>
record_named_slot(CStreamRecordValue<std::string> name, CStreamRecordValue<bool> presence,
                  CStreamRecordValue<T> body,
                  std::function<bool(std::string_view)> accept_name = {}) {
    using Item = CNamedRecordItem<T>;
    CStreamRecordValue<Item> present{
        [name, body, accept_name](auto& in, Item& item, const CContext& c) {
            name.read(in, item.m_name, c);
            if (item.m_name.size() > c.limits().m_maxString ||
                (accept_name && !accept_name(item.m_name)))
                throw CLegacyException("invalid named record slot name");
            body.read(in, item.m_value, c);
        },
        [name, body, accept_name](auto& out, const Item& item, const CContext& c) {
            if (item.m_name.size() > c.limits().m_maxString ||
                (accept_name && !accept_name(item.m_name)))
                throw CLegacyException("invalid named record slot name");
            name.write(out, item.m_name, c);
            body.write(out, item.m_value, c);
        }};
    return record_optional(std::move(present), std::move(presence));
}

/// Apply an explicit duplicate policy to a sequence of named slots. Compose
/// the sequence with an encoded count, a preceding local count or another
/// existing collection boundary. Absent slots never participate in name checks.
/// The check occurs on private decoded storage, before the enclosing record is
/// published; on write it runs before any slot bytes are emitted.
template <class T>
CStreamRecordValue<CNamedRecordSlots<T>>
record_named_slots(CStreamRecordValue<CNamedRecordSlots<T>> sequence,
                   NamedSlotDuplicates duplicates) {
    using Slots = CNamedRecordSlots<T>;
    if (duplicates != NamedSlotDuplicates::ALLOW && duplicates != NamedSlotDuplicates::REJECT)
        throw CLegacyException("invalid named slot duplicate policy");
    auto validate = [duplicates](const Slots& slots, const CContext& c) {
        if (slots.size() > c.limits().m_maxCollection)
            throw CLegacyException("named record slot count exceeds limit");
        if (duplicates == NamedSlotDuplicates::REJECT) {
            std::set<std::string_view> names;
            for (const auto& slot : slots)
                if (slot && !names.insert(slot->m_name).second)
                    throw CLegacyException("duplicate named record slot");
        }
    };
    return {[sequence, validate](auto& in, Slots& slots, const CContext& c) {
                sequence.read(in, slots, c);
                validate(slots, c);
            },
            [sequence, validate](auto& out, const Slots& slots, const CContext& c) {
                validate(slots, c);
                sequence.write(out, slots, c);
            }};
}
} // namespace lo6rs::serialization
