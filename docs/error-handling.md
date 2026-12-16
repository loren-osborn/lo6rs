# Result-based error handling and application recovery

LO6RS is migrating to result-based operations so that ordinary malformed input
can be handled without compiler exceptions. Recovery and terminal failure are
separate: an application may authorize a specific, mechanically possible
resolution before the reader commits to a failure. This is an incremental
migration, not a claim that the full library already compiles with exceptions
or RTTI disabled.

## Why support both propagation modes?

Native C++ exceptions are a useful language feature. LO6RS is not trying to
invent a superior exception system: its result architecture intentionally
preserves much of the diagnostic, propagation and recovery functionality of
exceptions for environments that cannot or choose not to enable them.
Resource-constrained systems, embedded targets and game consoles motivate
this portability requirement. An application should not lose meaningful
failure information or recovery opportunities merely because compiler
exceptions are disabled. This is a goal for recoverable library failures, not
a promise to recover from every allocation failure or external exception.

With compiler exception support enabled and native propagation selected, the
migrated implementation deliberately throws at the original terminal failure
site, not after a result has traversed several callers. A debugger configured
to break on throw can therefore inspect the relevant native stack and local
state before unwinding. Both propagation modes carry the same structured
error. Scoped return mode remains useful for speculative or recoverable
operations. Legacy adapters still undergoing migration do not yet guarantee
this behavior throughout the core.

## Source-site reporting (migration increment)

`<lo6rs/failure_reporting.hpp>` supplies `CCallStackDebugContext`,
`ErrorPropagation::{RETURN_ERROR, THROW_EXCEPTION}`, scoped `CFrame`,
`LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(context)` and `LO6RS_FAIL(context, error_expression)`. Pass a
concrete error expression or an unpublished typed `std::unique_ptr<Err>`.
The macro captures the current semantic frames, then returns a compatible
immutable result or throws `CSpecificException<Err>` at its expansion site.
The exception owns the same diagnostic and can be caught as `CException`.
Both exception classes and migrated throwing entry points are absent when
`LO6RS_ENABLE_EXCEPTIONS=0`. The live context is noncopyable, operation-local,
and explicitly passed; its immutable diagnostic snapshot survives scope exit.
Use `LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(context);` as a declaration statement
inside a braced lexical scope to select return-error mode for speculative calls.
It restores the previous mode on scope exit, including exception unwinding.
This changes LO6RS reporting policy only; it does not suppress foreign exceptions.
Do not share an active context across concurrent operations.
When `LO6RS_ENABLE_EXCEPTIONS=0`, the macro expands to nothing (its argument is
not evaluated), the `CPropagationScope` type is absent, no propagation mode or
mode nesting counter is stored, and `propagation()` always returns `RETURN_ERROR`.
Invalid modes (including `THROW_EXCEPTION` in this configuration) passed to the
context constructor still terminate as programming contract violations.
Diagnostic frames and snapshots are unchanged. The configuration must be
consistent across translation units sharing these types: context layout depends
on it.

For example, `tryReadWireString(in, max)` returns a result in all builds;
`readWireString(in, max)` exists only with optional exceptions enabled. Both
call the same implementation. Anticipated stream failures in migrated byte
and payload paths are translated when compiler support is available. A
throwing wrapper never deliberately converts a returned failure at its outer
boundary; terminal reporting happens inside the operation. The older
`valueOrThrow` and internal legacy adapters below remain transitional, not
patterns for new code. Causal diagnostics are supported by composition; CError reflection is implemented,
while full mapper integration remains open. See the [checkpoint](design-migration/implementation-checkpoint.md)
for precise scope and qualification.

### Reflected body and binary schema results

The internal `serialization::write_object_impl` accepts a call-stack context
and returns `CResult<std::monostate>`. Native field framing, property address
and constraint checks, retained field ordering, binary class registration and
reconciliation, and supported descriptor payloads propagate errors through
that result. Successful emission is not transactional: a stream may already
contain a partial body when a later operation fails. Legacy format, descriptor,
and application callbacks still require their compatibility contract; this
increment does not make the entire document/graph writer exception-free.

Binary class dictionary registration, type-description construction, read
ordering, and dynamic schema validation also have context-taking result
implementations. Their legacy interfaces delegate to those implementations.

### Checked class definition building

`CClassInfo::tryAddProperty`, `tryAddManagedProperty`, `tryAddReadOnlyProperty`
and `CRuntimeDefinedClass::tryAddRuntimeProperty` check publication state,
inspection policy, descriptor, presentation, and inherited name collisions
before appending a new binding. Failed definitions leave the property list
unchanged. Runtime properties also check their semantic default.
`trySetFactory`, `trySetNativeObjectType` and `tryBorrowNativeObject` return
results for invalid registration or exposure. An expired view or an
incompatible authoritative descriptor is rejected before exposing a handle.
Legacy registration and exposure methods retain compatibility exceptions;
application-defined non-result descriptor hooks remain a legacy boundary.

### Runtime schema construction

`CSchemaRegistry::tryCapture`, `tryRebuild` and `tryAddType<T>` provide checked
descriptor operations. A checked reconstruction callback takes the schema
arguments and the current call-stack context and returns
`CResult<TypedType<T>>`; ordinary built-in numeric, Boolean, string and
localized string descriptor reconstruction uses this path. Capture callbacks
recognize descriptor identity and must return an optional argument list.

