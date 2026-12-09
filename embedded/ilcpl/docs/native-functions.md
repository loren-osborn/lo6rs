# Registered native functions

`<ilcpl/native_function.hpp>` provides checked native invocation without
CObject, CType or any scripting SDK. The application explicitly supplies a
compile-time function pointer to an ordinary free or static function. The
library retains the typed call operation and immutable signature metadata;
it does not attempt to discover functions by name.

```cpp
#include <ilcpl/native_function.hpp>
#include <array>

int add(int a, int b) { return a + b; }

int main() {
    ilcpl::CTypeCatalog types;
    const auto function = ilcpl::CFunction::bind<&add>(types);
    const std::array<ilcpl::BoundaryValue, 2> arguments{
        ilcpl::CNumber{std::int64_t{3}, {}},
        ilcpl::CNumber{4.0L, {}},
    };
    const auto result = function.invoke(arguments);
    if (!result || !result.m_value)
        return 1;
    const auto* number_ptr = std::get_if<ilcpl::CNumber>(&*result.m_value);
    return number_ptr && std::get<std::int64_t>(number_ptr->m_storage) == 7 ? 0 : 1;
}
```

## Choosing an invocation interface

| Need | Interface | Responsibility |
|---|---|---|
| Inspect an exact C++ signature | `function_signature`, `register_signature` | Describe native types without a callable. |
| Invoke a registered free or static function | `CFunction::bind`, `invoke` | Convert neutral arguments, validate arity, translate results and errors. |
| Choose among registered overloads | `resolve_overload`, `invoke_overload` | Rank viable candidates before executing the selected function. |
| Invoke a member or construct an object | `CMethod`, `CConstructor` | Validate receiver and handle lifetimes as well as arguments. |
| Execute arguments prepared by an application adapter | `invoke_prepared`, `invoke_prepared_member` | Perform the typed call; the adapter owns validation and error translation. |

The neutral invocation path checks all arguments before entering user code.
An argument error means the callable was not executed; a native exception or
invalid return lifetime does **not** guarantee that native side effects were
undone. These are invocation results, not transactions. See
[overload selection](overloads.md), [native objects](native-objects.md) and
[object ownership](object-handles.md) for the relevant contracts.

## Signature-only metadata

`<ilcpl/function_signature.hpp>` provides
`function_signature<R, Noexcept, Args...>()` and `register_signature(catalog,
signature)` without instantiating any callable or conversion implementation.
This is useful for hosts such as LO6RS that already have a native registration
mechanism and need exact ILCPL type identities before migrating dispatch.
Descriptors obtained from these templates have program-lifetime storage;
`CTypeCatalog::registerDescriptor()` accepts such descriptors and recursively
registers their components. Do not pass short-lived descriptors to the catalog.
The same signature storage is used by ILCPL's native function and method
bindings. Unsupported transport types can still be described, without
claiming that they are invocable through a particular binding.

## Descriptor and call contract

- `CParameter` records the exact native parameter type. Parameter names are deferred. B7 supplies
  trailing defaults through overload candidates without changing the static signature. `CFunctionSignature` records the result type,
  ordered parameters and whether the function is `noexcept`.
- `CFunction::bind<&function>(catalog)` registers the function pointer type
  and all parameter/result types in the supplied catalog. The immutable
  signature metadata is statically stored and remains valid if the catalog
  is destroyed. The function itself must remain available in the linked program.
- `invoke()` accepts a span of neutral values, optional conversion policy,
  and optional memory resource for returned string storage. The resource
  must remain alive until the result is destroyed.
- All arguments are converted before the registered function is called.
  Incorrect arity or failed conversion does not execute it. A failed
  conversion reports the first invalid zero-based argument index and the
  underlying conversion error.
- A successful invocation returning `void` has no result value; a function
  returning `std::nullptr_t` produces a distinct `CNull` boundary value.
- Native numeric results retain exact integer transport and native type,
  category and width preferences. String-view results are copied into owned
  boundary string storage before return. Native string-view parameters borrow
  the input storage and the called function must not retain them beyond the
  input's lifetime. Returned string views must be valid when the function returns.
