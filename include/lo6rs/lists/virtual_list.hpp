/** @file
 * @brief Common type-erased interface for positional and named lists.
 */
#pragma once
#include <lo6rs/reflection/type.hpp>
#include <cstdint>
#include <optional>

namespace lo6rs {
/// Positional IDs may shift; stable slots are not renumbered by deletion.
enum class ListIndexSemantics { POSITIONAL, STABLE_SLOTS };

/// Non-owning access contract; no names, registration or resource retention required.
class CVirtualList {
public:
    virtual ~CVirtualList() = default;
    virtual ListIndexSemantics indexSemantics() const noexcept = 0;
    virtual std::optional<std::size_t> fixedExtent() const noexcept {
        return std::nullopt;
    }
    virtual std::size_t size() const noexcept = 0;
    virtual std::vector<std::int32_t> ids() const = 0;
    virtual bool validId(std::int32_t) const noexcept = 0;
    virtual const void* itemAddress(std::int32_t) const = 0;
    virtual const CType& elementType() const noexcept = 0;
    /// Generic replacement of an existing value; not a claim of resize support.
    virtual bool editable() const noexcept {
        return false;
    }
    virtual bool canInsertAt() const noexcept {
        return false;
    }
    virtual bool canErase() const noexcept {
        return false;
    }
    memory::any copyItem(std::int32_t id) const {
        return elementType().copyValue(itemAddress(id));
    }
    virtual void assignItem(std::int32_t, const memory::any&) {
        throw std::logic_error("read-only list");
    }
    /// Insert before a positional ID (size() appends). Named lists use their own API.
    virtual void insertAt(std::int32_t, const memory::any&) {
        throw std::logic_error("positional insertion unsupported");
    }
    virtual void eraseId(std::int32_t) {
        throw std::logic_error("list erasure unsupported");
    }
};
} // namespace lo6rs