`schema::tryInstallRuntimeSchema` validates the declaration, privately stages
its entire class inventory and publishes that inventory only after success.
`tryCaptureRuntimeSchema` checks declaration portability. The legacy
`addType` callback remains supported by the compatibility capture, rebuild and
installation methods, not by checked reconstruction. Legacy application
preparation and custom descriptors remain compatibility boundaries.

## Results

`<lo6rs/error.hpp>` defines the diagnostic `lo6rs::CError`, including an
`ErrorCode` category and a human-readable `what()` message. The existing
`lo6rs::serialization::CError` and the new spelling are aliases of the same
type. `CError` directly derives from `CObject`; optional native exception carriers
are separate objects. Legacy exception adapters remain during migration. Legacy message-only constructors report
`ErrorCode::UNSPECIFIED`. Diagnostics can carry an immutable chain of owned `CErrorFrame` values.
The original category and `what()` message identify the immediate failure;
`context()` exposes the outer-to-inner chain (borrowed from the diagnostic),
and `describe()` renders it for people. The frames can contain an operation,
a class and field name, and an optional number of bytes consumed relative to
that operation. They do not claim an absolute position in a possibly
nonseekable input stream. Complete object/graph path tracking is still future work.

An independently meaningful failure may refer to its cause using the optional
`std::shared_ptr<const CError>` constructor argument. `cause()` borrows it and
`shareCause()` retains it. The causal owner is fixed at construction; the
error and its cause retain their own diagnostic paths. `describe()` renders
both, including nested causes; `what()` remains the immediate message. For
ordinary propagation preserve the original error instead of inventing another
cause. Construct causes from already published immutable errors; do not retain
mutable aliases. The causal chain is not yet reflected or serializable.

`<lo6rs/result.hpp>` defines the immutable typed outcome
`CValueOrError<T, Err = CError>` (`CResult<T, Err>` is an alias). `Err` must
publicly derive from `CError`, or be `CError` itself. The private variant holds
an inline successful `T` or a failure with shared immutable state:

```cpp
struct CFailure {
    const std::shared_ptr<const Err> m_pError;
    const std::shared_ptr<const CErrorContext> m_pContext;
};
std::variant<T, CFailure> m_value;
```

Return a `T` for success or construct a failure from a non-null
`std::unique_ptr<Err>`. The factory publishes the diagnostic as shared const
state; no successful `T` is constructed on failure. Successful pointers may
be null. `hasValue()` and `encounteredError()` distinguish the alternatives.
`getValue()` and `getError()` are nullable const borrows; `value()` returns a
checked `const T&` from an lvalue result. `shareError()` returns a copy of the
immutable typed error owner. There is no mutable access, public variant,
assignment, or error extraction. Copy construction follows `T`'s normal
copy semantics; moving a whole result may move its successful payload, so
that source is no longer the original outcome. Moving a failure preserves
both owners in the source. Immutability is shallow, not a promise about
objects reached through pointer-valued payloads. Null failure construction
and invalid checked access terminate only as programmer invariant violations.
Ordinary operation failures return errors. For no payload use `std::monostate`.

A caller can preserve the static diagnostic type across payload changes, or
explicitly widen to a base error type without consuming or slicing it:

```cpp
auto propagated = CResult<OtherValue, CSpecificError>::propagateFailure(
    failed, {"outer operation"});
```

`CSpecificError` denotes an application-defined CError subclass. The same
factory on `CResult<OtherValue>` widens to CError. `getError()` identifies the
original typed diagnostic; `context()` and `describeError()` on the result
include its own complete immutable context chain. A new outer frame does not
modify the original diagnostic or any other result. Propagation without a
frame shares the existing chain. The narrow `result_fwd.hpp` keeps constrained
result declarations usable by `CObject` without importing the error definition.

`CError` now directly derives from `CObject`, not `std::exception`. The
lightweight object base still does not include the error definition or complete
class metadata. Constructing errors, including captured context and causal
errors, does not require an application allocation or metadata provider.
Ordinary diagnostic allocation uses the standard heap, as before. Ordinary
provider-backed objects still require the explicit provider; their class
allocation binds the matching deallocation function before allocation.

Including `<lo6rs/reflection/error_classes.hpp>` now registers the built-in
reflected diagnostic classes during program startup, without an explicit
`initialize_error_reflection()` call. Legacy initialization functions remain
available. Narrow error construction, inspection and native casting still do
not require reflection or an application provider. The special narrow-header
accessor hook remains an implementation gap: ordinary class identity must
ultimately be infallible under the owner's uniform initialization architecture.
Cross-translation-unit startup ordering and the complete compiler-disabled core
are not yet qualified.

The reflected error stores message, code, captured context and causal error;
`CInvalidBooleanError` adds the offending byte. `CErrorContext` is also a
reflected object; live `CErrorFrame` values remain independent lightweight stack
frames. Shared const results remain immutable in ordinary use; reflection can
construct and populate a diagnostic, as for other objects. Managed links reject
cycles. Application-defined diagnostic subclasses need their own native
identity and reflected class registration. Genuine allocation exhaustion is
outside the recovery guarantee (Q05.01–02).