- In exception-enabled builds, a C++ exception propagating out of argument
  preparation, the native call or return preparation becomes `native_exception`.
  This error does not imply that a function was never executed; the call may
  have completed or partially executed. Exception-disabled builds report
  ordinary validation errors without exceptions. Process termination and
  allocation failures that terminate a process are not recoverable here.

## Initial scope

B6 supports by-value arithmetic, Boolean, `std::string_view`, and
`std::nullptr_t` parameters/results, plus void results and zero-argument
functions. B7 adds [overload selection and trailing defaults](overloads.md). Registered enum adapters are now supported through [`CEnumTraits`](conversions.md).
Parameter names remain later work.

## Typed object signatures

The same argument preparation and ranking machinery is used by free functions,
methods and constructors. For signatures containing native objects, pointers
or references (rather than direct boundary values), use
`function.invoke(objects, arguments)` or
`invoke_overload(objects, candidates, arguments)` with the cooperating bindings'
`CObjectRegistry`. A missing registry produces `missing_object_registry` before
executing user code. Primitive-only calls retain the original overloads.

Handles can bind exact types or explicitly registered public base conversions.
Const handles cannot bind mutable references or pointers; null binds pointers
but not references. By-value copyable objects are copied only after all
arguments have been validated. A movable class result becomes a new owned
handle. A mutable primitive reference accepts a handle to a native cell.
The registry defers collection during the native invocation; callers should
use a common registry for cooperating handles. Non-owning native returns use the explicit `ReturnLifetime::REGISTERED_OBJECT`
policy described in [native member functions](native-objects.md). A default-deleter
`std::unique_ptr<T>` return adopts the pointee as an exclusive handle, or returns
`CNull` if empty. Ownership-transfer arguments require a separate contract.
See the separate member, constructor, callable and language-binding contracts for
subsequent extensions. The already selected
function may itself be an explicitly disambiguated C++ overload.

The API is intentionally incremental; no attempt has been made to dynamically
construct arbitrary function signatures or to expose arbitrary unregistered
functions. The initial test suite uses only application-provided functions
compiled into the test executable.

## Prepared application-adapter calls

An application with its own checked argument holders can use
`invoke_prepared(callable, tuple)` or
`invoke_prepared_member(member_pointer, receiver, tuple)` from the independent
`<ilcpl/prepared_call.hpp>` header. The original `<ilcpl/native_function.hpp>`
include continues to expose both. Every holder must
provide `get()` yielding the exact native argument and keep its storage valid
through the call. The member pointer may be selected at registration time;
compile-time NTTP binding is not required for this path. These operations
preserve the native return category (including references and void). They do
not translate errors or validate unprepared inputs: those responsibilities
belong to the adapter. Native exceptions propagate to its boundary. The standard
native binders also use the prepared-call path. `assess_direct_argument<T>`
exposes the same direct-value score calculation used by those binders, without
executing a native method. LO6RS uses these APIs for its application transport.

For example, a holder can borrow a mutable native value, and the invocation
can return an actual C++ reference without creating a neutral object handle:

```cpp
#include <ilcpl/prepared_call.hpp>
#include <tuple>

struct CHolder {
    int& m_value;
    int& get() const noexcept { return m_value; }
};

int main() {
    int value = 3;
    auto arguments = std::tuple{CHolder{value}};
    auto& result = ilcpl::invoke_prepared(
        [](int& target) -> int& { ++target; return target; }, arguments);
    return &result == &value && value == 4 ? 0 : 1;
}
```

Do not keep a returned reference beyond the lifetime of the underlying
object. A successful prepared call does not establish a registry ownership
contract. The adapter must validate all holders before invocation, retain any
needed owners, and handle errors or exceptions at its own language boundary.
The [prepared-call regression suite](../tests/prepared_calls.cpp) checks mutable
and const references, void calls, runtime-selected member pointers and exception
propagation, including builds without RTTI or exceptions.

The implementation keeps common invocation results, conversion scores, argument
preparation and ownership-aware result handling in `native_call.hpp`. The
free-function registration interface remains in `native_function.hpp`. These
are organizational boundaries; the neutral call semantics have not changed.
