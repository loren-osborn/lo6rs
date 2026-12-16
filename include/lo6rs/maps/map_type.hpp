/** @file
 * @brief Reflection adapter for a CMap with independent key and mapped descriptors.
 */
#pragma once
#include <lo6rs/maps/map.hpp>

namespace lo6rs {
/// Reuse native associative storage semantics, serialization and graph traversal.
template <class K, class V>
class CMapType final : public CCapabilityType<CMapType<K, V>, CNativeTypeBase<CMap<K, V>>> {
    using Map = CMap<K, V>;
    using Storage = typename Map::NativeStorage;
    TypedType<K> m_pKey;
    TypedType<V> m_pMapped;
    TypedType<Storage> m_pStorage;

    const Map& checked(const void* ptr) const {
        const auto& map = *static_cast<const Map*>(ptr);
        if (!m_pStorage->equals(*map.m_pStorage))
            throw std::invalid_argument("map descriptor mismatch");
        return map;
    }
    Map& checked(void* ptr) const {
        return const_cast<Map&>(checked(static_cast<const void*>(ptr)));
    }
    Map wrap(memory::any storage) const {
        return Map(m_pKey, m_pMapped, memory::any_cast<Storage>(std::move(storage)));
    }
    Map copy(const memory::any& current) const {
        return checked(&memory::any_cast<const Map&>(current));
    }

public:
    CMapType(TypedType<K> key_ptr, TypedType<V> mapped_ptr)
        : m_pKey(std::move(key_ptr)), m_pMapped(std::move(mapped_ptr)),
          m_pStorage(
              map_type<K, V, std::less<K>, typename Storage::allocator_type>(m_pKey, m_pMapped)) {}
    TypeKind kind() const noexcept override {
        return TypeKind::ASSOCIATIVE;
    }
    bool capOrderedKeys() const noexcept {
        return true;
    }
    const CType* capKeyType() const noexcept {
        return m_pKey.get();
    }
    const CType* capMappedType() const noexcept {
        return m_pMapped.get();
    }
    bool equals(const CType& other) const noexcept override {
        const auto* map_ptr = object_cast<const CMapType>(&other);
        return map_ptr && m_pStorage->equals(*map_ptr->m_pStorage);
    }
    void requireReadReplacement(const void* ptr) const override {
        m_pStorage->requireReadReplacement(&checked(ptr).m_values);
    }
    void validate(const void* ptr) const override {
        m_pStorage->validate(&checked(ptr).m_values);
    }
    memory::any defaultValue() const override {
        return Map(m_pKey, m_pMapped);
    }
    void restoreValue(void* ptr, const memory::any& value) const override {
        const auto& next = checked(&memory::any_cast<const Map&>(value));
        m_pStorage->restoreNativeValue(&checked(ptr).m_values, &next.m_values);
    }
    void capVisitResourceReferences(const void* ptr, const ResourceReferenceVisitor& visit) const {
        m_pStorage->visitResourceReferences(&checked(ptr).m_values, visit);
    }
    void capVisitMappedValues(void* ptr, const std::function<void(void*)>& visit) const {
        m_pStorage->visitMappedValues(&checked(ptr).m_values, visit);
    }
    AssociativeEntries capEntries(const memory::any& value) const {
        return checked(&memory::any_cast<const Map&>(value)).entriesUntyped();
    }
    memory::any capComposeEntries(const AssociativeEntries& entries) const {
        return wrap(m_pStorage->composeEntries(entries));
    }
    memory::any capMapSet(const memory::any& current, const memory::any& key,
                          const memory::any& value) const {
        auto map = copy(current);
        map.setUntyped(key, value);
        return map;
    }
    memory::any capMapErase(const memory::any& current, const memory::any& key) const {
        auto map = copy(current);
        map.eraseUntyped(key);
        return map;
    }
    memory::any capMapRename(const memory::any& current, const memory::any& old_key,
                             const memory::any& new_key) const {
        auto map = copy(current);
        map.renameUntyped(old_key, new_key);
        return map;
    }
    void write(std::ostream& out, const void* ptr, const serialization::CFormat& format,
               const serialization::CContext& context) const override {
        m_pStorage->write(out, &checked(ptr).m_values, format, context);
    }
    memory::any readDefault(std::istream& in, const serialization::CFormat& format,
                            const serialization::CContext& context) const override {
        return wrap(m_pStorage->readDefault(in, format, context));
    }
    void read(std::istream& in, void* ptr, const serialization::CFormat& format,
              const serialization::CContext& context) const override {
        auto& map = checked(ptr);
        m_pStorage->read(in, &map.m_values, format, context);
    }
};
template <class K, class V>
TypedType<CMap<K, V>> map_value_type(TypedType<K> key_ptr, TypedType<V> mapped_ptr) {
    return make_type<CMapType<K, V>>(std::move(key_ptr), std::move(mapped_ptr));
}
} // namespace lo6rs
