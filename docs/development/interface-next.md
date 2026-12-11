# Next interface refactoring priorities

Review of `efebf505` and the pre-alpha cleanup, December 11, 2026. This
is a source-grounded worklist, not a new feature roadmap. The governing
[pre-alpha policy](pre-alpha-policy.md) permits deliberate source breaks;
[the review plan](documentation-review.md) remains active. Do not add a second
set of forwarding APIs for these proposed changes.

## 1. Separate application options from active serialization execution

`include/lo6rs/formats/context.hpp` currently contains 550 lines and 51 public
data declarations in `CContext`. Size alone is not the problem. The same object
has several owners and lifetimes:

| Responsibility | Actual fields or operations | Proposed disposition |
|---|---|---|
| Caller limits | `m_maxString`, `m_maxCollection`, `m_maxDepth`, `m_maxGraphBytes`, `m_maxBlobBytes` | One limits value; default values unchanged. |
| Semantic policy and knowledge | `m_profiles`, `m_pAssetContext`, unknown field/class/fallback policies, allow/promote/mismatch callbacks | Application options; explicit asset or standalone policy, not two silently competing sources. |
| Caller-supplied reference services | `bind`, `m_objectIds`, `m_objects`, `m_constObjects`, discovery/resolution hooks | Explicit external identity bindings/services, separate from document-owned traversal. |
| Physical plan selection | `m_pTextClassBodies`, `m_pBinaryInlineBodies`, `m_objectIdentity` | Prepared plan or explicit operation options, with current eligibility validation. |
| Trusted custom-format data | `m_formatState`, `m_prepareAssetRead` | Explicit extension environment; keep the intentional copy/shared-handle contract. |
| Current execution | `m_field`, `m_writeObjectEdge`, `m_readObjectEdge`, `m_readObjectValue`, observers, stream/Binary sessions, active asset/supplementary/record-tree state | Library-owned operation scope; expose read-only task-specific access to custom codecs, not public setters for internal state. |

The most compelling evidence is `nestedDocumentInheritingKnowledge()`: it must
copy the context and then explicitly clear the identity maps, callbacks,
physical services, field state and multiple active scopes. Forgetting a newly
introduced field can leak an outer document's identity or session into an
independently encoded child. `nestedDocumentIsolated()` also has to reject an
already-active context masquerading as caller options.

**Recommended boundary:** a small `CSerializationOptions` value for document
entry points, composed of limits, authority/knowledge and external services;
`CContext` remains the operation-scoped view passed to native codecs and trusted
extension callbacks. Internally own active state in appropriately scoped session
objects. Do not expose options as mutable internal transaction state or copy all
active state into a shared global object. A nested value inherits applicable
services and decrements its own remaining depth; an independent document
explicitly inherits knowledge (including the outer asset read transaction when
selected) or supplies its own knowledge, never the outer physical session.

Illustrative **proposed** caller usage (not a current API):

```cpp
CSerializationOptions options;
options.limits().m_maxDepth = 64;
options.setAssetContext(asset_ptr);
plan.readObject(input, byte_count, destination, options);
```

Choose the final names and value/borrowed ownership in the implementation;
do not add a builder class simply to hide all setters. Ordinary defaults should
still require no options. Breaking aggregate initialization is acceptable now
if it makes the boundary real. Migrate all callers and require old direct field
access to fail at compile time. Do not maintain both old and new entry points.

Qualification: use `tests/context_contract.cpp` (field location, nested copies,
independent document policies, limits, outer asset rollback), `tests/asset_context.cpp`,
`tests/supplementary_metadata.cpp`, `tests/owned_record_values.cpp`,
`tests/binary_inline_bodies.cpp` and `tests/resource_identity.cpp`. Add explicit
root and nested negative tests for scope expiration and cross-document leakage.
Make this a staged refactor; the execution object crosses the codec ABI and
trusted extension callbacks, so a bulk member rename alone is not the solution.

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
| `formats/context.hpp`, `resources/index_codec.hpp`, `binary/{session,document_transport,recovery}.hpp` | `m_bLegacyResourceNameDomain` is a pre-canonical-name special case, also represented in Binary flags/evidence. `tests/resource_identity.cpp` exercises the explicit migration. | Determine whether the existing paired resource-name hooks and contextual mappings can express the old name domain; retain an independent fixture if useful, and remove the historical boolean/flag when equivalent generic qualification exists. Do not silently reinterpret references. |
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
`CVirtualMap::editable()` currently covers `set`, `erase` and `rename`. A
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
