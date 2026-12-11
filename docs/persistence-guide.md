# Choose a persistence strategy

Start here when you want to save a reflected object, load an older document,
or define a new physical representation. You do not need to implement a codec
or register a custom mode just to save your own objects. The [Door quick start](quickstart.md#start-with-a-native-object)
shows an ordinary reflected round trip and validated editing.

## 1. Decide what the reader must reconstruct

| Need | Start with | What keeps the result alive |
|---|---|---|
| Populate an instance you already own | `write_object` / `read_object_strict` | Your application owns the destination. |
| Reconstruct an owning hierarchy with no repeated identities | `write_tree` / `read_tree_strict` | Returned shared root and its owning descendants. |
| Preserve aliases, cycles or raw/weak relationships | `write_graph` / `read_graph_strict` | Keep the returned `CObjectGraph` alive, particularly for borrowed or weak-only targets. |
| Read an application-defined fixed-layout record | `CStreamRecordLayout<T>` or `CReflectedRecordLayout` | Native staged result or caller-owned reflected destination; explicit owning bodies construct private children. |

The first three operations use ordinary reflection; choose strict reads for
normal loading. An owning tree does not allow aliases or cycles, even if a
class can contain another instance of itself. A graph preserves identity, but
LO6RS does not garbage-collect arbitrary C++ shared-pointer cycles. See
[document operations](serialization.md#choose-a-document-operation) and
[object lifetime](serialization.md#object-lifetime-after-reconstruction).

## 2. Decide how the bytes are encoded

Topology and representation are independent choices. Pick the same physical
plan on both sides of the operation.

| Need | Use |
|---|---|
| Readable native text | `format<CText>()` (not JSON) |
| Packed native scalar/field order | `format<CBinary>()` |
| Compact native integer encoding | `format<CWire>()` (not a replication protocol) |
| Reusable prepared document with configured framing | `default_stream_text()`, `default_stream_binary()`, `default_stream_wire()` or a prepared `CDocumentConfiguration` |
| Independent field order, markers, counts, mixed codecs | Ordered structural record layout |

**Binary naming matters:** `format<CBinary>()` is the packed native format;
`default_stream_binary()` is the compiled dictionary-based document profile.
The default named `BINARY` mode starts with the latter, but a particular class
can select a different body. A mode name alone does not prove the file uses
that representation. The old counted Text grammar is explicitly selected as
`CLegacyText` where configured, not auto-detected.

For exact default profiles see [stream formats](stream-formats.md#default-document-profiles)
and [composed Binary](configured-binary.md). To implement an ordered body,
start with the [complete native record](record-layouts.md#a-complete-record-example),
then [reflected property binding](record-layouts.md#bind-an-ordered-layout-to-reflected-properties).

## 3. Decide who selects the representation

For a known physical plan, pass it directly to the document or layout API.
For an application request such as a mode enum, use `CSerializationRegistry`
and the named `CObject::serialize` / `deserialize` methods. An exact-class
application override wins over the class virtual selector. A prepared plan is
a snapshot, not a live lookup at every field.

Named deserialization operates on an existing object with a caller-supplied
byte extent. For new-root tree or graph reconstruction, the application must
establish the reader's plan before reading; it cannot call a virtual method
on an object that does not exist yet. Structural plans may be direct-only.
Explicit nested structural bindings and opt-in nested selection for supported
native Text and bounded Binary/Wire document profiles exist; arbitrary nested
policy dispatch is not implied. See [named modes](named-serialization.md),
particularly [policy and physical boundaries](named-serialization.md#policy-and-physical-boundaries).

## 4. Decide whether the semantic definition differs

A different physical encoding of the same class is a layout or format change.
A different class's effective property list, names, mappings or editor
presentation is a semantic compatibility decision. These need not change
together.

Use an [asset context](asset-contexts.md) when selecting a historical class
shim or independent resource catalog. The selected shim is the exclusive
effective description of that class in that context; neither the serializer
nor a contextual editor should fall back to native-only properties. The
application chooses that context. Strict reading and explicitly authorized
permissive recovery have different purposes; a mismatch does not itself
authorize mode escalation. See [unknown recovery](unknown-recovery.md#decide-what-kind-of-historical-information-you-have).

## 5. Check reader knowledge and information preservation

| Question | What to check |
|---|---|
| Can a fixed body preserve dynamic properties or retained unknown fields? | Query the selected body's `metadataCoverage()` and observe its preservation checks. Unsupported metadata must reject; there is no implicit fallback. |
| Does the reader already know the type tags, schema or dictionaries? | Establish the same vocabulary and the required external evidence. A hash verifies supplied knowledge; it does not supply or authorize the missing definition. |
| Does the file contain a portable declaration? | A [physical profile](physical-profile-guide.md) stores approved component identities and parameters, not arbitrary C++ callbacks. A [runtime schema](schema-definitions.md) describes semantic classes separately. |
| What happens on malformed input? | Use the operation's documented bounds and transaction contract. A failed read may consume input; a failed low-level streaming write may leave partial bytes. Object rollback is not general rollback of external callback side effects. |

See [object metadata preservation](record-layouts.md#object-metadata-preservation),
[reader knowledge](configured-binary.md#what-does-the-reader-need-to-know) and
[validation and execution](record-layouts.md#validation-and-execution-contract).

## Configure the operation

Defaults need no options. To set limits, authorize classes or attach an asset
environment, use [CSerializationOptions](serialization-options.md). The selected
plan determines physical representation; options do not implicitly select a
different plan after failure. Custom codecs receive a synchronous `CContext`,
not the reusable caller options.

## Common next steps

- **Just save game state:** use the native object/tree/graph operations; choose
  a compiled document profile if you need configured dictionaries/framing.
- **Change how a color or point is written:** follow the compiled
  [reflected color example](semantic-types.md#reflected-color-and-application-defined-representations).
- **Read an externally specified binary layout:** follow [advanced programming workflows](advanced-workflows.md) to define the
  field order and codecs, validate independent golden bytes, bind reflected
  fields and choose any needed compatibility context.
- **Edit a historical asset:** select the contextual class definition first,
  then use the matching [editor context](editor-scripting.md#editing-through-a-game-specific-compatibility-context).

For an implementation inventory rather than usage guidance, use the
[API reference map](reference.md). For open requirements and qualification
scope see [current status](status.md); a roadmap entry is not an implemented
or fully qualified feature.
