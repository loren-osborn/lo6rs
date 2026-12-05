#pragma once

#include <ilcpl/type_identity.hpp>

#include <memory_resource>
#include <span>
#include <type_traits>
#include <vector>

namespace ilcpl {

enum class TypeKind {
    void_type,
    fundamental,
    enumeration,
    class_type,
    union_type,
    pointer,
    lvalue_reference,
    rvalue_reference,
    qualified,
    opaque
};

class CNativeType;
template <class T> constexpr const CNativeType& native_type() noexcept;

/// Immutable descriptor; its address is stable for the lifetime of the program.
class CNativeType {
public:
    constexpr TypeId id() const noexcept {
        return id_;
    }
    constexpr TypeKind kind() const noexcept {
        return kind_;
    }
    constexpr const CNativeType* component() const noexcept {
        return component_;
    }
    constexpr bool is_const() const noexcept {
        return const_;
    }
    constexpr bool is_volatile() const noexcept {
        return volatile_;
    }

private:
    constexpr CNativeType(TypeId id, TypeKind kind, const CNativeType* component = nullptr,
                          bool is_const = false, bool is_volatile = false) noexcept
        : id_(id), kind_(kind), component_(component), const_(is_const), volatile_(is_volatile) {}

    TypeId id_;
    TypeKind kind_;
    const CNativeType* component_;
    bool const_;
    bool volatile_;

    template <class T> friend constexpr const CNativeType& native_type() noexcept;
    template <class T> friend struct NativeDescriptor;
};

// Descriptor construction requires neither sizeof(T) nor an instance of T.
template <class T> struct NativeDescriptor {
    static constexpr CNativeType make() noexcept {
        if constexpr (std::is_lvalue_reference_v<T>)
            return {type_id<T>(), TypeKind::lvalue_reference,
                    &native_type<std::remove_reference_t<T>>()};
        else if constexpr (std::is_rvalue_reference_v<T>)
            return {type_id<T>(), TypeKind::rvalue_reference,
                    &native_type<std::remove_reference_t<T>>()};
        else if constexpr (std::is_array_v<T>)
            return {type_id<T>(), TypeKind::opaque};
        else if constexpr (std::is_const_v<T> || std::is_volatile_v<T>)
            return {type_id<T>(), TypeKind::qualified, &native_type<std::remove_cv_t<T>>(),
                    std::is_const_v<T>, std::is_volatile_v<T>};
        else if constexpr (std::is_pointer_v<T>)
            return {type_id<T>(), TypeKind::pointer, &native_type<std::remove_pointer_t<T>>()};
        else if constexpr (std::is_void_v<T>)
            return {type_id<T>(), TypeKind::void_type};
        else if constexpr (std::is_fundamental_v<T>)
            return {type_id<T>(), TypeKind::fundamental};
        else if constexpr (std::is_enum_v<T>)
            return {type_id<T>(), TypeKind::enumeration};
        else if constexpr (std::is_class_v<T>)
            return {type_id<T>(), TypeKind::class_type};
        else if constexpr (std::is_union_v<T>)
            return {type_id<T>(), TypeKind::union_type};
        else
            return {type_id<T>(), TypeKind::opaque};
    }
    static inline constexpr CNativeType value = make();
};

template <class T> constexpr const CNativeType& native_type() noexcept {
    return NativeDescriptor<T>::value;
}

/// Single-threaded catalog. Registering a type also registers its constituents.
/// The optional resource controls the catalog's dynamic storage.
class TypeCatalog {
public:
    explicit TypeCatalog(std::pmr::memory_resource* resource = std::pmr::get_default_resource())
        : types_(resource) {}

    template <class T> const CNativeType& register_type() {
        return register_descriptor(native_type<T>());
    }

    [[nodiscard]] const CNativeType* find(TypeId id) const noexcept {
        for (const auto* type : types_)
            if (type->id() == id)
                return type;
        return nullptr;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return types_.size();
    }

    [[nodiscard]] std::span<const CNativeType* const> types() const noexcept {
        return types_;
    }

private:
    const CNativeType& register_descriptor(const CNativeType& descriptor) {
        if (const auto* existing = find(descriptor.id()))
            return *existing;
        if (descriptor.component())
            register_descriptor(*descriptor.component());
        types_.push_back(&descriptor);
        return descriptor;
    }

    std::pmr::vector<const CNativeType*> types_;
};

} // namespace ilcpl
