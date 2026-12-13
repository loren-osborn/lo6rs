# Result-based error handling and application recovery

LO6RS is migrating to result-based operations so that ordinary malformed input
can be handled without compiler exceptions. Recovery and terminal failure are
separate: an application may authorize a specific, mechanically possible
resolution before the reader commits to a failure. This is an incremental
migration, not a claim that the full library already compiles with exceptions
or RTTI disabled.

## Results

`<lo6rs/error.hpp>` defines the diagnostic `lo6rs::CError`, including an
`ErrorCode` category and a human-readable `what()` message. The existing
`lo6rs::serialization::CError` and the new spelling are aliases of the same
type. Its `std::runtime_error` base is retained during migration, so existing
exception handlers continue to work. Legacy message-only constructors report
`ErrorCode::UNSPECIFIED`. The complete structured location/path/cause contract
is still to be developed.

`<lo6rs/result.hpp>` defines `CResult<T>` as `std::variant<T, CError>`.
Alternative zero is the value, alternative one is the error; use
`CResult<std::monostate>` for operations with no successful payload. Return an
explicit value or error; a default-constructed variant is not an error
sentinel. Use `std::get_if` to inspect an alternative without throwing.
Fresh results of the implemented operations are never valueless; do not
assign throwing alternatives into a result and assume that the general
`std::variant` valueless state is impossible. New operations returning results
are `[[nodiscard]]`. The successful value type must be distinct from `CError`
when using type-based variant access.

The optional `valueOrThrow(result)` convenience is only declared when
`LO6RS_ENABLE_EXCEPTIONS=1`. It retains the same error code and message. Existing
throwing read APIs use an internal transitional bridge, even with the new
wrapper opt-in off; they still require compiler exceptions. This is not a
parallel implementation of the parser.

## Typed recovery decisions

A callback is synchronous and trusted application code. It receives borrowed
evidence while recovery remains possible. Use the supplied resolution type,
not a universal "ignore error" flag. A null callback, or an explicit rejection,
means an otherwise unresolved condition becomes a terminal error. A callback
must not override stream bounds, exact physical constraints, or other hard
failures that the specific operation cannot recover from. Existing compatibility
modes remain advance authorization for the behaviors they already permit; do
not request a second decision for such authorized conditions. A one-shot
resolution does not change the compatibility mode or class shim.

For a complete invalid Boolean byte in the native Binary/Wire value codec,
`BooleanResolver` returns `std::optional<bool>`: either replacement Boolean
(including `false`), or `std::nullopt` to fail. An absent resolver rejects the
invalid byte. Valid data and failed reads never invoke it. `CInvalidBoolean`
provides the original byte and, when known, the borrowed serialized field name. The
reader consumes exactly one byte, even when repair is denied; it does not
rewind the stream. Truncation, varint overflow and noncanonical varints remain
hard failures. This is deliberately not a global "repair malformed data" policy.

```cpp
#include <lo6rs/formats/primitive_read.hpp>
#include <sstream>
#include <iostream>

int main() {
    using namespace lo6rs;
    using namespace lo6rs::serialization;
    std::istringstream input(std::string(1, '\x02'));
    auto result = tryReadBinaryBoolean(input,
        [](const CInvalidBoolean& condition) -> std::optional<bool> {
            if (condition.m_stored == 2)
                return false; // application explicitly recognizes this repair
            return std::nullopt;
        });
    if (const auto* value_ptr = std::get_if<bool>(&result)) {
        std::cout << std::boolalpha << *value_ptr << '\n';
        return 0;
    }
    if (const auto* error_ptr = std::get_if<CError>(&result))
        std::cerr << error_ptr->what() << '\n';
    return 1;
}
```

The narrow header supports both compiler features disabled. It also provides
`tryReadByte`, `tryReadFixed<U>` (unsigned little-endian integers), and
`tryReadVarint<U>` (canonical unsigned Wire varints). Use ordinary input streams
with `exceptions() == std::ios_base::goodbit` and nonthrowing stream adapters for
result-based I/O. In an exception-enabled build, explicitly requested stream
exceptions and exceptions from application callbacks retain their ordinary
behavior. In a disabled-exception build a nonempty stream exception mask is
rejected before I/O. Allocation failure and externally throwing dependencies
are not covered by the ordinary malformed-data recovery contract.

## Application options for ordinary object reads

Install the same Boolean resolver in `CSerializationOptions` (or a reusable
`CContext` configuration) for the native Binary/Wire application-value codec:

```cpp
CSerializationOptions options;
options.policy().m_resolveInvalidBinaryBoolean =
    [](const CInvalidBoolean& condition) -> std::optional<bool> {
        if (condition.m_fieldName == "Enabled" && condition.m_stored == 2)
            return false;
        return std::nullopt;
    };
plan.readObject(input, byte_count, destination, options);
```

This uses the context-aware operation, not `readObjectStrict` or another
explicit strict reconstruction convenience, which rejects repair options.
Raw structural flags, custom Boolean representations and value-only inference
probes do not use this callback. An installed custom physical Boolean decoder
continues to own its representation and its failure contract. A rejected
repair fails the legacy object read and its existing transaction prevents
partially reconstructed fields from being published. An accepted repair must
still pass ordinary property validation; it is not permission to bypass object or schema checks.
Object-level read functions still throw in this increment.

External Binary class-version authorization uses the same result-first
pattern, exposed as `tryAuthorizeBinaryVersion` in
`<lo6rs/binary/version_resolution.hpp>`. Its existing
`m_authorizeBinaryVersionMismatch` callback attests to the already selected
layout, not an alternate decoder. Matching versions do not invoke it;
unrepresentable version numbers remain hard failures before authorization.
Permissive mode does not implicitly authorize version aliases.

## Further migration

Separate physical reads, semantic decisions and terminal reporting. A primitive
may return a failure to a caller that has enough context to formulate a safe
recovery request. Avoid callbacks for routine successes, invariant violations,
resource exhaustion or speculative inference. Preserve existing strict and
permissive authority, explicit result propagation, bounded input consumption,
and RAII rollback with explicit commit. Result-based object, graph, resource
and editor operations and optional throwing wrappers over those operations
remain future work; see the [portability restoration plan](development/portability-restoration.md).