`<lo6rs/reflection/generic_properties.hpp>` (also included by
`reflection/object.hpp`) supplies `CObject::tryEditGenericProperty()` and
`tryReplaceGenericProperty()`. Both return `CValueOrError<std::monostate>`.
Raw edits reject dictionary-dependent provenance and native property overrides;
missing fields are also reported without mutation. Successful raw edits clear
stale promoted interpretations. Snapshot replacement is a trusted operation,
not an authorization to bypass typed editing or reinterpret opaque bytes.
The checked commit moves an already staged value/snapshot without throwing.
Copies of caller-supplied values and error allocations still follow the
allocator contract. Optional `editGenericProperty()` and `replaceGenericProperty()` share the
source-site implementation and exist only with `LO6RS_ENABLE_EXCEPTIONS=1`.
Temporary internal legacy adapters preserve their exception categories for
unmigrated consumers.
Consumers of the narrow `object_base.hpp` that edit retained properties must
include `generic_properties.hpp` or `object.hpp`. These result APIs do not yet
make the whole object header usable with compiler exceptions disabled.

The optional `valueOrThrow(result)` convenience is only declared when
`LO6RS_ENABLE_EXCEPTIONS=1` and requires copy-constructible `T`. It copies the
successful value, or throws a `CSpecificException<Err>` sharing the original
diagnostic (`error()`) and complete context (`context()`, `describe()`). It
cannot recover the live source call stack of an already completed operation;
prefer the paired throwing entry point. Copies follow the normal copy
semantics of `T` (including allocator selection).
The internal by-value legacy bridge moves its own local successful payload to
avoid additional copies and preserve the original string allocator. The transitional
`CLegacyException` derives from `std::runtime_error` and
shares the original diagnostic and captured context. Legacy custom integer/
index catch-to-result conversions still copy a base diagnostic. `CException`
and `CSpecificException<Err>` remain the separate optional public carriers.
Legacy bridges require compiler exceptions; they do not duplicate the parser.

## Propagating a failure across layers

Use `propagateFailure(child, frame)` to construct an independent failure
outcome. Do not consume the child result, mutate its error, slice its subtype,
or repeat recovery. Add context to an exclusively owned diagnostic only
before publication; once shared, attach new immutable outer frames to the
new result. `describeError()` renders all frames and the original message.
`CError::describe()` on the original diagnostic renders its original frames.
The additional shared ownership control block and contextual frames allocate
only on failure. Genuine memory exhaustion is outside the recovery guarantee;
reject invalid input sizes and configured limits before allocating.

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
        return CValueOrError<CSettingsValue>::propagateFailure(
            enabled, {"read settings", {}, {}, "CSettings"});
    auto name = tryReadBinaryString(input, 256);
    if (name.encounteredError())
        return CValueOrError<CSettingsValue>::propagateFailure(
            name, {"read settings", {}, "Name", "CSettings"});
    return CSettingsValue{enabled.value(), name.value()};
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
    // Propagate status without consuming it, or inspect status.describeError().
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
physical output failures. Genuine memory exhaustion is outside the recovery guarantee.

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

### Native Binary and Wire scalar results

Include `<lo6rs/formats/binary_scalar.hpp>` for the complete native scalar
operation without pulling in reflection or legacy throwing format classes.
`tryReadBinaryScalar<T>()`, `tryReadWireScalar<T>()`,
`tryWriteBinaryScalar()` and `tryWriteWireScalar()` support Boolean, integral
values up to eight bytes and four- or eight-byte IEEE floating values. The
Binary integer is little-endian; Wire uses canonical varints with zigzag for
signed integers. Booleans and floating values use the same representation in
both formats. Floating values preserve bits, including signed zero and NaN
payloads. The readers accept nonseekable input and neither reader nor writer
retries or rewinds after failure; an output prefix can already have been
emitted. A failed read carries the original primitive diagnostic and context.

```cpp
#include <lo6rs/formats/binary_scalar.hpp>

lo6rs::CResult<std::int32_t> read_delta(std::istream& input) {
    return lo6rs::serialization::tryReadWireScalar<std::int32_t>(input);
}
```

These narrow operations compile with both compiler features disabled. They are
native physical operations, not contextual field codecs: an invalid Boolean
is rejected rather than repaired, and no new compatibility authority or mode
change is introduced. Contextual Boolean resolution remains in the existing
codec path. The legacy `CBinary` and `CWire` scalar entry points now delegate
to these same operations through the transitional throwing bridge; their
full headers still require compiler exceptions. The disabled-feature stream
configuration contract is the same as for the underlying primitives.


### Native Text names and address identities

The independent `<lo6rs/formats/text_names.hpp>` header provides
`tryReadOptionalTextName`, `tryReadRequiredTextName` and `tryWriteTextName`.
All use the existing bare ASCII identifier and quoted-name grammar. Optional
absence is a successful `std::nullopt`, not a failure; an empty quoted name,
invalid escape, truncated quoted token or exceeded limit is a failure.
Whitespace preceding the token is consumed using the stream locale; the first
non-name delimiter and successful lookahead at EOF retain the existing stream
behavior. A bare name exceeding its limit leaves the first excess byte unread.
An invalid output length fails before any bytes are emitted; a sink failure
can leave a partial spelling. External stream exceptions and allocation
failures follow the existing result-layer limitations.

```cpp
#include <lo6rs/formats/text_names.hpp>
#include <lo6rs/formats/identity.hpp>

auto name = lo6rs::serialization::tryReadOptionalTextName(input, 99);
if (name.encounteredError()) {
    report(name.describeError());
} else if (name.value()) {
    use_name(*name.value());
} // Otherwise the name is omitted; the next delimiter remains available.

auto identity = lo6rs::serialization::tryParseAddressIdentity32("4294967295");
if (identity.hasValue())
    use_identity(identity.value());
```

