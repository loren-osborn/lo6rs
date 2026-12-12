/** @file
 * @brief Eligibility of value-only native storage for reflected record bindings.
 */
#pragma once
#include <lo6rs/byte_buffer.hpp>
#include <lo6rs/reflection/type.hpp>
#include <array>
#include <optional>
#include <string>
#include <vector>
#include <variant>

namespace lo6rs::serialization::detail {
// Both the native storage shape and its semantic descriptor must agree. A
// collection's resource traversal adapter is present even for plain integers;
// inspect its element descriptor rather than rejecting every such adapter.
inline bool record_unowned_type(const CType& type) {
    return type.objectReferenceKind() == ObjectReferenceKind::NONE &&
           !type.hasCapability<CObjectCapability>() && !type.hasCapability<CListCapability>();
}

template <class T> struct CRecordBinding {
    static constexpr bool SUPPORTED = std::is_arithmetic_v<T> || std::is_enum_v<T>;
    static bool matches(const CType& type) {
        return SUPPORTED &&
            type.nativeType() == ilcpl::type_id<std::remove_cvref_t<T>>() && record_unowned_type(type) &&
               !type.hasCapability<CResourceTraversalCapability>() &&
               (type.kind() == TypeKind::INTEGER || type.kind() == TypeKind::FLOATING ||
                type.kind() == TypeKind::ENUMERATION || type.kind() == TypeKind::VALUE);
    }
};
template <class A> struct CRecordBinding<std::basic_string<char, std::char_traits<char>, A>> {
    using Storage = std::basic_string<char, std::char_traits<char>, A>;
    static constexpr bool SUPPORTED =
        std::is_copy_constructible_v<Storage> && std::default_initializable<Storage>;
    static bool matches(const CType& type) {
        return type.nativeType() == ilcpl::type_id<std::remove_cvref_t<Storage>>() &&
            type.kind() == TypeKind::VALUE &&
               record_unowned_type(type) && !type.hasCapability<CResourceTraversalCapability>();
    }
};
template <> struct CRecordBinding<CByteBuffer> {
    static constexpr bool SUPPORTED = true;
    static bool matches(const CType& type) {
        return type.nativeType() == ilcpl::type_id<CByteBuffer>() &&
            type.kind() == TypeKind::BLOB &&
               record_unowned_type(type) && !type.hasCapability<CResourceTraversalCapability>();
    }
};
template <class T, class A> struct CRecordBinding<std::vector<T, A>> {
    using Storage = std::vector<T, A>;
    static constexpr bool SUPPORTED =
        CRecordBinding<T>::SUPPORTED && !std::same_as<T, bool> && std::default_initializable<A> &&
        (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>);
    static bool matches(const CType& type) {
        const auto* element_ptr = type.elementType();
        return SUPPORTED && type.nativeType() == ilcpl::type_id<std::remove_cvref_t<Storage>>() &&
               type.kind() == TypeKind::SEQUENCE && record_unowned_type(type) && element_ptr &&
               CRecordBinding<T>::matches(*element_ptr);
    }
};
template <class T, std::size_t N> struct CRecordBinding<std::array<T, N>> {
    using Storage = std::array<T, N>;
    static constexpr bool SUPPORTED =
        CRecordBinding<T>::SUPPORTED && std::default_initializable<T> && std::copy_constructible<T>;
    static bool matches(const CType& type) {
        const auto* element_ptr = type.elementType();
        return SUPPORTED && type.nativeType() == ilcpl::type_id<std::remove_cvref_t<Storage>>() &&
               type.kind() == TypeKind::ARRAY && record_unowned_type(type) &&
               type.fixedExtent() == N && element_ptr && CRecordBinding<T>::matches(*element_ptr);
    }
};
template <class T> struct CRecordBinding<std::optional<T>> {
    static constexpr bool SUPPORTED = CRecordBinding<T>::SUPPORTED;
    static bool matches(const CType& type) {
        const auto* element_ptr = type.elementType();
        return SUPPORTED && type.nativeType() == ilcpl::type_id<std::optional<T>>() &&
               type.kind() == TypeKind::OPTIONAL && record_unowned_type(type) && element_ptr &&
               CRecordBinding<T>::matches(*element_ptr);
    }
};
/// Reuse the semantic variant descriptor, never infer physical tag numbers
/// from it. Only recursively supported value-only alternatives qualify.
template <class... T> struct CRecordBinding<std::variant<T...>> {
    using Storage = std::variant<T...>;
    static constexpr bool SUPPORTED = (CRecordBinding<T>::SUPPORTED && ...) &&
                                      std::default_initializable<Storage> &&
                                      std::copy_constructible<Storage>;
    template <std::size_t... I>
    static bool matchesAlternatives(const CType& type, std::index_sequence<I...>) {
        return ((type.alternativeType(I) &&
                 CRecordBinding<T>::matches(*type.alternativeType(I))) && ...);
    }
    static bool matches(const CType& type) {
        return SUPPORTED && type.nativeType() == ilcpl::type_id<std::remove_cvref_t<Storage>>() &&
               type.kind() == TypeKind::VARIANT && record_unowned_type(type) &&
               type.alternativeCount() == sizeof...(T) &&
               matchesAlternatives(type, std::index_sequence_for<T...>{});
    }
};
} // namespace lo6rs::serialization::detail
