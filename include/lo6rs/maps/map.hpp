/** @file
 * @brief Owning ordered map using the existing native associative descriptor.
 */
#pragma once
#include <lo6rs/maps/virtual_map.hpp>
#include <lo6rs/reflection/associative.hpp>

namespace lo6rs {
template <class K, class V> class CMapType;
/// Ordinary value map, not a CObject or a registered resource catalog.
/// Edits through CVirtualMap use staged, descriptor-validated native operations.
/// Native mutable at() is intentionally an unchecked value access escape hatch.
template <class K, class V> class CMap final : public CVirtualMap {
public:
    using NativeStorage = memory::Map<K, V>;
    using Key = K;
    using Mapped = V;

private:
    friend class CMapType<K, V>;
    TypedType<NativeStorage> m_pStorage;
    NativeStorage m_values;

    using Status = CResult<std::monostate>;
    enum class Edit { SET, ERASE, RENAME };

    // Stage once using the destination allocator. Arguments can alias the
    // original map, which remains intact until all validation has succeeded.
    template <bool Legacy>
    Status edit(Edit operation, const K& key, const V* value_ptr, const K* replacement_ptr) {
        CCallStackDebugContext ctx;
        if constexpr (!Legacy) {
            if (!m_pStorage->supportsResultValueOperations())
                LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                       "map requires legacy descriptor validation"));
        }
        auto validate = [&](const CType& type, const void* ptr) -> Status {
            if constexpr (Legacy) {
                type.validate(ptr);
                return std::monostate{};
            } else {
                return type.validateImpl(ptr, ctx);
            }
        };
        const auto valid = validate(keyType(), std::addressof(key));
        if (valid.encounteredError())
            return valid;
        if (operation == Edit::SET) {
            const auto mapped = validate(mappedType(), value_ptr);
            if (mapped.encounteredError())
                return mapped;
        } else if (operation == Edit::RENAME) {
            const auto replacement = validate(keyType(), replacement_ptr);
            if (replacement.encounteredError())
                return replacement;
        }
        NativeStorage next(m_values, m_values.get_allocator());
        if (operation == Edit::SET) {
            next.erase(key);
            next.emplace(key, *value_ptr);
        } else {
            const auto found = next.find(key);
            if (found == next.end())
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "unknown associative key"));
            if (operation == Edit::ERASE) {
                next.erase(found);
            } else if (found->first != *replacement_ptr) {
                if (!next.emplace(*replacement_ptr, found->second).second)
                    LO6RS_FAIL(ctx, CError(ErrorCode::DUPLICATE_ASSOCIATIVE_KEY,
                                           "duplicate associative key"));
                next.erase(found);
            }
        }
        const auto complete = validate(*m_pStorage, &next);
        if (complete.encounteredError())
            return complete;
        m_values.swap(next);
        return std::monostate{};
    }

public:
    explicit CMap(TypedType<K> key_ptr = value_type<K>(), TypedType<V> mapped_ptr = value_type<V>(),
                  NativeStorage values = {})
        : m_pStorage(map_type<K, V, std::less<K>, typename NativeStorage::allocator_type>(
              std::move(key_ptr), std::move(mapped_ptr))),
          m_values(std::move(values)) {
        m_pStorage->validate(&m_values);
    }
    CMap(const CMap&) = default;
    CMap& operator=(const CMap& other) {
        if (this != &other) {
            // Copy first, then publish. Keep descriptor and values coherent on failure.
            NativeStorage next(other.m_values, m_values.get_allocator());
            m_values.swap(next);
            m_pStorage = other.m_pStorage;
        }
        return *this;
    }
    const CType& keyType() const noexcept override {
        return *m_pStorage->keyType();
    }
    const CType& mappedType() const noexcept override {
        return *m_pStorage->mappedType();
    }
    std::size_t size() const noexcept override {
        return m_values.size();
    }
    bool orderedKeys() const noexcept override {
        return true;
    }
    bool contains(const K& key) const {
        keyType().validate(std::addressof(key));
        return m_values.contains(key);
    }
    const V& get(const K& key) const {
        keyType().validate(std::addressof(key));
        return m_values.at(key);
    }
    bool containsUntyped(const memory::any& key) const override {
        return contains(memory::any_cast<const K&>(key));
    }
    const V& at(const K& key) const {
        return m_values.at(key);
    }
    V& at(const K& key) {
        return m_values.at(key);
    }
    const NativeStorage& values() const noexcept {
        return m_values;
    }
    const void* mappedAddressUntyped(const memory::any& key) const override {
        return std::addressof(get(memory::any_cast<const K&>(key)));
    }
    AssociativeEntries entriesUntyped() const override {
        AssociativeEntries result;
        result.reserve(size());
        for (const auto& [key, value] : m_values)
            result.emplace_back(keyType().copyValue(std::addressof(key)),
                                mappedType().copyValue(std::addressof(value)));
        return result;
    }
    [[nodiscard]] Status trySet(const K& key, const V& value) {
        return edit<false>(Edit::SET, key, std::addressof(value), nullptr);
    }
    [[nodiscard]] Status tryErase(const K& key) {
        return edit<false>(Edit::ERASE, key, nullptr, nullptr);
    }
    [[nodiscard]] Status tryRename(const K& old_key, const K& new_key) {
        return edit<false>(Edit::RENAME, old_key, nullptr, std::addressof(new_key));
    }
    void set(const K& key, const V& value) {
        (void)detail::legacy_property_result(
            edit<true>(Edit::SET, key, std::addressof(value), nullptr));
    }
    void erase(const K& key) {
        (void)detail::legacy_property_result(edit<true>(Edit::ERASE, key, nullptr, nullptr));
    }
    void rename(const K& old_key, const K& new_key) {
        (void)detail::legacy_property_result(
            edit<true>(Edit::RENAME, old_key, nullptr, std::addressof(new_key)));
    }
    void setUntyped(const memory::any& key, const memory::any& value) override {
        set(memory::any_cast<const K&>(key), memory::any_cast<const V&>(value));
    }
    void eraseUntyped(const memory::any& key) override {
        erase(memory::any_cast<const K&>(key));
    }
    void renameUntyped(const memory::any& old_key, const memory::any& new_key) override {
        rename(memory::any_cast<const K&>(old_key), memory::any_cast<const K&>(new_key));
    }
};
} // namespace lo6rs

namespace lo6rs::serialization {
/// The native codec is for default descriptors. Reflected map properties use
/// CMapType so the actual key/value constraints and traversal are retained.
template <class K, class V, class F>
    requires SerializableIn<typename CMap<K, V>::NativeStorage, F>
struct CCodec<CMap<K, V>, F> {
    using Map = CMap<K, V>;
    using Storage = typename Map::NativeStorage;
    static void write(std::ostream& out, const Map& map, const CContext& context) {
        if (!map.keyType().equals(*value_type<K>()) || !map.mappedType().equals(*value_type<V>()))
            throw CLegacyException("non-default map requires its key and mapped descriptors");
        CCodec<Storage, F>::write(out, map.values(), context);
    }
    static Map read(std::istream& in, const CContext& context) {
        return Map(value_type<K>(), value_type<V>(), CCodec<Storage, F>::read(in, context));
    }
};
} // namespace lo6rs::serialization
