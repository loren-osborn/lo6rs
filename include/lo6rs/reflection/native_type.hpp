/** @file
 * @brief Native storage, boxing, codec dispatch and descriptor interning.
 */
#pragma once
#include <lo6rs/reflection/type.hpp>
#include <lo6rs/formats/registry.hpp>
#include <mutex>

namespace lo6rs {
namespace detail {
template <class T> struct CIsVector : std::false_type {};
template <class T, class A> struct CIsVector<std::vector<T, A>> : std::true_type {};
template <class T> struct CIsAssociativeContainer : std::false_type {};
template <class K, class V, class C, class A>
struct CIsAssociativeContainer<std::map<K, V, C, A>> : std::true_type {};
template <class K, class V, class H, class E, class A>
struct CIsAssociativeContainer<std::unordered_map<K, V, H, E, A>> : std::true_type {};
// Container assignment traits check declarations, not the element operations
// instantiated by a particular standard library implementation.
template <class T> struct CSafeCopyAssignment : std::bool_constant<std::is_copy_assignable_v<T>> {};
template <class T, class A> struct CSafeCopyAssignment<std::vector<T, A>> : CSafeCopyAssignment<T> {};
template <class T, std::size_t N>
struct CSafeCopyAssignment<std::array<T, N>> : CSafeCopyAssignment<T> {};
template <class T> struct CSafeCopyAssignment<std::optional<T>> : CSafeCopyAssignment<T> {};
template <class K, class V, class C, class A>
struct CSafeCopyAssignment<std::map<K, V, C, A>> : CSafeCopyAssignment<V> {};
template <class K, class V, class H, class E, class A>
struct CSafeCopyAssignment<std::unordered_map<K, V, H, E, A>> : CSafeCopyAssignment<V> {};
template <class T> struct CIsStructuredCollection : std::false_type {};
template <class T, std::size_t N>
struct CIsStructuredCollection<std::array<T, N>> : std::true_type {};
template <class T> struct CIsStructuredCollection<std::optional<T>> : std::true_type {};
} // namespace detail
/// Default native storage operations; descriptor subclasses supply semantic constraints.
template <class T> class CNativeType : public CType {
    void restore_native(void* pP, const T& value) const {
        if constexpr (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value) {
            auto& target = *static_cast<T*>(pP);
            T next(value, target.get_allocator());
            target.swap(next);
        } else if constexpr (detail::CSafeCopyAssignment<T>::value)
            *static_cast<T*>(pP) = value;
        else
            throw std::logic_error("value is not copy assignable");
    }

protected:
    static constexpr bool native_assignment_possible =
        std::is_copy_constructible_v<T> && !std::is_same_v<T, memory::any> &&
        (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value ||
         detail::CSafeCopyAssignment<T>::value);
    void construct_native_copy(void* pP, const T& value) const {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            if constexpr (memory::is_pmr_value<T>)
                std::construct_at(static_cast<T*>(pP), value, memory::resource());
            else
                std::construct_at(static_cast<T*>(pP), value);
        } else
            throw std::logic_error("type does not support owned values");
    }

public:
    using native = T;
    std::type_index nativeType() const noexcept override {
        return typeid(T);
    }
    std::size_t size() const noexcept override {
        return sizeof(T);
    }
    std::size_t alignment() const noexcept override {
        return alignof(T);
    }
    bool equals(const CType& rhs) const noexcept override {
        return typeid(*this) == typeid(rhs);
    }
    void validate(const void*) const override {}
    memory::any defaultValue() const override {
        if constexpr (memory::is_pmr_value<T>) {
            T v(memory::resource());
            validate(&v);
            return memory::any(std::move(v));
        } else if constexpr (std::default_initializable<T> && std::is_copy_constructible_v<T>) {
            T v{};
            validate(&v);
            return memory::any(std::move(v));
        } else
            throw std::logic_error("type has no copyable default");
    }
    void validateBoxed(const memory::any& a) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            validate(&memory::any_cast<const T&>(a));
        else
            throw std::logic_error("type has no boxed value");
    }
    memory::any readDefault(std::istream& s, const serialization::CFormat& f,
                             const serialization::CContext& c) const override {
        if constexpr (memory::is_pmr_value<T>) {
            T next(memory::resource());
            read(s, &next, f, c);
            return memory::any(std::move(next));
        } else if constexpr (std::default_initializable<T> && std::is_copy_constructible_v<T>) {
            T next{};
            read(s, &next, f, c);
            return memory::any(std::move(next));
        } else
            throw std::logic_error("type has no default value");
    }
    void writeValue(std::ostream& s, const memory::any& a, const serialization::CFormat& f,
                     const serialization::CContext& c) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            write(s, &memory::any_cast<const T&>(a), f, c);
        else
            throw std::logic_error("type has no copyable value");
    }
    memory::any readValue(std::istream& s, const void* pCurrentValue,
                           const serialization::CFormat& f,
                           const serialization::CContext& c) const override {
        if constexpr (memory::is_pmr_value<T>) {
            T next(*static_cast<const T*>(pCurrentValue), memory::resource());
            read(s, &next, f, c);
            return memory::any(std::move(next));
        } else if constexpr (std::is_copy_constructible_v<T>) {
            T next = *static_cast<const T*>(pCurrentValue);
            read(s, &next, f, c);
            return memory::any(std::move(next));
        } else
            throw std::logic_error("value is not copyable");
    }
    memory::any copyReference(const memory::any& a, bool constant) const override {
        if constexpr (memory::is_pmr_value<T>) {
            if (constant)
                return copyValue(&memory::any_cast<std::reference_wrapper<const T>>(a).get());
            return copyValue(&memory::any_cast<std::reference_wrapper<T>>(a).get());
        } else if constexpr (std::is_copy_constructible_v<T>) {
            if (constant)
                return memory::any(memory::any_cast<std::reference_wrapper<const T>>(a).get());
            return memory::any(memory::any_cast<std::reference_wrapper<T>>(a).get());
        } else
            throw std::logic_error("reference is not copyable");
    }
    memory::any copyValue(const void* pP) const override {
        if constexpr (memory::is_pmr_value<T>)
            return memory::any(T(*static_cast<const T*>(pP), memory::resource()));
        else if constexpr (std::is_copy_constructible_v<T>)
            return memory::any(*static_cast<const T*>(pP));
        else
            throw std::logic_error("value is not copyable");
    }
    memory::any copyBoxed(const memory::any& value) const override {
        if constexpr (memory::is_pmr_value<T>)
            return copyValue(&memory::any_cast<const T&>(value));
        else
            return value;
    }
    bool supportsOwnedValue() const noexcept override {
        return std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>;
    }
    void constructOwnedValue(void* pP, const memory::any& a) const override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            validateBoxed(a);
            construct_native_copy(pP, memory::any_cast<const T&>(a));
        } else
            throw std::logic_error("type does not support owned values");
    }
    void constructDefaultOwnedValue(void* pP) const override {
        if (typeid(*this) == typeid(CNativeType<T>)) {
            if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T> &&
                          !std::is_same_v<T, memory::any>) {
                if constexpr (memory::is_pmr_value<T>) {
                    std::construct_at(static_cast<T*>(pP), memory::resource());
                    return;
                } else if constexpr (std::default_initializable<T>) {
                    std::construct_at(static_cast<T*>(pP));
                    return;
                }
            }
        }
        CType::constructDefaultOwnedValue(pP);
    }
    void copyConstructOwnedValue(void* pDestination, const void* pSource) const override {
        // Preserve custom descriptor overrides unless they explicitly opt in.
        if (typeid(*this) != typeid(CNativeType<T>)) {
            CType::copyConstructOwnedValue(pDestination, pSource);
            return;
        }
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            validate(pSource);
            construct_native_copy(pDestination, *static_cast<const T*>(pSource));
        } else
            throw std::logic_error("type does not support owned values");
    }
    void destroyOwnedValue(void* pP) const noexcept override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>)
            std::destroy_at(static_cast<T*>(pP));
        else
            std::terminate();
    }
    void restoreValue(void* pP, const memory::any& a) const override {
        if constexpr (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value ||
                      detail::CSafeCopyAssignment<T>::value)
            restore_native(pP, memory::any_cast<const T&>(a));
        else
            throw std::logic_error("value is not copy assignable");
    }
    void assignValue(void* pP, const memory::any& a) const override {
        auto& v = memory::any_cast<const T&>(a);
        validate(&v);
        restoreValue(pP, a);
    }
    bool supportsDirectNativeAssignment() const noexcept override {
        return native_assignment_possible && typeid(*this) == typeid(CNativeType<T>);
    }
    void restoreNativeValue(void* pP, const void* pSource) const override {
        if (supportsDirectNativeAssignment() && pP != pSource)
            restore_native(pP, *static_cast<const T*>(pSource));
        else
            CType::restoreNativeValue(pP, pSource);
    }
    void assignNativeValue(void* pP, const void* pSource) const override {
        if (supportsDirectNativeAssignment() && pP != pSource) {
            validate(pSource);
            restore_native(pP, *static_cast<const T*>(pSource));
        } else
            CType::assignNativeValue(pP, pSource);
    }
    void write(std::ostream& s, const void* pP, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        if constexpr (serialization::FullySerializable<T>) {
            validate(pP);
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          f, s, *static_cast<const T*>(pP), c);
        } else
            throw serialization::CError("type has no serialization contract");
    }
    void read(std::istream& s, void* pP, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        if constexpr (serialization::FullySerializable<T> && std::is_move_assignable_v<T>) {
            auto v = serialization::read_dispatch<T>(
                static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
            validate(&v);
            if constexpr (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value) {
                auto& target = *static_cast<T*>(pP);
                T next(std::move(v), target.get_allocator());
                target.swap(next);
            } else
                *static_cast<T*>(pP) = std::move(v);
        } else
            throw serialization::CError("type has no deserialization contract");
    }
};
template <> class CNativeType<void> final : public CType {
public:
    using native = void;
    TypeKind kind() const noexcept override {
        return TypeKind::VOID_TYPE;
    }
    std::type_index nativeType() const noexcept override {
        return typeid(void);
    }
    std::size_t size() const noexcept override {
        return 0;
    }
    std::size_t alignment() const noexcept override {
        return 1;
    }
    bool equals(const CType& r) const noexcept override {
        return r.kind() == TypeKind::VOID_TYPE;
    }
    void validate(const void*) const override {}
    memory::any readDefault(std::istream&, const serialization::CFormat&,
                             const serialization::CContext&) const override {
        throw std::logic_error("void cannot be read");
    }
    void writeValue(std::ostream&, const memory::any&, const serialization::CFormat&,
                     const serialization::CContext&) const override {}
    memory::any readValue(std::istream&, const void*, const serialization::CFormat&,
                           const serialization::CContext&) const override {
        throw std::logic_error("void cannot be read");
    }
    memory::any copyReference(const memory::any&, bool) const override {
        throw std::logic_error("void reference");
    }
    memory::any copyValue(const void*) const override {
        return {};
    }
    void assignValue(void*, const memory::any&) const override {
        throw std::logic_error("void is not assignable");
    }
    void restoreValue(void*, const memory::any&) const override {
        throw std::logic_error("void is not assignable");
    }
    void write(std::ostream&, const void*, const serialization::CFormat&,
               const serialization::CContext&) const override {
        throw serialization::CError("void cannot be serialized");
    }
    void read(std::istream&, void*, const serialization::CFormat&,
              const serialization::CContext&) const override {
        throw serialization::CError("void cannot be deserialized");
    }
};
template <class T> using TypedType = std::shared_ptr<const CNativeType<T>>;
// Intern immutable descriptors by semantic equality, without extending their lifetimes.
template <class T> TypedType<T> canonical_type(TypedType<T> candidate) {
    if (!candidate)
        throw std::invalid_argument("null type descriptor");
    static std::mutex mutex;
    static memory::Vector<std::weak_ptr<const CNativeType<T>>> pool;
    std::lock_guard lock(mutex);
    for (auto i = pool.begin(); i != pool.end();) {
        if (auto p = i->lock()) {
            if (p->equals(*candidate))
                return p;
            ++i;
        } else
            i = pool.erase(i);
    }
    pool.push_back(candidate);
    return candidate;
}
template <class D, class... A> auto make_type(A&&... args) {
    return canonical_type<typename D::native>(memory::make_shared<D>(std::forward<A>(args)...));
}
template <class T> TypedType<T> value_type() {
    return make_type<CNativeType<T>>();
}
} // namespace lo6rs
