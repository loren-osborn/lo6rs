# Next interface refactoring priorities

Review of `efebf505` and the pre-alpha cleanup, December 11, 2026. This
is a source-grounded worklist, not a new feature roadmap. The governing
[pre-alpha policy](pre-alpha-policy.md) permits deliberate source breaks;
[the review plan](documentation-review.md) remains active. Do not add a second
set of forwarding APIs for these proposed changes.

## 1. Separate application options from active serialization execution

**Initial separation implemented after `e443e3cc`.** The former `CContext`
contained 51 public data declarations. `CSerializationOptions` now groups
caller inputs as limits, policy, knowledge, borrowed bindings, optional host
state and identity encoding. `CContext` owns a private copy and separate
execution services. See [the options guide](../serialization-options.md) and
[the migration note](../pre-alpha-migration.md#context-and-options).

Ordinary entry points accept options through intentional one-way construction
of a fresh context; native codecs continue to receive a `const CContext&`.
There is no conversion back to options, and no obsolete public field aliases.
An independent inherited document constructs fresh state from selected inputs
instead of copying and resetting every execution field. An isolated document
accepts only reusable options, with parent limits clamped and independent asset
knowledge. Inherited asset reads share the active transaction explicitly.

Remaining work in this area: the external identity carrier is also used by
document traversal in the operation-local copy; its internal mutation API and
borrowed session lifetime deserve further review. The existing internal
`detail::context_execution` bridge is not an application extension API. The
entry point signatures remain context-based to avoid duplicate overloads and
support actual nested calls. Root callers should use options; internal code
must not copy active services into independent documents. No general guarantee
of safe retained callback references is added. Do not expand this into feature
work before the owner resumes the feature roadmap.

## 2. Make prepared-plan responsibilities explicit

`CPreparedSerializationPlan` now names both actual alternatives, but still
exposes the full direct/tree/graph facade. `directOnly()` identifies a
structural body and `inlineLayout()` rejects for a document. The three physical
variants are in `configured_stream.hpp`, and the reserved application mode enum
is nested in this facade. Review moving the application-mode vocabulary into an
independent mode header, and naming plan-category/capability queries by the
operation they authorize. Retain one common plan for class dispatch where a
caller genuinely needs both alternatives; don't multiply overlapping facades.
Consider moving the header to `serialization/prepared_plan.hpp` when its
responsibilities settle, without a forwarding include. Test wrong-category
operations before transport I/O, immutable snapshots, exact class selection and
all supported topology operations (`tests/serialization_dispatch.cpp`,
`tests/reflected_record_layout.cpp`, `tests/stream_profiles.cpp`).

## 3. Finish isolating meaningful historical qualification

| Existing source | Finding | Recommended disposition |
|---|---|---|
| `formats/legacy_text.hpp`, `formats/text.hpp`, `formats/factory.hpp`, `formats/value_codecs.hpp`, `serialization/generic_values.hpp` | The old counted Text tag is explicitly selectable, not in the default tuple. Current `CText` inherits `CLegacyText`; descriptor construction compares the exact inherited hooks and the generic scanner recognizes its type. Removing the tag without extracting shared text machinery would break current Text and custom grammar qualification. | Extract reusable lexical/field and collection framing services; express the counted format as an example/test policy and retain useful old counted, unknown-field and nonseekable fixtures. Replace exact old-type tests with capability/grammar checks. No built-in historical default or parse guessing. |
| `formats/options.hpp`, `resources/index_codec.hpp`, `binary/{session,document_transport,recovery}.hpp` | `m_bLegacyResourceNameDomain` is a pre-canonical-name special case, also represented in Binary flags/evidence. `tests/resource_identity.cpp` exercises the explicit migration. | Determine whether the existing paired resource-name hooks and contextual mappings can express the old name domain; retain an independent fixture if useful, and remove the historical boolean/flag when equivalent generic qualification exists. Do not silently reinterpret references. |
| `binary/policies.hpp` | `BinaryReferenceEncoding::LEGACY_STRING` describes a real selectable physical encoding. | If the string encoding is useful independently, rename it descriptively (e.g. `STRING_ID`), retaining the behavior and chosen persisted enum/flag semantics. Do not remove reusable encoding just because its name says legacy. |
| `scripting/native_boundary.hpp` | Explicit conversions between the engine protocol and neutral native invocation values; adapters still depend on those conversions. | Audit actual engine/client usage; migrate to one clear boundary where feasible rather than remove working conversions by name. |
| `reflection/compatibility.hpp`, `CAssetContext` and contextual property views | These implement general application-selected semantic descriptions, not obsolete compatibility wrappers. | Keep them; clarify construction/ownership and authorization interfaces. |

No new historical external application code belongs in the library. ALife's
geometry helper is already moved into `examples/support`. Useful lightweight
native geometry storage and generic CTypes remain, independent of whether any
specific old representation is retained.

## 4. Naming and semantic versus native descriptors

The source findings from the earlier review are now suitable for mechanical
breaking changes, rather than permanent aliases:

- `CDynamicPropertyType` in `reflection/dynamic_properties.hpp` is a tag plus a
  `TypePtr`, not a type descriptor; rename to `CDynamicPropertyTypeEntry`.
- `CSequenceType<T,A,Semantic>` in `reflection/sequence.hpp` wraps
  `std::vector<T,A>`, even when used for a semantic polygon. Rename the native
  descriptor to `CVectorType` and consider a consistent native factory name.
  Keep physical sequence framing and portable semantic kinds distinct from
  native storage spelling. Do not change unrelated variables or codecs.
- `schema::CSchemaType` in `schema_definitions.hpp` is a portable reflected
  declaration, not a CType. `CSchemaTypeDefinition` is clearer, but its class
  registration currently explicitly publishes `lo6rs::schema::CSchemaType`.
  Choose whether to retain that logical identity for useful qualification or
  migrate the provisional schema explicitly; don't accidentally alter it as a
  side effect of a C++ rename.
- `CType`'s public interface mixes mandatory value/lifetime operations with
  numeric, enum, sequence, association, object, resource, fallback and physical
  layout capabilities. Its `capabilityTable()` already organizes optional
  operations. Review a task-oriented public declaration and clear unsupported
  operation behavior before considering extra public subclasses/facades.

Qualification: semantic type equality, type-capability lookup, portable schema
export/import, numeric constraints, runtime values, descriptor self-reflection,
and editor/scripting tests. Distinguish persistent logical class names from
C++ interface names. An intentional serialized-format change needs its own
migration/qualification rationale, not an accidental type-name side effect.

## 5. Collection, resource, editor and scripting contracts

`CVirtualList` and `CVirtualMap` have different identity semantics and should
not be forced into one artificial interface. Review common naming for borrowed
addresses versus owned snapshots and replacement/structural edit capabilities.
`CVirtualList::editable()` describes replacement, not insertion/erasure;
map edits are required on mutable `CVirtualMap` and unavailable on const views. A
read-only resource view is not an unloaded resource's retaining handle. Keep
those contracts explicit. Continue into the property editor's semantic versus
interaction descriptor and the engine-neutral scripting/native invocation
boundary. Review actual usage before removing APIs; prioritize discoverability,
consistent validation and ownership over reducing the method count.

## Suggested order

1. Finish the options/execution split (bounded increments and regression tests).
2. Improve prepared-plan and mode vocabulary together; remove any superseded
   source spellings instead of adding aliases.
3. Isolate remaining unreleased counted Text and name-domain qualification
   through reusable mechanisms; do not discard useful regression evidence.
4. Perform the descriptor naming and capability-interface audit, then the
   collection/resource/editor/scripting audit. Regenerate the pinned reference
   and qualify a fresh installation before declaring the review complete.
