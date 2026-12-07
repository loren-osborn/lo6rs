#pragma once

namespace ilcpl {

namespace detail {

// Each specialization is a distinct object. External-linkage specializations
// are shared across translation units in one linked program.
template <class T> inline unsigned char g_typeIdentityToken{};

} // namespace detail

/// An equality-comparable identity for an exact native C++ type.
/// Valid in one linked program; not a persistent or cross-library identifier.
class CTypeId {
public:
    constexpr bool operator==(const CTypeId&) const noexcept = default;

private:
    explicit constexpr CTypeId(const unsigned char* token_ptr) noexcept : m_pToken(token_ptr) {}

    const unsigned char* m_pToken;

    template <class T> friend constexpr CTypeId type_id() noexcept;
};

/// Obtain the exact type's identity without RTTI, allocation or construction.
/// Unlike typeid, this preserves top-level qualifiers and references.
template <class T> [[nodiscard]] constexpr CTypeId type_id() noexcept {
    return CTypeId(&detail::g_typeIdentityToken<T>);
}

} // namespace ilcpl
