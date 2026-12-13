/** @file
 * @brief Associative collection descriptors and mapped-value editing.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class M>
class CAssociativeType final : public CCapabilityType<CAssociativeType<M>, CNativeTypeBase<M>> {
    using K = typename M::key_type;
    using V = typename M::mapped_type;
    TypedType<K> m_pKey;
    TypedType<V> m_pMapped;
    static M snapshot(const memory::any& value) {
        auto& native = memory::any_cast<const M&>(value);
        if constexpr (memory::is_pmr_value<M>)
            return M(native, memory::resource());
        else
            return native;
    }

public:
    CAssociativeType(TypedType<K> key, TypedType<V> mapped)
        : m_pKey(std::move(key)), m_pMapped(std::move(mapped)) {
        if (!m_pKey || !m_pMapped || m_pKey->classAccessor() || m_pKey->elementType() ||
            m_pKey->kind() == TypeKind::REFERENCE || m_pKey->kind() == TypeKind::POINTER ||
            m_pKey->kind() == TypeKind::LIST_ITEM || m_pKey->kind() == TypeKind::OBJECT ||
            m_pKey->kind() == TypeKind::VARIANT)
            throw std::invalid_argument("invalid associative key or mapped descriptor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::ASSOCIATIVE;
    }
    bool capOrderedKeys() const noexcept {
        return serialization::detail::ordered_associative<M>;
    }
    const CType* capKeyType() const noexcept {
        return m_pKey.get();
    }
    const CType* capMappedType() const noexcept {
        return m_pMapped.get();
    }
    bool equals(const CType& other) const noexcept override {
        auto* map_ptr = object_cast<const CAssociativeType>(&other);
        return map_ptr && m_pKey->equals(*map_ptr->m_pKey) &&
               m_pMapped->equals(*map_ptr->m_pMapped);
    }
    void requireReadReplacement(const void* ptr) const override {
        for (const auto& [key, value] : *static_cast<const M*>(ptr)) {
            m_pKey->requireReadReplacement(&key);
            m_pMapped->requireReadReplacement(&value);
        }
    }
    void validate(const void* ptr) const override {
        for (const auto& [key, value] : *static_cast<const M*>(ptr)) {
            m_pKey->validate(&key);
            m_pMapped->validate(&value);
        }
    }
    void capVisitResourceReferences(const void* ptr, const ResourceReferenceVisitor& visit) const {
        for (const auto& [key, value] : *static_cast<const M*>(ptr))
            m_pMapped->visitResourceReferences(&value, visit);
    }
    void capVisitMappedValues(void* ptr, const std::function<void(void*)>& visit) const {
        for (auto& [key, value] : *static_cast<M*>(ptr))
            visit(&value);
    }
    AssociativeEntries capEntries(const memory::any& value) const {
        auto& native = memory::any_cast<const M&>(value);
        AssociativeEntries result;
        result.reserve(native.size());
        for (auto entry : serialization::detail::sorted_entries(native))
            result.emplace_back(m_pKey->copyValue(&entry->first),
                                m_pMapped->copyValue(&entry->second));
        return result;
    }
    memory::any capComposeEntries(const AssociativeEntries& entries) const {
        auto result = serialization::detail::make_associative<M>();
        for (auto& [key, value] : entries) {
            m_pKey->validateBoxed(key);
            m_pMapped->validateBoxed(value);
            if (!result.emplace(memory::any_cast<const K&>(key), memory::any_cast<const V&>(value))
                     .second)
                throw std::invalid_argument("duplicate associative key");
        }
        return memory::any(std::move(result));
    }
    memory::any capMapSet(const memory::any& current, const memory::any& key,
                          const memory::any& value) const {
        m_pKey->validateBoxed(key);
        m_pMapped->validateBoxed(value);
        auto result = snapshot(current);
        // Erase and insert on the staged copy, not the destination. This also
        // avoids bypassing a mapped descriptor's value semantics via assignment.
        result.erase(memory::any_cast<const K&>(key));
        result.emplace(memory::any_cast<const K&>(key), memory::any_cast<const V&>(value));
        validate(&result);
        return memory::any(std::move(result));
    }
    memory::any capMapErase(const memory::any& current, const memory::any& key) const {
        m_pKey->validateBoxed(key);
        auto result = snapshot(current);
        if (!result.erase(memory::any_cast<const K&>(key)))
            throw std::out_of_range("unknown associative key");
        validate(&result);
        return memory::any(std::move(result));
    }
    memory::any capMapRename(const memory::any& current, const memory::any& old_key,
                             const memory::any& new_key) const {
        m_pKey->validateBoxed(old_key);
        m_pKey->validateBoxed(new_key);
        auto result = snapshot(current);
        auto found = result.find(memory::any_cast<const K&>(old_key));
        if (found == result.end())
            throw std::out_of_range("unknown associative key");
        const auto& replacement = memory::any_cast<const K&>(new_key);
        if (found->first != replacement) {
            if (!result.emplace(replacement, found->second).second)
                throw std::invalid_argument("duplicate associative key");
            result.erase(memory::any_cast<const K&>(old_key));
        }
        validate(&result);
        return memory::any(std::move(result));
    }
    void restoreValue(void* ptr, const memory::any& value) const override {
        auto& target = *static_cast<M*>(ptr);
        M next(memory::any_cast<const M&>(value), target.get_allocator());
        target.swap(next);
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        validate(ptr);
        serialization::detail::write_associative(
            s, *static_cast<const M*>(ptr), f, c,
            [&](const K& key, const auto& child) { m_pKey->write(s, &key, f, child); },
            [&](const V& value, const auto& child) { m_pMapped->write(s, &value, f, child); });
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        requireReadReplacement(ptr);
        auto& target = *static_cast<M*>(ptr);
        M next(target.get_allocator());
        serialization::detail::read_associative(
            s, f, c,
            [&](const auto& child) {
                return memory::any_cast<K>(m_pKey->readDefault(s, f, child));
            },
            [&](const auto& child) {
                return memory::any_cast<V>(m_pMapped->readDefault(s, f, child));
            },
            [&](K key, V value) { return next.emplace(std::move(key), std::move(value)).second; });
        validate(&next);
        target.swap(next);
    }
};
template <class K, class V, class C = std::less<K>, class A = std::allocator<std::pair<const K, V>>>
    requires serialization::FullySerializable<std::map<K, V, C, A>>
TypedType<std::map<K, V, C, A>> map_type(TypedType<K> key, TypedType<V> mapped) {
    return make_type<CAssociativeType<std::map<K, V, C, A>>>(std::move(key), std::move(mapped));
}
template <class K, class V, class H = std::hash<K>, class E = std::equal_to<K>,
          class A = std::allocator<std::pair<const K, V>>>
    requires serialization::FullySerializable<std::unordered_map<K, V, H, E, A>>
TypedType<std::unordered_map<K, V, H, E, A>> unordered_map_type(TypedType<K> key,
                                                                TypedType<V> mapped) {
    return make_type<CAssociativeType<std::unordered_map<K, V, H, E, A>>>(std::move(key),
                                                                          std::move(mapped));
}
} // namespace lo6rs
