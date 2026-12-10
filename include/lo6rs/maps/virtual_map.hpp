/** @file
 * @brief Type-erased key/value access independent of positional list identity.
 */
#pragma once
#include <lo6rs/reflection/type.hpp>

namespace lo6rs {
/// A map has unique typed keys, not positional IDs. Borrowed mapped addresses
/// remain valid only until a mutation of the map.
class CVirtualMap {
public:
    virtual ~CVirtualMap() = default;
    virtual const CType& keyType() const noexcept = 0;
    virtual const CType& mappedType() const noexcept = 0;
    virtual std::size_t size() const noexcept = 0;
    virtual bool orderedKeys() const noexcept = 0;
    virtual bool contains(const memory::any& key) const = 0;
    virtual const void* mappedAddress(const memory::any& key) const = 0;
    virtual AssociativeEntries entries() const = 0;
    memory::any copyMapped(const memory::any& key) const {
        return mappedType().copyValue(mappedAddress(key));
    }
    virtual bool editable() const noexcept {
        return false;
    }
    /// Insert or replace a mapped value, preserving key uniqueness.
    virtual void set(const memory::any&, const memory::any&) {
        throw std::logic_error("read-only map");
    }
    virtual void erase(const memory::any&) {
        throw std::logic_error("read-only map");
    }
    virtual void rename(const memory::any&, const memory::any&) {
        throw std::logic_error("read-only map");
    }
};
} // namespace lo6rs