`tryParseAddressIdentity32` accepts a canonical unsigned decimal 32-bit
identity, including the empty spelling for the reserved null identity. It
rejects explicit zero, leading zeros, signs, overflow and trailing bytes.
It does not assign an address, authorize a reference or change a document's
identity policy. The success path no longer converts the number back into
an allocated string to check the spelling.

These result-first operations require neither compiler RTTI nor exceptions.
With compiler exception support enabled the legacy internal name and identity
adapters delegate to them and preserve their existing error messages. New
application-facing code can opt into `valueOrThrow` with
`LO6RS_ENABLE_EXCEPTIONS=1`; the default remains off. Existing object/graph
APIs that still use the transitional throwing adapters remain to be migrated.
The required quoted-name result is returned directly; optional quoted-name
composition currently copies the immutable string into an optional value.
Avoid assuming this path is allocation-neutral; its cost is unmeasured.

### Source-site Text scalars

`tryReadTextNumber<T>`, `tryReadTextBoolean`, `tryWriteTextNumber` and
`tryWriteTextBoolean` share their implementation with `readTextNumber<T>`,
`readTextBoolean`, `writeTextNumber` and `writeTextBoolean` (the latter four
are declared only when `LO6RS_ENABLE_EXCEPTIONS=1`). The active context
captures the scalar and token frames before reporting. Whitespace and
lookahead translate anticipated `ios_base::failure`; a clean EOF ending a
valid token remains successful, even with an EOF exception mask. A genuinely
failed stream is not treated as an absent token. Compiler-disabled builds
reject nonempty exception masks before I/O. The stream is not rewound.

Diagnostic frames are now owned by the live context in a vector, with scope
guards retaining indices rather than pointers to stack objects. This avoids
an optimized GCC dangling-pointer diagnostic without disabling warnings.
The vector may allocate on successful operations, retains capacity within an
operation, and keeps snapshots independent. No allocation-free success-path
or build-time improvement is claimed. Scope exit still checks LIFO ordering
in production, and mode overrides do not allocate.

### Source-site Text strings and names

The quoted-string and name operations now also share an active context with
optional `readQuotedString`, `writeQuotedString`, `readOptionalTextName`,
`readRequiredTextName` and `writeTextName` entry points. A malformed quoted
name captures both the name and quoted-body frames at the failure site.
The grammar, delimiter retention, clean optional absence, and string limits
remain unchanged. Anticipated `ios_base::failure` from whitespace, escaped
output and direct stream-buffer lookahead is translated when available;
other application exceptions retain their usual behavior. An output failure
may leave a partial escape, and input is not rewound. Existing virtual and
object-reader adapters remain transitional.

### Configurable physical integer values

`<lo6rs/stream/integer_values.hpp>` is independent of the reflected object
system, format registry, allocator provider and the old virtual stream
codec interface. It provides `tryReadFixedWidthInteger`,
`tryWriteFixedWidthInteger`, `tryReadBase128Integer` and
`tryWriteBase128Integer`, plus corresponding source-site throwing variants
when enabled. Semantic widths are 1, 2, 4 or 8 bytes, and fixed physical
widths can be any 1–8 bytes. Both significance orders are supported. Signed
bit patterns use two's complement for fixed width and ZigZag for base-128.

```cpp
#include <lo6rs/stream/integer_values.hpp>

using namespace lo6rs::serialization;
const CStreamIntegerShape shape{4, StreamSignedness::UNSIGNED_VALUE};
auto outcome = tryReadFixedWidthInteger(input, shape, 3,
                                        StreamByteOrder::BIG_ENDIAN_ORDER);
if (outcome.hasValue())
    use_value(outcome.value());
else
    report(outcome.describeError());
```

Invalid configuration and unrepresentable writes fail before output. A read
can consume its full bounded physical extent before discovering semantic
width overflow; noncanonical base-128 may be detected earlier. A transport
failure can leave partial output or consumed input. Neither API rewinds.
Compiler-disabled builds reject nonempty stream exception masks; anticipated
I/O exceptions are translated if compiler handling is available.
`fixed_width_integer()` and `base128_integer()` retain their existing virtual
interface temporarily, but delegate physical reads/writes to the new shared
result layer; they still require compiler exceptions pending migration of the
virtual stream contracts. The semantic shape and byte-order enums retain
names and namespace; their definition moved to `formats/integer_shape.hpp`.

## Result-first context preparation (sprint 05)

The narrow headers `formats/identity_bindings.hpp`, `formats/asset_context.hpp`
and `formats/context.hpp` can now be used without compiler exception support.
`CSerializationBindings::tryBind()` checks the forward and reverse identity
maps before publication, with an RAII rollback for the second insertion.
`CAssetContext::tryCreate()`, `tryTransitionTo()`, `tryBindCatalog()` and
`tryFreeze()` validate before changing persistent state. `CContext` also offers
`tryTransitionCompatibility()`, `tryBindCatalog()`, `tryNested()`,
`trySequenceElement()`, `tryNestedDocumentInheritingKnowledge()`,
`tryNestedDocumentIsolated()` and `tryClaimRecordObject()`. The configurable
text grammar has `CTextSyntax::tryValidate()`. Nested documents retain the
existing independence and resource-budget rules.

