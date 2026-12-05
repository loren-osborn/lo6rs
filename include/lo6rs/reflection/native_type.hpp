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
    void restore_native(void* p, const T& value) const {
        if constexpr (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value) {
            auto& target = *static_cast<T*>(p);
            T next(value, target.get_allocator());
            target.swap(next);
        } else if constexpr (detail::CSafeCopyAssignment<T>::value)
            *static_cast<T*>(p) = value;
        else
            throw std::logic_error("value is not copy assignable");
    }

protected:
    static constexpr bool native_assignment_possible =
        std::is_copy_constructible_v<T> && !std::is_same_v<T, memory::any> &&
        (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value ||
         detail::CSafeCopyAssignment<T>::value);
    void construct_native_copy(void* p, const T& value) const {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            if constexpr (memory::is_pmr_value<T>)
                std::construct_at(static_cast<T*>(p), value, memory::resource());
            else
                std::construct_at(static_cast<T*>(p), value);
        } else
            throw std::logic_error("type does not support owned values");
    }

public:
    using native = T;
    std::type_index native_type() const noexcept override {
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
    memory::any default_value() const override {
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
    void validate_boxed(const memory::any& a) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            validate(&memory::any_cast<const T&>(a));
        else
            throw std::logic_error("type has no boxed value");
    }
    memory::any read_default(std::istream& s, const serialization::Format& f,
                             const serialization::Context& c) const override {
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
    void write_value(std::ostream& s, const memory::any& a, const serialization::Format& f,
                     const serialization::Context& c) const override {
        if constexpr (std::is_copy_constructible_v<T>)
            write(s, &memory::any_cast<const T&>(a), f, c);
        else
            throw std::logic_error("type has no copyable value");
    }
    memory::any read_value(std::istream& s, const void* current_value,
                           const serialization::Format& f,
                           const serialization::Context& c) const override {
        if constexpr (memory::is_pmr_value<T>) {
            T next(*static_cast<const T*>(current_value), memory::resource());
            read(s, &next, f, c);
            return memory::any(std::move(next));
        } else if constexpr (std::is_copy_constructible_v<T>) {
            T next = *static_cast<const T*>(current_value);
            read(s, &next, f, c);
            return memory::any(std::move(next));
        } else
            throw std::logic_error("value is not copyable");
    }
    memory::any copy_reference(const memory::any& a, bool constant) const override {
        if constexpr (memory::is_pmr_value<T>) {
            if (constant)
                return copy_value(&memory::any_cast<std::reference_wrapper<const T>>(a).get());
            return copy_value(&memory::any_cast<std::reference_wrapper<T>>(a).get());
        } else if constexpr (std::is_copy_constructible_v<T>) {
            if (constant)
                return memory::any(memory::any_cast<std::reference_wrapper<const T>>(a).get());
            return memory::any(memory::any_cast<std::reference_wrapper<T>>(a).get());
        } else
            throw std::logic_error("reference is not copyable");
    }
    memory::any copy_value(const void* p) const override {
        if constexpr (memory::is_pmr_value<T>)
            return memory::any(T(*static_cast<const T*>(p), memory::resource()));
        else if constexpr (std::is_copy_constructible_v<T>)
            return memory::any(*static_cast<const T*>(p));
        else
            throw std::logic_error("value is not copyable");
    }
    memory::any copy_boxed(const memory::any& value) const override {
        if constexpr (memory::is_pmr_value<T>)
            return copy_value(&memory::any_cast<const T&>(value));
        else
            return value;
    }
    bool supports_owned_value() const noexcept override {
        return std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>;
    }
    void construct_owned_value(void* p, const memory::any& a) const override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            validate_boxed(a);
            construct_native_copy(p, memory::any_cast<const T&>(a));
        } else
            throw std::logic_error("type does not support owned values");
    }
    void construct_default_owned_value(void* p) const override {
        if (typeid(*this) == typeid(CNativeType<T>)) {
            if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T> &&
                          !std::is_same_v<T, memory::any>) {
                if constexpr (memory::is_pmr_value<T>) {
                    std::construct_at(static_cast<T*>(p), memory::resource());
                    return;
                } else if constexpr (std::default_initializable<T>) {
                    std::construct_at(static_cast<T*>(p));
                    return;
                }
            }
        }
        CType::construct_default_owned_value(p);
    }
    void copy_construct_owned_value(void* destination, const void* source) const override {
        // Preserve custom descriptor overrides unless they explicitly opt in.
        if (typeid(*this) != typeid(CNativeType<T>)) {
            CType::copy_construct_owned_value(destination, source);
            return;
        }
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>) {
            validate(source);
            construct_native_copy(destination, *static_cast<const T*>(source));
        } else
            throw std::logic_error("type does not support owned values");
    }
    void destroy_owned_value(void* p) const noexcept override {
        if constexpr (std::is_copy_constructible_v<T> && std::is_nothrow_destructible_v<T>)
            std::destroy_at(static_cast<T*>(p));
        else
            std::terminate();
    }
    void restore_value(void* p, const memory::any& a) const override {
        if constexpr (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value ||
                      detail::CSafeCopyAssignment<T>::value)
            restore_native(p, memory::any_cast<const T&>(a));
        else
            throw std::logic_error("value is not copy assignable");
    }
    void assign_value(void* p, const memory::any& a) const override {
        auto& v = memory::any_cast<const T&>(a);
        validate(&v);
        restore_value(p, a);
    }
    bool supports_direct_native_assignment() const noexcept override {
        return native_assignment_possible && typeid(*this) == typeid(CNativeType<T>);
    }
    void restore_native_value(void* p, const void* source) const override {
        if (supports_direct_native_assignment() && p != source)
            restore_native(p, *static_cast<const T*>(source));
        else
            CType::restore_native_value(p, source);
    }
    void assign_native_value(void* p, const void* source) const override {
        if (supports_direct_native_assignment() && p != source) {
            validate(source);
            restore_native(p, *static_cast<const T*>(source));
        } else
            CType::assign_native_value(p, source);
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        if constexpr (serialization::FullySerializable<T>) {
            validate(p);
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          f, s, *static_cast<const T*>(p), c);
        } else
            throw serialization::Error("type has no serialization contract");
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        if constexpr (serialization::FullySerializable<T> && std::is_move_assignable_v<T>) {
            auto v = serialization::read_dispatch<T>(
                static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
            validate(&v);
            if constexpr (detail::CIsVector<T>::value || detail::CIsAssociativeContainer<T>::value) {
                auto& target = *static_cast<T*>(p);
                T next(std::move(v), target.get_allocator());
                target.swap(next);
            } else
                *static_cast<T*>(p) = std::move(v);
        } else
            throw serialization::Error("type has no deserialization contract");
    }
};
template <> class CNativeType<void> final : public CType {
public:
    using native = void;
    TypeKind kind() const noexcept override {
        return TypeKind::void_type;
    }
    std::type_index native_type() const noexcept override {
        return typeid(void);
    }
    std::size_t size() const noexcept override {
        return 0;
    }
    std::size_t alignment() const noexcept override {
        return 1;
    }
    bool equals(const CType& r) const noexcept override {
        return r.kind() == TypeKind::void_type;
    }
    void validate(const void*) const override {}
    memory::any read_default(std::istream&, const serialization::Format&,
                             const serialization::Context&) const override {
        throw std::logic_error("void cannot be read");
    }
    void write_value(std::ostream&, const memory::any&, const serialization::Format&,
                     const serialization::Context&) const override {}
    memory::any read_value(std::istream&, const void*, const serialization::Format&,
                           const serialization::Context&) const override {
        throw std::logic_error("void cannot be read");
    }
    memory::any copy_reference(const memory::any&, bool) const override {
        throw std::logic_error("void reference");
    }
    memory::any copy_value(const void*) const override {
        return {};
    }
    void assign_value(void*, const memory::any&) const override {
        throw std::logic_error("void is not assignable");
    }
    void restore_value(void*, const memory::any&) const override {
        throw std::logic_error("void is not assignable");
    }
    void write(std::ostream&, const void*, const serialization::Format&,
               const serialization::Context&) const override {
        throw serialization::Error("void cannot be serialized");
    }
    void read(std::istream&, void*, const serialization::Format&,
              const serialization::Context&) const override {
        throw serialization::Error("void cannot be deserialized");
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
