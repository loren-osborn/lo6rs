# Pre-alpha migration: December 11, 2026

Starting revision: `efebf505`. These are intentional source breaks, not changes
in mode IDs, class identities, selected representation, or persisted bytes.
Recompile the application and all translation units against a fresh header
installation. Do not mix old and new headers or leave the removed header in an
incrementally updated installation.

## Replace obsolete spellings

| Old source | New source |
|---|---|
| `registerClassMode(mode, layout)` | `registerClassLayout(mode, layout)` |
| `registerClassMode(mode, cls, config)` | `registerClassDocument(mode, cls, config)` |
| `registerClassMode(mode, cls)` | `registerOrdinaryClassMode(mode, cls)` |
| `replaceClassMode(mode, layout)` | `replaceClassLayout(mode, layout)` |
| `replaceClassMode(mode, cls, config)` | `replaceClassDocument(mode, cls, config)` |
| `CCompiledDocumentFormat` | `CPreparedSerializationPlan` (same constructors, in `lo6rs/configured_stream.hpp`) |
| `MergeText` | `CText` (same format type and `text` identity) |
| `BinaryStringRole` | `StreamStringRole` (same enumerators) |

All eight old spellings are absent, not deprecated forwarding APIs. No
argument changes are required. `removeClassMode`, `CSerializationRegistry::Plan`,
`DefaultSerializationTypes`, `directOnly()` and `inlineLayout()` retain their
contracts. `replaceOrdinaryClassMode` explicitly refreshes a class's ordinary
mode snapshot. See [named serialization](named-serialization.md).

## Historical geometry adapters

`<lo6rs/legacy_geometry.hpp>` is no longer installed. The same example-owned
implementation lives in
[`examples/support/lo6rs_example/legacy_geometry.hpp`](../examples/support/lo6rs_example/legacy_geometry.hpp).
ALife and the historical-format tests add `examples/support` to their private
include paths and use `<lo6rs_example/legacy_geometry.hpp>`. An external consumer
can vendor or replace that helper; prefer the generic `CSerializedField::adapt`,
independent field/interaction descriptors and structural record layouts. The
[historical geometry guide](legacy-geometry.md) demonstrates a complete public
API example without the helper. A consumer that never included the removed
header need not change anything for this move.

The useful old geometry fixtures remain independent qualification cases. No
automatic historical format selection or new default format is introduced.
This is not a promise to support every unreleased format in the core forever.
See the [governing pre-alpha policy](development/pre-alpha-policy.md).

## Context and options

Starting from `e443e3cc`, use `CSerializationOptions` for reusable caller
configuration. A codec/callback parameter remains `const CContext&`. Existing
serialization calls accept options directly. The old public context fields
and aggregate initialization are intentionally gone.

| Old code | New code |
|---|---|
| `CContext options;` (root configuration) | `CSerializationOptions options;` |
| `c.m_maxDepth`, `c.m_maxString`, `c.m_maxCollection`, `c.m_maxGraphBytes`, `c.m_maxBlobBytes` | `c.limits().m_maxDepth` and corresponding members |
| `c.m_unknownFields`, `c.m_allowGraphClass`, recovery/mismatch callbacks | `c.policy().m_unknownFields`, `c.policy().m_allowGraphClass`, corresponding policy members |
| `c.m_pAssetContext = asset_ptr` | `options.setAssetContext(asset_ptr)` or `c.knowledge().m_pAssetContext = asset_ptr` |
| `c.m_profiles` | `c.knowledge().m_profiles` (prefer `select` for selection) |
| `c.m_objects`, `c.m_constObjects`, `c.m_objectIds`, caller resolution hooks | `c.bindings()` members (prefer `bind` for adding an identity) |
| `c.m_formatState` | `c.formatState()` |
| `c.m_objectIdentity` | `c.identityEncoding()` |
| `c.m_field` | `c.field()` for reading; `atField` for nested field location |
| `c.nestedDocumentIsolated(otherContext)` | Supply separate `CSerializationOptions`, or explicitly choose `nestedDocumentInheritingKnowledge()` |

Do not migrate application code that set internal traversal/session/dispatch
fields to the library's `detail` bridge. Use prepared plans or public
component hooks. The asset-read scope cannot borrow a temporary context.
See the [options guide](serialization-options.md) for a compiled example and
lifetime rules. Rebuild all translation units; no compatibility alias or
alternate old-field interface is supplied.