Internal `detail::CAssetReadScope::tryBegin(const CContext&)` owns the staged
transaction through the successful result's unique pointer. Keep the result
alive on the originating thread and preserve proper scope nesting. A failed
preparation or discarded transaction leaves the parent unchanged. Nested read
scopes borrow the same transaction; only its owner can commit. The synchronous
`m_tryPrepareAssetRead` callback receives active execution state and diagnostic
context and returns `CResult<std::monostate>`; do not install it together with
`m_prepareAssetRead`. The result-first scope does not invoke the legacy void
callback. Legacy document readers use the same setup with the transitional
stack constructor. Application exceptions are not universally intercepted.

These are incremental migration interfaces. Some old value-returning helpers
are still guarded by `LO6RS_HAS_EXCEPTIONS` because existing codecs catch the
legacy `CError`; they are not final optional throwing APIs. The old graph
boundary, inline schema and opaque capture hooks remain guarded legacy session
interfaces, not migrated capabilities. The typed Binary recovery notification
itself is result-first. Full virtual format and CType dispatch, diagnostic
reflection, and root/child compatibility mapper publication remain outstanding.

## Collection and opaque Text result migration (sprint 08)

Virtual collection framing, the native sequence cursor and Binary/Wire
array/vector/optional codecs with result-native elements now propagate the
same active diagnostic context through opening, element and closing operations.
Decoded collection values remain private until successful completion. A
caller can still observe a consumed input prefix or partial external output;
these operations do not promise stream rollback. Configured markers are not
consumed when an excess next item is rejected. Opaque Text parsing returns
bounded, fully constructed evidence; comparison distinguishes nonmatch from
invalid evidence. See [sprint 08](design-migration/sprint-08.md).

The cursor constructed through a legacy type-erased/custom-format callback
path still depends on legacy exceptions; its result-named internal methods
are not a no-throw guarantee for those callbacks. Native result dispatch
selects only supported Binary/Wire element contracts. Do not expose these
legacy adapters as final public result APIs; remove them after the type-erased
format/virtual property contracts migrate. The reflected error/provider
bootstrap remains outstanding, with a concrete experiment plan in the
[fresh handoff](development/exception-migration-continuation.md).

## Sprint 09: native Text and erased collection framing

The native Text and legacy-counted Text sequence paths now share active
result context with native scalar and collection codecs. For erased collection
framing, the `CSequenceResultCodec` table holds the complete opening,
item-boundary and closing contract, and the read cursor. Configured collection
policies take precedence. The erased `sequence_*_impl` overloads preserve the
caller's diagnostic context and do not call a legacy throwing callback when
no result capability is present. The old reflected consumers still use the
legacy adapters; migrating these requires the virtual element and property
operations. Do not treat their conversion boundary as the final exception
API. Remaining field/graph/tree and custom format contracts are separate.

A nonproduction direct-CObject-inheritance experiment shows that the current
provider-free scalar diagnostic and incomplete-CObject independent-header
guarantees cannot both be kept with that direct base change. The existing
allocation/metadata and header contracts remain intact in production. See the
[sprint 09 report](design-migration/sprint-09.md) for the observed link failures
and the explicit unresolved boundary; no new owner decision is implied.


## Sprint 10: field framing and semantic CType results

`CFieldResultCodec` contains eight required ordinary field-framing callbacks,
optional named/preserved header callbacks and optional `CNamedFieldResultLayoutCodec`.
Its required callbacks and any installed retained-layout table must outlive
`CFormat`. Exact built-ins use native result grammar; custom formats can
provide their own explicit `fieldResultCodec()`. A copied descriptor whose
physical grammar changes must replace or clear the corresponding result table.
Legacy-only custom formats do not silently acquire the built-in grammar.

`CType::supportsResultValueOperations()` and `supportsResultIO(format, context)`
are explicit opt-in queries. A legacy descriptor does not implicitly acquire
native semantics just because its storage type matches a built-in. The initial
virtual operations accept an active `CCallStackDebugContext&` and return
`CResult`: `validateImpl`, `copyValueImpl`, `constructOwnedValueImpl`,
`assignValueImpl`, `restoreValueImpl`, `requireReadReplacementImpl`,
`readDefaultImpl`, `readValueImpl`, `readImpl` and `writeImpl`. Unsupported
operations report a source-site failure rather than invoke old callbacks.
The caller still owns the native storage lifetime, alignment and type contract;
null storage and mismatched boxed types are diagnosed on the supported paths.

Supported native scalar types include bool and the native integer/IEEE floating
families. Bounded descriptors validate semantic bounds; a successful result
read yields a validated replacement, not the descriptor's configured semantic
default. Copy and restoration may preserve previously invalid native state;
assignment and construction validate before publishing. Result sequence and
optional descriptors recurse through their element descriptors; native
collection codecs alone are not a substitute for semantic validation. Direct
vector reads stage with the target allocator and swap after successful framing
and validation. Stream input/output prefixes and allocation/user callback
failures retain their existing separate contracts.

The ordinary reflected field traversal selects the result contract where
supported, then still crosses the old object-transaction exception boundary.
Legacy catches for `std::out_of_range` and `memory::bad_any_cast` are maintained
by the temporary property adapter; the optional new exception mode instead
reports at the original failure site. The full core is not yet compiler-
exception-independent. Arrays, other semantic families, boxed/default/native
lifetime hooks not listed above, managed setters, property constraints, graph
and object publication, and generic/tree/graph format hooks still need migration.
No change to the CError bootstrap contracts or Q06 rollback guarantees was made.
See [sprint 10](design-migration/sprint-10.md).

## Native property policies (sprint 12)

