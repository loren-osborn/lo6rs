/** @file
 * @brief Strict and permissive reconstruction policy entry contracts.
 */
#pragma once
#include <lo6rs/reflection.hpp>
#include <lo6rs/serialization/read_policy.hpp>

namespace lo6rs::serialization::detail {
/// Validate the explicit native base pack in declaration order, without invoking any factory.
template <class... Bases>
CResult<std::monostate> require_unknown_factories_impl(CCallStackDebugContext& ctx) {
    std::optional<CResult<std::monostate>> failure;
    auto validate = [&]<class Base>() {
        auto checked = ::lo6rs::detail::require_unknown_factory_impl<Base>(ctx);
        if (checked.encounteredError()) {
            failure.emplace(std::move(checked));
            return false;
        }
        return true;
    };
    if constexpr (sizeof...(Bases) > 0) {
        if (!(validate.template operator()<Bases>() && ...))
            return *failure;
    } else {
        (void)validate;
    }
    return std::monostate{};
}
template <class... Bases>
CResult<CContext> permissive_read_options_impl(const CContext& options,
                                               CCallStackDebugContext& ctx) {
    const auto checked = require_unknown_factories_impl<Bases...>(ctx);
    if (checked.encounteredError())
        return CResult<CContext>::propagateFailure(checked);
    return permissive_policy_impl(options, ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class... Bases> CContext permissive_read_options(const CContext& options) {
    CCallStackDebugContext ctx;
    return legacy_result_value(permissive_read_options_impl<Bases...>(options, ctx));
}
#endif
} // namespace lo6rs::serialization::detail
