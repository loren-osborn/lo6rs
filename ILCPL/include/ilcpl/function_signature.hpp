#pragma once

#include <ilcpl/type_catalog.hpp>

#include <array>

namespace ilcpl {

struct CParameter {
    const CNativeType* m_pType;
};

struct CFunctionSignature {
    const CNativeType* m_pReturnType;
    std::span<const CParameter> m_parameters;
    bool m_bIsNoexcept;
};

namespace detail {
// Signature metadata is independent of the supported invocation transports.
// For example, a native signature can describe an application-specific class
// before any binding knows how to transport instances of that class.
template <class R, bool Noexcept, class... Args> struct CFunctionSignatureStorage {
    static inline constexpr std::array<CParameter, sizeof...(Args)> PARAMETERS{
        {{&native_type<Args>()}...}};
    static inline constexpr CFunctionSignature SIGNATURE{&native_type<R>(), PARAMETERS, Noexcept};
};
} // namespace detail

/// Exact native parameter and result types, with program-lifetime storage.
/// No callable, allocation, conversion, or RTTI is required to inspect them.
template <class R, bool Noexcept, class... Args>
[[nodiscard]] constexpr const CFunctionSignature& function_signature() noexcept {
    return detail::CFunctionSignatureStorage<R, Noexcept, Args...>::SIGNATURE;
}

/// Register a signature's component types in an application-owned catalog.
inline void register_signature(CTypeCatalog& catalog, const CFunctionSignature& signature) {
    catalog.registerDescriptor(*signature.m_pReturnType);
    for (const auto& parameter : signature.m_parameters)
        catalog.registerDescriptor(*parameter.m_pType);
}

} // namespace ilcpl