For a writable native property whose descriptor advertises result value
operations, `CProperty::supportsResultOperations()` also checks that property
callbacks have no legacy-only throwing contract. The `copyImpl`, `validateImpl`,
`assignImpl` and `restoreImpl` operations carry the active diagnostic context
and add a property-name frame. Result setters registered through
`addManagedProperty` accept `(Owner&, const T&, CCallStackDebugContext&)` and
return `CType::OperationResult`; independent constraints registered through
`addPropertyConstraint` (or `LO6RS_PROPERTY_CONSTRAINT`) accept
`(const T&, CCallStackDebugContext&)` and the same return type. Use `LO6RS_FAIL`
at the actual callback failure site. A setter retains responsibility for its
own replacement semantics; the descriptor and independent constraint are
checked before normal assignment. Snapshot copy and restoration are not new
semantic assignments and do not revalidate old invalid values. Managed
restoration still invokes the setter and can fail. Result-capable native arrays
are restricted to safe nonthrowing native replacement; custom or
allocator-sensitive element replacement is not bypassed. Legacy interfaces
remain adapters pending migration of their consumers.

The existing object reader stages native assignments as result callbacks and
propagates their failures and final property validation failures to rollback
without intermediate exceptions. Restored native snapshots use the same
active context. Successful restoration permits adaptation at the remaining
legacy boundary; failed restoration is explicitly reported, retaining the
primary result diagnostic as the cause when available. Legacy custom callbacks
can still throw and are handled by the existing transaction catch. This is
not a new result-only object reader: framing, decoding, snapshot capture,
unknown/dynamic handling, translation and finalization still have legacy
paths. A failed restoration can leave partial changes.

## Configured string and physical identity results (sprint 14)

`CStreamStringCodec::writeImpl` and `readImpl` carry the active diagnostic
context; `tryWrite` and `tryRead` start a result-only operation. Built-in
quoted, terminated, counted, counted-and-terminated, dictionary, hexadecimal
and Unicode string codecs report their own recoverable failures and propagate
failures from nested codecs and dictionary services. Configured
`CStreamValueAccess` and `CBinaryDocumentSession` string operations select the
configured representation and preserve context. Ordinary value strings prefer
the stream-value binding; explicit Binary enum-name roles use the document
session when present. LegacyText continues to ignore configured overrides.
Reflected standard, managed and PMR strings use the same dispatch; decoded
replacement uses the destination allocator. Configured Binary reference
encoding and built-in physical identity dispatch now share result paths,
including address syntax checks and null identity handling. Custom format
reference hooks and graph traversal remain legacy. The old stream string
wrappers and the framed/custom string adapter are transitional, not final
exception-independent APIs. See [sprint 14](design-migration/sprint-14.md).


## Physical graph and raw collection result contracts (sprint 15)

`CGenericResultCodec`, `CInlineGraphResultCodec`, `CTreeResultCodec` and
`CTableCountResultCodec` describe the respective physical grammar operations;
callbacks receive the active `CCallStackDebugContext`. Text graph discovery
returns bounded staged records, not published native objects. Opaque replay
passes the active context through reference callbacks. Raw variants preserve
the ordinal even if alternative types repeat. Raw maps preserve deterministic
key ordering, two-element entries and allocator selection; duplicate keys and
malformed framing return errors. These operations stage values on read.
`read_dispatch_impl` and `write_dispatch_impl` use the configured format
inventory and reject a foreign descriptor before I/O. Envelope table opening
is distinct from configurable property framing; Binary document sessions
retain their selected count representation. Legacy custom/semantic operations
are not automatically result-native. See [sprint 15](design-migration/sprint-15.md)
for the precise qualification boundary and remaining full-core blockers.

## Semantic collection and bitfield results (sprint 16)

For supported native children, semantic variants preserve the active ordinal,
validate the selected alternative, copy snapshots and stage replacement before
publication. Semantic associative descriptors validate key and mapped values,
read into staged containers, and preserve destination allocators on replacement.
`entriesImpl`, `composeEntriesImpl`, `mapSetImpl`, `mapEraseImpl` and
`mapRenameImpl` expose immutable boxed snapshots and structured errors through
erased capabilities. `DUPLICATE_ASSOCIATIVE_KEY` distinguishes editing and
composition collisions. Bitfields provide result-native member lookup/get/set,
packed validation and named or packed I/O; child constraints and width checks
retain their diagnostic context. Unsupported result-native capabilities report
an error, not a silent fallback to a legacy throwing operation. Legacy entry
points still support custom/legacy-only descriptors, and the editor/session
consumers have not yet migrated. See [sprint 16](design-migration/sprint-16.md).

## Runtime values, dynamic sections and collection access (sprint 17)

`CRuntimeValue::createImpl`, `createDefaultImpl`, `copyImpl`, `assignImpl` and
`resetImpl` use the descriptor's result contracts and release unconstructed
storage on failure. Replacement is staged before swapping ownership. Allocation
exhaustion remains subject to the provider contract. `CType::defaultValueImpl`,
`constructDefaultOwnedValueImpl`, `copyConstructOwnedValueImpl`, and
`resetValueImpl` preserve semantic defaults rather than assuming zero storage.
Unsupported legacy-only descriptors return a structured error on these paths.
Supported dynamic property section reads stage a bag without publishing it;
result-native object bag edits validate against declared and recovered fields
before replacement. Existing custom/legacy codecs retain their legacy paths.
Erased variant and collection operations provide checked access and immutable
boxed composition; nested collection-path helpers propagate results. The full
editor transaction, object/graph transactions and metadata preconditions are
not yet result-native. See [sprint 17](design-migration/sprint-17.md).

