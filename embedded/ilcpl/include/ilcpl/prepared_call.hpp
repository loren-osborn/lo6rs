#pragma once

#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>

namespace ilcpl {

/// Invoke an already-prepared native callable. Holders expose get() and own
/// or borrow the exact native arguments for the duration of the invocation.
/// Application adapters may retain their own storage and validation rules.
/// Unlike the neutral BoundaryValue API, this typed seam preserves native
/// reference results and propagates exceptions to the calling adapter.
template <class Callable, class Tuple>
decltype(auto) invoke_prepared(Callable&& callable, Tuple& prepared) {
    return std::apply(
        [&](auto&... holders) -> decltype(auto) {
            return std::invoke(std::forward<Callable>(callable), holders.get()...);
        },
        prepared);
}

/// Runtime-selected member pointers use the same prepared-call path, without
/// requiring a compile-time non-type template argument or an owning handle.
template <class Method, class Receiver, class Tuple>
decltype(auto) invoke_prepared_member(Method method, Receiver& receiver, Tuple& prepared) {
    static_assert(std::is_member_function_pointer_v<Method>);
    return invoke_prepared(
        [&](auto&&... args) -> decltype(auto) {
            return std::invoke(method, receiver, std::forward<decltype(args)>(args)...);
        },
        prepared);
}

} // namespace ilcpl
