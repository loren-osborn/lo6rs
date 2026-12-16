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
    virtual bool containsUntyped(const memory::any& key) const = 0;
    virtual const void* mappedAddressUntyped(const memory::any& key) const = 0;
    virtual AssociativeEntries entriesUntyped() const = 0;
    memory::any getUntyped(const memory::any& key) const {
        return mappedType().copyValue(mappedAddressUntyped(key));
    }
    /// All concrete implementations supply edits. Use const CVirtualMap& for inspection.
    virtual void setUntyped(const memory::any& key, const memory::any& value) = 0;
    virtual void eraseUntyped(const memory::any& key) = 0;
    virtual void renameUntyped(const memory::any& old_key, const memory::any& new_key) = 0;
};
} // namespace lo6rs