## Configured field continuation and planning (sprint 18)

The native field callback contract carries the caller's diagnostic context
through the frame and the nested value codec. A hook cannot report success
by omitting or repeating its continuation or by discarding a failed callback
result. The first reported callback diagnostic is propagated, not reconstructed
from its message. Staged encoding rejects failed payloads before emitting their
frame; this is not a promise of rollback for arbitrary output stream failures.
The checked built-in frame and string factories, framed numeric/string/index
codecs, Base64 transform and dependency/knowledge planning are usable without
compiler exceptions. Existing custom throwing adapters and enclosing document
operations remain transitional. See [sprint 18](design-migration/sprint-18.md).

## Transform framing and direct object references (sprint 19)

The built-in byte-transform pipeline, modular delta, planar rearrangement,
optional DEFLATE, checksummed and indented frames return native results through
checked continuations. Checked factories validate transform configurations;
staged writes do not publish a failed child payload. This does not guarantee
rollback of arbitrary stream failures or custom callback side effects. Legacy
custom byte transforms retain an exception-capable compatibility adapter.
Borrowed, shared and weak reference validation, boxed storage and direct identity
I/O use structured results, including nullability, class compatibility, const
bindings and shared ownership failures. Tree/graph traversal callbacks retain
legacy contracts; direct identity codecs do not silently bypass those callbacks.
See [sprint 19](design-migration/sprint-19.md) for qualification and limitations.

## Checked views, bit framing and compatibility selection (sprint 20)

`CObjectView::tryRead` and `tryGet` return checked borrowed pointers.
`CBitUnsignedCodec::tryCreate`, the aligned payload result helpers and
`CBitLengthFrame` result operations accept the existing source-site context.
Staged bit writes publish only after successful staging; streaming writes are
not rollback operations. Anticipated stream I/O exceptions are now reported as
bit cursor I/O status; arbitrary application callback exceptions are not
converted. `CClassInfo` checked profile lookup/validation and `CContext`/
`CAssetContext` profile selection propagate diagnostics and preserve staged
transaction semantics. Legacy custom translation callbacks remain. See
[sprint 20](design-migration/sprint-20.md) for qualification and limitations.

## Enumeration conversion and class publication (sprint 21)

`CType::enumNameImpl`/`enumValueImpl`, `CClassInfo::methodImpl` and runtime
definition validation use source-site result contracts. Metadata staging validates
all entries before publishing their type bindings and uses allocator-aware
`copyBoxedImpl` snapshots. `try_register_runtime_class`, `CAssetContext::tryAddClass`
and `CContext::tryAddCompatibilityClass` return diagnostics and publish only
after validation (asset-read transactions stage publication until commit).
Legacy publication wrappers explicitly permit custom descriptors with only the
old throwing snapshot contract; native publication requires native value
operations. No failure retry through legacy code occurs. Legacy adapters may
translate diagnostics to historical exception categories and are not equivalent
to selected source-site propagation. See [sprint 21](design-migration/sprint-21.md).

### Checked resource identities and retention (sprint 22)

Checked catalog `itemNameImpl`, `findIdImpl`, `retainImpl` and `releaseImpl`
return structured outcomes. `CResourceIndex::createImpl`, `withIndexImpl` and
`setImpl` propagate failures through the caller's context; a `setImpl` callback
returns `CResult<std::monostate>` and receives the active context. The original
retention is preserved on rejected replacement and the candidate is released on
failure or unwinding. The callback must not directly invalidate the transaction's
owned retentions. Destruction cannot report a returned result; broken ownership
invariants during cleanup remain fatal. The legacy exception-pointer setter and
unmigrated resource consumers still require exception support. See [sprint 22](design-migration/sprint-22.md).

### Normal class identity is not a recoverable operation (sprint 23)

The owner-directed final design establishes normal class identity during
static initialization; `GetStaticClassInfo()` and `GetClassInfo()` should
not report missing metadata. Current explicit descriptor/error bootstrap
hooks remain an implementation gap, not an intended result contract. Reflected
causal/context chain cycle rejection now uses `CYCLIC_DIAGNOSTIC_CHAIN` and
result-native managed setters; legacy property wrappers retain their existing
invalid-argument behavior. See [sprint 23](design-migration/sprint-23.md).

### Graph preflight (sprint 24)

Record-envelope validation, graph identity indexing and class authorization
now share result-native implementations. Invalid envelopes, unknown classes
and rejected classes have structured error codes. The outer legacy reader
still adapts these results; complete graph transactions are not yet native
result paths. See [sprint 24](design-migration/sprint-24.md).

### Canonical fingerprints and Binary string sections (sprint 25)

Canonical schema, dynamic vocabulary, string/class dictionary and resource
mapping fingerprints now propagate structured validation and bounds failures.
Configured offset, counted and externally verified Binary string sections
share result-native operations. Rejected external evidence does not publish the
fixed mapping. Outer document sessions still use legacy boundary adapters;
this is not completion of document or object transactions.

### Dictionary negotiation and configured value sessions (sprint 26)

Stored dictionaries, Wire dictionary exchange, configured value plans/session
construction and embedded Binary class records now have native result paths.
Malformed records and rejected negotiation messages do not publish the candidate
state. Stream consumption is not rolled back; outer document transactions and
legacy class-section adapters remain. See [sprint 26](design-migration/sprint-26.md).

