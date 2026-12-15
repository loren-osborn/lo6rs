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

    const K& checkedKey(const memory::any& key) const {
        keyType().validateBoxed(key);
        return memory::any_cast<const K&>(key);
    }
    void publish(const memory::any& next) {
        m_pStorage->restoreValue(&m_values, next);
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
    bool editable() const noexcept override {
        return true;
    }
    bool contains(const memory::any& key) const override {
        return m_values.contains(checkedKey(key));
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
    const void* mappedAddress(const memory::any& key) const override {
        return &at(checkedKey(key));
    }
    AssociativeEntries entries() const override {
        AssociativeEntries result;
        result.reserve(size());
        for (const auto& [key, value] : m_values)
            result.emplace_back(keyType().copyValue(&key), mappedType().copyValue(&value));
        return result;
    }
    void set(const memory::any& key, const memory::any& value) override {
        publish(m_pStorage->mapSet(m_pStorage->copyValue(&m_values), key, value));
    }
    void erase(const memory::any& key) override {
        publish(m_pStorage->mapErase(m_pStorage->copyValue(&m_values), key));
    }
    void rename(const memory::any& old_key, const memory::any& new_key) override {
        publish(m_pStorage->mapRename(m_pStorage->copyValue(&m_values), old_key, new_key));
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
