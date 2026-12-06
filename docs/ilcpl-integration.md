# LO6RS and ILCPL integration decisions

LO6RS is separating native function invocation from semantic property
reflection. The [Interlanguage Call Portability Layer](../ILCPL/README.md)
is an independently buildable, in-tree component, with its own tests,
license and [design contract](../ILCPL/docs/design-contract.md). No separate
repository or separately installed dependency is planned. ILCPL cannot depend
on LO6RS. LO6RS now uses its native type descriptors and signature metadata,
and delegates direct numeric call coercion to ILCPL. Existing semantic
validation, native call thunks and engine-specific bridges remain active
while the integration proceeds. Follow the [ILCPL roadmap](../ILCPL/docs/roadmap.md).

## Semantic types and construction

CType describes serializable property types rather than native function
parameters. Native type identity and callable signatures belong to ILCPL.
LO6RS retains responsibility for semantic defaults, optional units, numeric
ranges and increments, property validation, serialization and editing. The
precise distinction between allowed-value increments and editor increments
is a later CType design detail. Expose construction for constructible semantic
values and CObject classes, using their applicable semantic constraints and
defaults; native constructor invocation itself need not depend on CType.

## Application names and wire format

Human-readable wire identifiers are expressed in the developer's language of
origin. They are not localized in memory, on disk or on a network. Any future
translation for multilingual developer tools is exclusively a UI presentation
transformation and does not change the underlying identifier. Changes to wire
names may require a compatibility/migration policy. End-user localization
remains a separate feature.

| Entity | Example C++ symbol | Human-readable name | Wire name policy |
|---|---|---|---|
| Class | `CEnemyCreature` | Enemy Creature | Prefer the symbol name, provisionally; not finalized. |
| Property | `m_currentHealth` | Current Health | Human-readable name. |
| Enumeration member | `MAXIMUM_SPEED` | Maximum Speed | Human-readable name. |
| Resource list | Not required | Creatures | One human-readable name, also the filename. |

Symbol names remain accessible through APIs, chiefly for programming errors
and diagnostics. Human-readable property and enumeration names are normally
explicitly supplied. A convenient default property name may remove `m_`, split
camel case and capitalize words. A default class display name may remove the
leading `C` and split TitleCase. Acronyms and other edge cases are deferred.
These are LO6RS application conventions, not ILCPL native-type naming rules.

## Existing positioned enumerations and flags

The design must describe existing C++ enum values and integral definitions
without renumbering them. An enumeration at bit offset three may have actual
values 0, 8, 16, 24 and 32. Automatic numbering uses the offset as the increment
exponent, rather than defining another logical value. No second ordinal is
stored, used on the wire or implicitly accepted by conversion. Explicit sparse
values and existing flag combinations are also legitimate use cases.
For the example, the native value 16 and its declared names denote the same
member; the number 2 does not. A containing bitfield must not shift already
positioned values a second time. Packed-field composition and independent flag
validation will be refined through the CType redesign. C++ aliases and integral
constants do not establish distinct native overloadable types by themselves.

For languages without enumerated types, the initial conversion policy accepts
declared symbolic names (both human-readable and internal names) and valid
native numeric values, preferring the human-readable name on output. ILCPL
can carry that metadata without depending on LO6RS wire conventions.

## Test integration

When LO6RS tests are enabled, its CMake project builds ILCPL test targets and
registers the ILCPL suites with the same CTest run (`make test` and CI).
The isolated build-contract test is included. Ordinary LO6RS consumers with
tests disabled configure the SDK-independent ILCPL core but not its tests,
Node binding or developer targets. An installed LO6RS package includes the
ILCPL headers and relocatable sibling CMake package. No separate installation
is required. The independent ILCPL package still does not include LO6RS.

## Phase D integration checkpoint

The first vertical slice introduces production package composition, native
identity and direct numeric call conversion without changing persistent names.

- `CType::nativeDescriptor()` provides an optional ILCPL native identity for
  the underlying storage. All standard `CNativeType<T>` descriptors (including
  `void`) supply it. External CType implementations may leave it absent. Two
  semantic descriptors can share native identity while having different
  constraints and defaults. The native descriptor does not replace CType.
- `CMethod::nativeSignature()`, `nativeReceiverType()`, and
  `nativeMemberPointerType()` describe exact C++ types independently of the
  semantic parameter/result descriptors, including references, const receiver
  and `noexcept`. A method registered through an explicitly converted member
  pointer describes that pointer type. `registerNativeTypes(catalog)` adds
  these descriptors and their constituent types to a caller-owned ILCPL
  catalog. Their static lifetime does not depend on the catalog's lifetime.
- `CSession::invoke()` and `invokeCallable()` now delegate direct numeric
  script-to-native argument and result conversions to ILCPL. Numeric bounds
  and validation remain LO6RS responsibilities. Semantic property assignment,
  explicit `decodeValue()`, structural values, enums, and object/list tokens
  retain the original rules. A rejected argument does not execute the method.
- Generated runtime virtual entry points now verify the exact declaring
  member-pointer identity before checking an optional fallback or invoking
  a runtime implementation. The declaring class is distinct from the ultimate
  native class in an inherited bridge layer. The script key still selects the
  published method; a mismatched signature, receiver type or const qualification
  cannot silently dispatch to another callback.
- The session exposes `callConversionPolicy()` and `setCallConversionPolicy()`.
  The default is ILCPL's absolute `1/256` integer tolerance, with no relative
  scaling. See [scripting](scripting.md#native-properties-methods-and-custom-values)
  for the numeric string grammar and remaining transport limits.

Remaining Phase D work: typed overload groups and candidate ranking; the
actual ILCPL invocation/handle and callable registries for CObject-backed
receivers; migrating the generated override call transport and callback
lifetime to ILCPL; separating all method registration and invocation contracts from CType;
optional engine migration and full compiler/SDK qualification. The existing
native thunk and generated virtual callback transport are not yet replaced. This slice does not mark Phase C's missing Duktape/Lua reference
bindings complete.

Both components follow the [shared coding standard](development/coding-style.md).
See the [naming conventions](development/naming-conventions.md) and [ILCPL
mappings](../ILCPL/docs/naming-conventions.md) for C++ API compatibility mappings and qualification evidence.