### Runtime property and factory validation (sprint 27)

`CProperty::addressImpl` now propagates runtime slot lookup failures as
`INVALID_PROPERTY_STORAGE`. Supported runtime semantic properties can use
the existing result-native copy/assign/restore paths. `CClassInfo::createImpl`
and `tryCreate` own a candidate until exact class and runtime bridge
validation succeed; rejected objects are destroyed and contextual ownership
is attached only after validation. `INVALID_OBJECT_FACTORY_RESULT` identifies
missing/null/incompatible factories and bridges. The shared
`construct_document_object_impl` additionally reports
`INVALID_DOCUMENT_CONSTRUCTION` for invalid parameters, inspection-only
classes and incompatible parameterized returns. The outer tree/graph adapter
retains legacy exception categories. Arbitrary application callbacks and
bridge constructors have not yet migrated. See [sprint 27](design-migration/sprint-27.md).

### Sprint 28: graph identities, recovery and property snapshots

`CAddressIdentity32` and `graph_index_impl` share checked operations with
legacy graph paths. `construct_unknown_object_impl` preserves class evidence
only after factory validation; base narrowing rejects incompatible hints
without replacing the selected base. `CPropertySnapshot::captureImpl` and
`restoreImpl` preserve native diagnostic results on supported properties.
Legacy-only properties and enclosing reconstruction still use legacy adapters.
See [sprint 28](design-migration/sprint-28.md).

### Sprint 29: reconstruction preflight

`strict_read_options_impl`, `permissive_policy_impl`, `graph_plan_impl` and
`read_inline_graph_records_impl` preserve structured failures through native
preflight. Body selection failures use `INVALID_DOCUMENT_CONSTRUCTION`; graph
plan/record errors use `INVALID_GRAPH_ENVELOPE`, and strict/permissive policy
errors use `INVALID_COMPATIBILITY_PROFILE`. The native inline reader returns no
partial record vector on failure (stream consumption is not rolled back).
Legacy public reconstruction adapters remain. See [sprint 29](design-migration/sprint-29.md).

### Sprint 30: graph class resolution and physical table reading

Profile lookup distinguishes a successful nonmatch from ambiguous, excluded or
invalid selections. Native graph authorization uses that distinction. Binary
class reference reads now propagate the caller's diagnostic context through
index/name decoding and external version policy. Native positional table
header acquisition and suffix validation preserve physical layouts and stage
records before reconstruction. Outer graph, tree and configured section
transactions still have legacy adapters. See [sprint 30](design-migration/sprint-30.md).

### Sprint 31: configured graph read and population preparation

Native graph envelope hooks acquire physical records, and preflight validates
these before the class loader or any factory. `preparePopulationImpl` carries
one context through acquisition, indexing, authorization, factory validation,
snapshot capture and checked identity binding. Snapshot capture and binding
are staged before each candidate enters the unpublished population. Rollback uses native snapshot restoration where
supported and continues cleanup after failures. The first failed restoration
diagnostic is retained as the legacy rollback error cause; the original
reconstruction exception remains nested. The old
public graph read, custom legacy hooks and reflected body operations still
require compiler exceptions. See [sprint 31](design-migration/sprint-31.md).

### Sprint 32: reflected body and graph transaction propagation

`read_object_checked_impl` returns ordinary native body failures with the active
context. Graph scheduling and supported envelope completion now consume results
before population rollback and legacy adaptation. Direct restoration continues
after independent failures. Legacy callbacks and public graph boundaries still
require compiler exceptions. See [sprint 32](design-migration/sprint-32.md).

### Sprint 33: high-density structural and configured serialization

The structural record publisher preflights supported properties, captures and
restores native snapshots and attempts independent restoration after a failure.
Native ordered-line parsing, editing and writing, Binary class dictionary section
validation and codecs, and configuration plans/default headers return original
errors through an explicit `CCallStackDebugContext`. Legacy outer consumers still
adapt results, and legacy custom callbacks require compiler exceptions. Physical
I/O may have partial effects on failure; unpublished candidate state is not
published by a failing outer transaction. See [sprint 33](design-migration/sprint-33.md).

## Sprint 34 — cleanup and speculative decoding

Append-only builder bookkeeping uses nonthrowing scope rollback. Retained
index setters share scoped cleanup and preserve the original diagnostic or
legacy exception pointer. Native speculative Text/Binary decode runs in
scoped return mode: malformed/range/extent nonmatches are successful empty
optionals; operational errors preserve their diagnostics. UNSPECIFIED is a
transitional nonmatch for older result codecs and requires finer classification.
Legacy custom codecs use a compiler-enabled adapter. Evidence witness and outer
transactions remain transitional.

## Sprint 35 — editor and reflected transaction rollback

Supported editor changes use native property snapshots and assignment results.
Failed undo/redo retains the history entry; independent changes restore even
when another restoration fails. The internal editor failure tree preserves both
primary and restoration evidence, including legacy exception pointers.
Direct/structural publication uses one shared result-driven rollback operation;
native compound errors retain the primary cause and restoration description
under the existing single-cause CError contract. Legacy compound failures retain
the restoration diagnostic and nested original exception. Rollback runs in
return mode, preserving source-site throwing when selected. Graph snapshot
restoration shares the same helper. Legacy public/custom callback adapters remain
transitional; full exception-disabled reflection is not yet qualified.
