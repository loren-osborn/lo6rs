#pragma once

#include <ilcpl/type_identity.hpp>

#include <memory_resource>
#include <span>
#include <type_traits>
#include <vector>

namespace ilcpl {

enum class TypeKind {
    VOID_TYPE,
    FUNDAMENTAL,
    ENUMERATION,
    CLASS_TYPE,
    UNION_TYPE,
    POINTER,
    LVALUE_REFERENCE,
    RVALUE_REFERENCE,
    QUALIFIED,
    OPAQUE
};

class CNativeType;
template <class T> constexpr const CNativeType& native_type() noexcept;

/// Immutable descriptor; its address is stable for the lifetime of the program.
class CNativeType {
public:
    constexpr CTypeId id() const noexcept {
        return m_id;
    }
    constexpr TypeKind kind() const noexcept {
        return m_kind;
    }
    constexpr const CNativeType* component() const noexcept {
        return m_pComponent;
    }
    constexpr bool isConst() const noexcept {
        return m_const;
    }
    constexpr bool isVolatile() const noexcept {
        return m_volatile;
    }

private:
    constexpr CNativeType(CTypeId id, TypeKind kind, const CNativeType* pComponent = nullptr,
                          bool is_const = false, bool is_volatile = false) noexcept
        : m_id(id), m_kind(kind), m_pComponent(pComponent), m_const(is_const), m_volatile(is_volatile) {}

    CTypeId m_id;
    TypeKind m_kind;
    const CNativeType* m_pComponent;
    bool m_const;
    bool m_volatile;

    template <class T> friend constexpr const CNativeType& native_type() noexcept;
    template <class T> friend struct CNativeDescriptor;
};

// Descriptor construction requires neither sizeof(T) nor an instance of T.
template <class T> struct CNativeDescriptor {
    static constexpr CNativeType make() noexcept {
        if constexpr (std::is_lvalue_reference_v<T>)
            return {type_id<T>(), TypeKind::LVALUE_REFERENCE,
                    &native_type<std::remove_reference_t<T>>()};
        else if constexpr (std::is_rvalue_reference_v<T>)
            return {type_id<T>(), TypeKind::RVALUE_REFERENCE,
                    &native_type<std::remove_reference_t<T>>()};
        else if constexpr (std::is_array_v<T>)
            return {type_id<T>(), TypeKind::OPAQUE};
        else if constexpr (std::is_const_v<T> || std::is_volatile_v<T>)
            return {type_id<T>(), TypeKind::QUALIFIED, &native_type<std::remove_cv_t<T>>(),
                    std::is_const_v<T>, std::is_volatile_v<T>};
        else if constexpr (std::is_pointer_v<T>)
            return {type_id<T>(), TypeKind::POINTER, &native_type<std::remove_pointer_t<T>>()};
        else if constexpr (std::is_void_v<T>)
            return {type_id<T>(), TypeKind::VOID_TYPE};
        else if constexpr (std::is_fundamental_v<T>)
            return {type_id<T>(), TypeKind::FUNDAMENTAL};
        else if constexpr (std::is_enum_v<T>)
            return {type_id<T>(), TypeKind::ENUMERATION};
        else if constexpr (std::is_class_v<T>)
            return {type_id<T>(), TypeKind::CLASS_TYPE};
        else if constexpr (std::is_union_v<T>)
            return {type_id<T>(), TypeKind::UNION_TYPE};
        else
            return {type_id<T>(), TypeKind::OPAQUE};
    }
    static inline constexpr CNativeType VALUE = make();
};

template <class T> constexpr const CNativeType& native_type() noexcept {
    return CNativeDescriptor<T>::VALUE;
}

/// Single-threaded catalog. Registering a type also registers its constituents.
/// The optional resource controls the catalog's dynamic storage.
class CTypeCatalog {
public:
    explicit CTypeCatalog(std::pmr::memory_resource* pResource = std::pmr::get_default_resource())
        : m_types(pResource) {}

    template <class T> const CNativeType& registerType() {
        return registerDescriptor(native_type<T>());
    }

    [[nodiscard]] const CNativeType* find(CTypeId id) const noexcept {
        for (const auto* pType : m_types)
            if (pType->id() == id)
                return pType;
        return nullptr;
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return m_types.size();
    }

    [[nodiscard]] std::span<const CNativeType* const> types() const noexcept {
        return m_types;
    }

private:
    const CNativeType& registerDescriptor(const CNativeType& descriptor) {
        if (const auto* pExisting = find(descriptor.id()))
            return *pExisting;
        if (descriptor.component())
            registerDescriptor(*descriptor.component());
        m_types.push_back(&descriptor);
        return descriptor;
    }

    std::pmr::vector<const CNativeType*> m_types;
};

} // namespace ilcpl
