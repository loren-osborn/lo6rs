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
`ErrorCode::UNSPECIFIED`. Diagnostics can carry an immutable chain of owned `CErrorFrame` values.
The original category and `what()` message identify the immediate cause;
`context()` exposes the outer-to-inner chain (borrowed from the diagnostic),
and `describe()` renders it for people. The frames can contain an operation,
a class and field name, and an optional number of bytes consumed relative to
that operation. They do not claim an absolute position in a possibly
nonseekable input stream. Complete object/graph path tracking is still future work.

`<lo6rs/result.hpp>` defines the move-only `CValueOrError<T, Err = CError>`
(`CResult<T, Err>` is an alias). `Err` must publicly derive from `CError`,
or be `CError` itself. The owner revised the earlier two-member representation
in favor of a typed variant, avoiding compulsory type erasure and unnecessary
construction of an unused successful value:

```cpp
struct CFailure {
    std::unique_ptr<Err> m_pError;
};
std::variant<T, CFailure> m_value;
```

Return a `T` for success and use `CValueOrError<T, Err>::failure()` for a
non-null owned diagnostic. Successful pointers, including pointers to errors,
may themselves be null. `encounteredError()` checks for a live diagnostic;
`hasValue()` checks the success alternative. A consumed failure or a valueless
variant (possible with exceptions enabled) is neither success nor failure.
Moved-from results must not be treated as operation outcomes. `getValue()`
and `getError()` provide nonthrowing nullable typed borrows. `value()` accesses
an existing value and `std::move(result).takeError()` consumes a live failure;
misuse and null failure construction terminate as programming errors. Do not
manually mutate the public variant to manufacture an invalid outcome. Normal
operation failures return diagnostics, not termination. Failure does not
require a default-initializable `T`. For no payload use `std::monostate`.

A caller can preserve the static diagnostic type across payload changes, or
explicitly widen the unique pointer to a base error type without slicing:

```cpp
auto propagated = CResult<OtherValue, CSpecificError>::failure(
    std::move(failed).takeError(), {"outer operation"});
```

`CSpecificError` denotes an application-defined CError subclass. The same
factory on `CResult<OtherValue>` widens to CError. The error object's identity
and context are retained. The existing operations still use the default error
type until more specialized diagnostics are designed. The narrow
`result_fwd.hpp` keeps constrained result declarations usable by `CObject`
without importing the error definition.

The intended `CError` is a reflected `CObject`, with polymorphic ownership and
serializable diagnostics. The current diagnostic still derives from
`std::runtime_error`. The native object base now holds opaque data through
`formats/opaque_data.hpp`, without including `error.hpp` or recovered metadata
definitions. Its legacy throwing cast and descriptor lookup helpers live in
higher-level reflection headers. This removes the direct diagnostic include
cycle, but the allocation-provider contract and class-info initialization must
still be resolved before changing the error base. Keep error construction
independent of successful class-info initialization, respect the allocator
provider, and do not create different diagnostic class layouts for different
compiler-feature configurations. The final error allocation-failure policy
remains open; the present diagnostic uses standard allocation.

`<lo6rs/reflection/generic_properties.hpp>` (also included by
`reflection/object.hpp`) supplies `CObject::tryEditGenericProperty()` and
`tryReplaceGenericProperty()`. Both return `CValueOrError<std::monostate>`.
Raw edits reject dictionary-dependent provenance and native property overrides;
missing fields are also reported without mutation. Successful raw edits clear
stale promoted interpretations. Snapshot replacement is a trusted operation,
not an authorization to bypass typed editing or reinterpret opaque bytes.
The checked commit moves an already staged value/snapshot without throwing.
Copies of caller-supplied values and error allocations still follow the
allocator contract. The legacy adapters preserve their exception categories.
Consumers of the narrow `object_base.hpp` that edit retained properties must
include `generic_properties.hpp` or `object.hpp`. These result APIs do not yet
make the whole object header usable with compiler exceptions disabled.

The optional `valueOrThrow(std::move(result))` convenience is only declared
when `LO6RS_ENABLE_EXCEPTIONS=1`. Its `CErrorException` carrier retains the
original polymorphic diagnostic (`error()`), including when an exception is
copied. Its transitional `CError` base preserves existing catch compatibility.
Existing throwing read APIs still use an internal by-value legacy bridge,
which can slice a custom diagnostic subtype; all current built-in readers
create ordinary `CError` instances. These bridges require compiler exceptions.
Neither bridge duplicates the parser. The final carrier should be separate
from the reflected diagnostic class.

## Propagating a failure across layers

When a child operation returns an error, move its error owner into the caller's
result, optionally adding surrounding context. Do not turn a structured error
back into a generic message, slice its subtype, or invoke a recovery callback
again merely because it reached another layer. `addContext(frame)` enriches the
owned diagnostic in place without copying it. `failure(error_ptr, frame)`
combines transfer and enrichment. The legacy `withContext(frame)` by-value API
still creates a new base diagnostic sharing immutable inner frames; use the
owned path for polymorphic propagation. Frame strings are owned, even when
derived from borrowed names. The original `what()` string remains compatible
with legacy handlers; use `describe()` for the surrounding context. Error and
frame allocations occur on failure, not on a successful primitive read.
Diagnostic allocation failures remain subject to the unresolved allocation policy.

The native Binary/Wire and quoted Text string readers now compose results from
physical reads, length validation and payload decoding, without catch or throw.
`<lo6rs/formats/string_read.hpp>` works with RTTI and exceptions disabled:

