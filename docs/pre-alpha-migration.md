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
