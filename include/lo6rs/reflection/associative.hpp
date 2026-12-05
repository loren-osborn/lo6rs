/** @file
 * @brief Associative collection descriptors and mapped-value editing.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class M> class CAssociativeType final : public CNativeType<M> {
    using K = typename M::key_type;
    using V = typename M::mapped_type;
    TypedType<K> key_;
    TypedType<V> mapped_;
    static M snapshot(const memory::any& value) {
        auto& native = memory::any_cast<const M&>(value);
        if constexpr (memory::is_pmr_value<M>)
            return M(native, memory::resource());
        else
            return native;
    }

public:
    CAssociativeType(TypedType<K> key, TypedType<V> mapped)
        : key_(std::move(key)), mapped_(std::move(mapped)) {
        if (!key_ || !mapped_ || key_->class_accessor() || key_->element_type() ||
            key_->kind() == TypeKind::REFERENCE || key_->kind() == TypeKind::POINTER ||
            key_->kind() == TypeKind::LIST_ITEM || key_->kind() == TypeKind::OBJECT)
            throw std::invalid_argument("invalid associative key or mapped descriptor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::ASSOCIATIVE;
    }
    bool ordered_keys() const noexcept override {
        return serialization::detail::ordered_associative<M>;
    }
    const CType* key_type() const noexcept override {
        return key_.get();
    }
    const CType* mapped_type() const noexcept override {
        return mapped_.get();
    }
    bool equals(const CType& other) const noexcept override {
        auto* map = dynamic_cast<const CAssociativeType*>(&other);
        return map && key_->equals(*map->key_) && mapped_->equals(*map->mapped_);
    }
    void validate(const void* p) const override {
        for (const auto& [key, value] : *static_cast<const M*>(p)) {
            key_->validate(&key);
            mapped_->validate(&value);
        }
    }
    void visit_resource_references(const void* p,
                                   const ResourceReferenceVisitor& visit) const override {
        for (const auto& [key, value] : *static_cast<const M*>(p))
            mapped_->visit_resource_references(&value, visit);
    }
    void visit_mapped_values(void* p, const std::function<void(void*)>& visit) const override {
        for (auto& [key, value] : *static_cast<M*>(p))
            visit(&value);
    }
    AssociativeEntries entries(const memory::any& value) const override {
        auto& native = memory::any_cast<const M&>(value);
        AssociativeEntries result;
        result.reserve(native.size());
        for (auto entry : serialization::detail::sorted_entries(native))
            result.emplace_back(key_->copy_value(&entry->first),
                                mapped_->copy_value(&entry->second));
        return result;
    }
    memory::any compose_entries(const AssociativeEntries& entries) const override {
        auto result = serialization::detail::make_associative<M>();
        for (auto& [key, value] : entries) {
            key_->validate_boxed(key);
            mapped_->validate_boxed(value);
            if (!result.emplace(memory::any_cast<const K&>(key), memory::any_cast<const V&>(value))
                     .second)
                throw std::invalid_argument("duplicate associative key");
        }
        return memory::any(std::move(result));
    }
    memory::any map_set(const memory::any& current, const memory::any& key,
                        const memory::any& value) const override {
        key_->validate_boxed(key);
        mapped_->validate_boxed(value);
        auto result = snapshot(current);
        // Erase and insert on the staged copy, not the destination. This also
        // avoids bypassing a mapped descriptor's value semantics via assignment.
        result.erase(memory::any_cast<const K&>(key));
        result.emplace(memory::any_cast<const K&>(key), memory::any_cast<const V&>(value));
        validate(&result);
        return memory::any(std::move(result));
    }
    memory::any map_erase(const memory::any& current, const memory::any& key) const override {
        key_->validate_boxed(key);
        auto result = snapshot(current);
        if (!result.erase(memory::any_cast<const K&>(key)))
            throw std::out_of_range("unknown associative key");
        validate(&result);
        return memory::any(std::move(result));
    }
    memory::any map_rename(const memory::any& current, const memory::any& old_key,
                           const memory::any& new_key) const override {
        key_->validate_boxed(old_key);
        key_->validate_boxed(new_key);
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
    void restore_value(void* p, const memory::any& value) const override {
        auto& target = *static_cast<M*>(p);
        M next(memory::any_cast<const M&>(value), target.get_allocator());
        target.swap(next);
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        validate(p);
        serialization::detail::write_associative(
            s, *static_cast<const M*>(p), f, c,
            [&](const K& key, const auto& child) { key_->write(s, &key, f, child); },
            [&](const V& value, const auto& child) { mapped_->write(s, &value, f, child); });
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        auto& target = *static_cast<M*>(p);
        M next(target.get_allocator());
        serialization::detail::read_associative(
            s, f, c,
            [&](const auto& child) { return memory::any_cast<K>(key_->read_default(s, f, child)); },
            [&](const auto& child) {
                return memory::any_cast<V>(mapped_->read_default(s, f, child));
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
