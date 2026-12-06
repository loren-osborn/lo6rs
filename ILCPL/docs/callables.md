# Reverse calls and first-class callables

`CCallableHandle` is an ordinary retained boundary value. `make_callable`
accepts a callable with signature equivalent to
`CInvocationResult(std::span<const BoundaryValue>, std::pmr::memory_resource*)`.
The closure may be move-only and may retain a language-specific rooted function
or other execution lease. Copies of the handle retain the same callable and
identity. The target is released at its final reference; any engine resources
must be released using that engine's lifetime contract. The chosen memory
resource must outlive the target and all retained handles.

```cpp
ilcpl::CTypeCatalog types;
auto function = ilcpl::make_callable([](std::span<const ilcpl::BoundaryValue> args,
                                        std::pmr::memory_resource*) {
    if (args.size() != 1)
        return ilcpl::CInvocationResult{{}, ilcpl::InvocationError::WRONG_ARITY, {}, ilcpl::ConversionError::NONE};
    const auto n = ilcpl::convert<int>(args[0]);
    if (!n)
        return ilcpl::CInvocationResult{{}, ilcpl::InvocationError::ARGUMENT_CONVERSION, 0, n.m_error};
    return ilcpl::CInvocationResult{ilcpl::BoundaryValue{ilcpl::CNumber{std::int64_t(*n.m_value + 1), {}}},
                                    ilcpl::InvocationError::NONE, {}, ilcpl::ConversionError::NONE};
});
auto step = ilcpl::CScriptFunction<int(int)>::bind(types, function);
auto result = step.invoke(5); // success, result.m_value == 6
```

`invoke_callable` retains its selected target during execution. An empty handle
reports `invalid_callable`. `CCallableDirectory` maps exact names to retained
callables, supports replacement and removal, and returns a copy of the current
handle on lookup. `CScriptFunction::bindNamed` resolves the name anew for each
invocation; the directory must outlive the wrapper. `bind` retains the particular
callable instead. A callable can rebind its own name without invalidating the
active invocation. Named lookup of an engine's actual globals belongs to the
binding, which must keep the directory synchronized or provide its own late
lookup closure.

`CScriptFunction<R(Args...)>` records native signature metadata, marshals direct
native arguments with their exact numeric preferences and applies the same
conversion policy to results as native argument binding. It supports direct
primitives, registered enums and already retained object/callable handles, plus an owning
`std::pmr::string` result. A string-view result is deliberately not supported
because the script's temporary boundary result would expire. Void requires
an absent result; null is distinct. General native reference returns and raw C++ function pointers are not
supported by this neutral reverse-call ABI. Applications such as LO6RS can
provide generated virtual bridges through the checked adapted-callable seam
described below. Native free/static calls can accept and return `CCallableHandle` or
`CObjectHandle` directly; typed native object arguments remain in the member and
constructor interfaces until a subsequent slice extends free functions.

## Error contract

Every typed reverse call returns `CNativeCallResult<R>` (with no value member
for `void`). It includes a status, argument index where appropriate, a
conversion error and optional diagnostic message. Failed conversion is never
silently replaced with a default native value. Missing and unexpected results
are distinct errors. Native exceptions escaping a callable are translated to
`native_exception` in exception-enabled builds; a script exception must be
reported as `script_exception` by its binding. Native C++ exception support is
not required to return structured failures.

`script_error_category()` maps engine-neutral failures to type, reference or
runtime categories; adapters translate them using the engine's own error
mechanism. This categorization is tested independently of SDKs. Actual engine
exception translation remains part of C6. For native signatures that cannot
return a result wrapper (including fixed virtual overrides), an integration
must explicitly choose a native failure policy before exposing that signature:
propagate a native exception only where enabled and permitted, invoke an
application-provided fallback, or terminate. There is no implicit fabricated
return value or exception crossing a `noexcept` boundary. LO6RS's generated virtual bridges preserve their explicit fallback and
exception contracts through adapted callables.

## Exact application-adapter transport

`CAdaptedCallable<R(Args...)>::bind(fn, resource)` returns an optional retained
wrapper for an application-specific typed callable. It creates the same
`CCallableHandle` identity used by the neutral directory, but declares an
exact adapted transport signature. `handle()` can be stored in
`CCallableDirectory`; `fromHandle(handle)` reconstructs the wrapper only if
its signature is identical. An adapted handle is deliberately rejected by
neutral `invoke_callable`, preventing type confusion. Invoke the successfully
bound, non-moved-from wrapper with `operator()`; the target is retained for the
entire call and its reference and void result category is preserved. Binding
rejects null function pointers, empty matching `std::function` targets and
unsafe conversions from value results to references. Allocation/identity
failure follows the same resource contract as ordinary retained callables.
The adapter defines argument validation, result lifetimes and exception/error
translation. This seam does not itself require RTTI or exceptions. LO6RS uses
it for its existing rich value algebra, native member invokers, generated
runtime callbacks, and retained engine leases.
