#pragma once

namespace ilcpl {

namespace detail {

// Each specialization is a distinct object. External-linkage specializations
// are shared across translation units in one linked program.
template <class T> inline unsigned char type_identity_token{};

} // namespace detail

/// An equality-comparable identity for an exact native C++ type.
/// Valid in one linked program; not a persistent or cross-library identifier.
class TypeId {
public:
    constexpr bool operator==(const TypeId&) const noexcept = default;

private:
    explicit constexpr TypeId(const unsigned char* token) noexcept : token_(token) {}

    const unsigned char* token_;

    template <class T> friend constexpr TypeId type_id() noexcept;
};

/// Obtain the exact type's identity without RTTI, allocation or construction.
/// Unlike typeid, this preserves top-level qualifiers and references.
template <class T> [[nodiscard]] constexpr TypeId type_id() noexcept {
    return TypeId(&detail::type_identity_token<T>);
}

} // namespace ilcpl