```cpp
#include <lo6rs/formats/string_read.hpp>

struct CSettingsValue {
    bool m_bEnabled;
    std::string m_name;
};

[[nodiscard]] lo6rs::CResult<CSettingsValue> tryReadSettings(
    std::istream& input,
    const lo6rs::serialization::BooleanResolver& resolver = {}) {
    using namespace lo6rs;
    using namespace lo6rs::serialization;
    auto enabled = tryReadBinaryBoolean(input, resolver, "Enabled");
    if (enabled.encounteredError())
        return CValueOrError<CSettingsValue>::failure(
            std::move(enabled).takeError(), {"read settings", {}, {}, "CSettings"});
    auto name = tryReadBinaryString(input, 256);
    if (name.encounteredError())
        return CValueOrError<CSettingsValue>::failure(
            std::move(name).takeError(), {"read settings", {}, "Name", "CSettings"});
    return CSettingsValue{enabled.value(), std::move(name.value())};
}
```

The caller publishes the returned value only after the entire operation
succeeds. For example, a truncated name payload after a successful Boolean
repair still returns an error, not a partially reconstructed settings value.
No input rewind or reversal of application callback side effects is implied.
A typical diagnostic is:

```
read settings [class: CSettings] [field: Name]: Binary string: string payload [bytes consumed: 2]: truncated string
```

The Binary string length uses a fixed unsigned 32-bit prefix and the Wire
string length a canonical unsigned 32-bit varint. A malformed prefix retains
its own primitive error code and its own relative byte count. Limits are
checked before allocating or reading payload bytes. Short payloads report
`UNEXPECTED_END_OF_INPUT` (or `INPUT_FAILURE` for other stream failures), and
oversized strings report `STRING_LIMIT_EXCEEDED`. Quoted Text readers preserve
existing escape and whitespace rules, and report invalid delimiters, invalid
escapes, unescaped control characters and limit violations with distinct error
codes. Quoted body byte counts start just after the opening quote, excluding
leading whitespace. Counts in different frames must not be added indiscriminately.
A size limit or malformed string is not a request for application repair.
All string readers accept an optional moved-in standard basic_string buffer
(including allocator-aware strings) and return it only on success. The sized
reader resizes the buffer; the quoted reader appends to it, as in the legacy
implementation. Old built-in string readers delegate to these same operations;
custom physical codecs retain their own interfaces and authority.

`<lo6rs/formats/text_scalar_read.hpp>` provides `tryReadTextNumber<T>()` and
`tryReadTextBoolean()`. They preserve the existing Text token boundaries and
128-byte limit, using a fixed stack buffer instead of a temporary allocated
string. Delimiters remain unread, including record-specific boundaries. A
missing token, oversized token, invalid numeric representation (including
out-of-range values), and invalid Boolean have distinct diagnostic categories.
No Text scalar recovery is implicitly authorized. The legacy Text scalar
entry points delegate to these functions. Like the other result-first readers,
these can be used with both compiler RTTI and exceptions disabled, independently
of reflection.

## Result-based output

`<lo6rs/formats/primitive_write.hpp>` supplies `tryWriteByte()`,
`tryWriteBytes()`, `tryWriteFixed<U>()`, `tryWriteVarint<U>()`,
`tryWriteBinaryLength()`, `tryWriteWireLength()`, `tryWriteBinaryString()`
and `tryWriteWireString()`. These return `CResult<std::monostate>` and use
neither compiler RTTI nor exceptions. The fixed and variable integer writers
preserve the existing native little-endian and canonical Wire encodings.
The existing byte, integer, Binary/Wire count and string writing interfaces
translate their results through the legacy exception bridge.

```cpp
std::ostringstream out;
auto status = lo6rs::serialization::tryWriteBinaryString(out, "example");
if (status.encounteredError()) {
    // Move status with takeError() to the enclosing operation, or inspect describe().
}
```

An unsuccessful stream write reports `OUTPUT_FAILURE`. A string failure
retains whether its length or payload failed. An external stream may already
have received a prefix or partial payload: neither a rewind nor an automatic
retry is promised. In particular, a short bulk output cannot portably report
its exact accepted-byte count via `std::ostream`. Unrepresentable lengths
report `OUTPUT_SIZE_EXCEEDED` before writing a prefix. Use streams with
exception masks cleared; as with the input result APIs, enabled compiler
exceptions requested by the caller's stream or external components are not
caught, and a nonempty exception mask is rejected before I/O when compiler
exceptions are disabled. No recovery callback is appropriate for these hard
physical output failures. Allocation failure remains a separate open policy.

`<lo6rs/formats/text_write.hpp>` supplies `tryWriteTextNumber()`,
`tryWriteTextBoolean()` and `tryWriteQuotedString()`. These use the native Text
spelling (including all existing escape sequences), returning an owned error
on failed output with the appropriate operation context. Quoted strings report
opening, body or closing failures without inventing a stream position. No
extra result object is constructed per character. The ordinary legacy Text
writers delegate to these operations. The separate exact floating-point
inference/evidence writer is still transitional. Neither result nor legacy
interfaces can undo partial external output.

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
    if (!result.encounteredError()) {
        std::cout << std::boolalpha << result.value() << '\n';
        return 0;
    }
    std::cerr << result.getError()->what() << '\n';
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
and RAII rollback with explicit commit. Stage new values where possible, as
in the example above. Existing property snapshot restoration can itself throw;
it must not simply be moved into a noexcept scope-guard destructor. First
establish nonthrowing restore operations or an explicit rollback result and a
policy for rollback failure. Result-based object, graph, resource
and editor operations and optional throwing wrappers over those operations
remain future work; see the [portability restoration plan](development/portability-restoration.md).
