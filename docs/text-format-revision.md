# Merge-friendly serialization and ALife migration plan

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](development/coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

**Status:** default-format migration checkpoint, 2026-11-27. [Design §7](design-decisions-2026-11-25.md#merge-friendly-default-text-and-polymorphic-persistence-2026-11-27) remains normative. `CText` now uses the revised count-free tree/inline graph grammar; `MergeText` is a source alias for the same type and format identity (`text`). The distinct `CLegacyText` (`legacy-text`) can be configured explicitly for counted files; it is not part of the ordinary default tuple. ALife uses Text for all six normal assets, and LegacyText for explicit migration. Full regression qualification is still required.

## Goals and boundaries

The first acceptance consumer is [ALife](../examples/alife/README.md). LO6RS,
not ALife, must discover, serialize and reconstruct reflected polymorphic
objects. The application supplies class declarations, semantic types,
resources, authorization, gameplay validation and explicit historical schema
conversions. No class-name switch, generic discriminator record, manual graph
walk or hand-written text parser should be needed for ordinary level/save I/O.
The built-in formats remain useful defaults; their structural conventions are
not compulsory for consumer formats. No external compatibility is implied.
The JavaScript-free configuration remains first-class.

## Implemented grammar (examples omit other required properties)

A level is a genuine tree of terrain objects. Each object declares its class;
there are no graph pseudo-addresses, element counts or artificial terrain kinds.
For brevity the examples omit other required level/game settings.

```text
"ALife level" {
    "Title" = "Meadow";
    "Terrain" = [
        "Wall" {
            "X" = 0;
            "Y" = 0;
            "Wall type" = "stone";
            "Current HP" = 100;
        };
        "Food patch" {
            "X" = 4;
            "Y" = 7;
            "Nutrition" = 6;
        };
    ];
}
```

In graph mode the first encounter emits the definition at its actual property
or collection position, including both the class and the pseudo-address. Later
encounters emit a typed reference, not another body. The default address32 spelling is a
bare class/address pair for a reference and a following body for a definition:

```text
"ALife save" 0x00001000 {
    "Level" = "ALife level" 0x00002000 {
        "Terrain" = [
            "Wall" 0x00003000 {
                "X" = 0;
                "Y" = 0;
                "Wall type" = "stone";
                "Current HP" = 100;
            };
        ];
    };
    "Landmark" = "Wall" 0x00003000;
    "Generation" = 400;
}
```

The `Landmark` must resolve to the actual wall inside `Terrain`, including its
shared control block where applicable. Definition placement follows first
encounter in deterministic traversal, not a separately emitted object table.
The implemented syntax uses four spaces per level, semicolons after fields and list elements (including object bodies), an empty quoted class name for a null tree pointer, and `null` for a null graph pointer. A class/address pair followed by a body is a definition; otherwise it is a reference. No version marker is currently emitted. Use the canonical nonlocalized human name in Text;
consumer formats may map the same logical name differently.

## Tree merging and graph identity

Tree files are intended for version control, hand editing and ordinary line-based
three-way text merges. Named classes, count-free collections and deterministic
indentation localize changes. Preserve declared order for order-sensitive
collections; never sort a list merely to make diffs nicer. Tree mode rejects
identity-sharing or cycles it cannot represent faithfully, or requires an
explicit copy/value policy; no silent identity loss.

Graph/DAG files are reconstruction snapshots. They are readable, but ordinary
line-based merging is not a requirement. A normal address32 graph write derives
its identities from the live `CObject` addresses **at write time**. On a 32-bit
host the address is the candidate; on a wider host the default eight-digit
encoding folds the halves with XOR and probes for a nonzero unused token. The
assignment table lasts only for the write. Repeated references within that
write reuse the token. Read-time tokens are lookup keys, never pointers to
reinterpret or dereference. After reconstruction, a normal save generates new
tokens from the current objects; a no-op save may differ throughout the file.
A deleted object's address may be reused in another document. Do not maintain
weak identity histories, persist source IDs as object metadata, or reserve
retired IDs across saves. Compare canonical sequential exports or reconstructed
state when testing deterministic simulation, rather than address-derived bytes.
Address-derived tokens disclose address information; sequential encoding is
available when this is undesirable. Custom encodings remain independent.

Explicit lossless recovery is the exception: opaque serialized fields can
contain references to input tokens, possibly to otherwise unreachable nodes.
Retain the owning `CObjectGraph` and export it using its original identity
context. Do not renumber bytes that cannot be interpreted safely. This is an
explicit preservation operation, not an ordinary save or a guarantee of
mergeability. Readers still reject duplicate definitions, inconsistent class
labels, unresolved references and incompatible types; well-formed forward
references remain supported. Weak/raw references must not acquire permanent
ownership as a side effect of first encounter. Define and test external/expired
reference handling and graph lifetime independently of traversal order.

The original Maze level and generation-400 save are now frozen under
[`tests/fixtures/alife-legacy`](../tests/fixtures/alife-legacy/README.md),
with provenance and byte checksums. The explicit `migrate-legacy-level` and `migrate-legacy-save` commands now convert these inputs; the ALife tree acceptance test compares the level bytes, canonical save state and original-level extraction.

## TDD acceptance sequence

Each implementation step begins with independent expected output and/or a
hand-authored input. Characterization tests for already-correct behavior (such
as named Text enum values) should be green without forcing a fake failure.
Keep failures attributable to the new contract, test rejection and rollback,
and do not remove coverage solely because a previous encoding is retired.

| Stage | Red-test / acceptance checkpoint |
|---|---|
| 1. Establish legacy baseline | The representative old level and matching save are frozen (with provenance/checksums). Before modifying codecs, characterize named resource references and enum behavior, actual terrain classes and graph aliases. |
| 2. Readable Text framing | Count-free sequences, balanced multiline blocks, depth-aware indentation, empty and nested collections, escaping and truncation, depth/cardinality limits. Test line-local insertion/deletion and independent edits merged into a valid file without count changes. Extend consumer hooks rather than embedding Text grammar in reflection. |
| 3. Polymorphic tree I/O | LO6RS constructs the named root and heterogeneous derived children, including runtime-defined classes and a trusted late loader. Verify defaults, class authorization, wrong base, unknown classes/properties, independent round trips and failure cleanup. Define explicit tree ownership/copy contracts; no address IDs. |
| 4. First-encounter graph I/O | Independent fixtures with inline typed definitions and class/address references; eight-digit hex, nulls, shared/raw/weak edges, cycles, first encounter through an alias, typed forward reference, duplicate/conflicting definitions, bounded staging and rollback. Verify that normal writes derive IDs from live addresses and that a second write after loading does the same. Compare semantic state, not graph bytes; reserve original-ID replay for explicit recovery. Reuse discovery, class-wide inference and construction; no application graph walker. |
| 5. Name-based enum persistence | Same named value after reordering/reassigning native codes across independent writer/reader schemas; validate ordinary enums, integral-backed enums, nested/collection and runtime properties and packed semantic fields. Names remain canonical regardless of locale. Reject invalid names and unrecognized codes; test legacy mapping explicitly. Default persistent binary formats must not dump native enum codes as identity. |
| 6. Unknown recovery on new grammar | Capture complete nested spans including class/address headers and references, preserve original unmodified bytes and IDs, infer native base class-wide and types across samples, promote/edit/undo, restore authoritative definitions. Reject unsafe relocation or malformed framing. Repeat equivalent cases in independent consumer formats; keep default and custom format capabilities separate. |
| 7. ALife migration and integrated acceptance | Isolate old parser/format/profile and historical `TerrainSpec` translation in explicit migration support. Switch the live reflected baseline to actual polymorphic terrain; generate all three normal levels and all three generation-400 saves in revised formats, compare semantic state to old fixtures, verify exact alias identity, independent catalog order, extraction of original level, resource retention and 400+100 vs 500 replay. Run engine-free and optional JS acceptance, including runtime class withholding/recovery. |

Stages 2–6 can share implementation infrastructure or be interleaved (e.g.,
name persistence may land early). Integrate a minimal ALife case as soon as the
new tree writer/reader work; switch all normal assets only when the graph,
recovery and migration paths are usable. No permanent dual-format ALife mode is
required. Use explicit legacy selection or migration tooling; avoid ambiguous
auto-detection and old-format output as a normal feature. Legacy fixtures are
read-only inputs; migrated files are written only in the new format. Any
historical schema interpretation belongs to the application-provided migration
adapter, not generic core serialization. If the packed old numeric encoding
cannot be decoded from the current enum declaration, the legacy adapter must
supply the old vocabulary, not infer it from current numeric values.

## Completion and deliberate non-goals

The change is complete when all normal ALife assets use the new representation,
ordinary loading and saving are library-driven, previous replay/retention/
recovery assertions still pass, and the small isolated legacy fixture set
proves migration. Run full engine-free regressions and optional adapters where
available; document actual verification and intentional encoding changes.
Do not claim support for historical external files, guarantee conflict-free
merges, require every custom format to use this grammar, or maintain all
experimental LO6RS encodings indefinitely. Exact grammar/API decisions,
new-token allocation policy, tree ownership representation and format version
selection remain TDD-driven; they are not excuses to relax the requirements.

## Implementation API and remaining boundaries

The ordinary tuple already includes `CText`; configure `CLegacyText` only when needed (see `tests/build_contracts/merge_text_config.hpp`). Do not include both `CText` and its alias `MergeText` in one tuple. Include `lo6rs/tree.hpp` or the umbrella header. `write_tree`/`read_tree_strict` and explicit `read_tree_permissive` support `CText`, `CBinary` and `CWire`; the root and owning shared children are constructed by name from the registered descriptors, including a trusted on-demand loader. Embedded value objects carry class headers; their native class must match exactly. Tree mode rejects repeated identity, cycles and non-null raw/weak references. Explicit preserve mode can recover unresolved owning classes in ordinary named-field tree formats with a compatible native base or trusted hint; tree population inference/promotion shares the graph implementation; capable named-field tree formats now perform whole-tree native-base discovery before reconstruction, and selected embedded values contribute to the population. Use a graph for aliases.

`write_graph`/`read_graph` with `CText` use an inline structural framing contract. First encounter, even through a weak/raw reference, defines the independently addressable node. Embedded native values carry class names but no independent ID; aliases to such values are unsupported. A bounded structural scan stages node records, validates class/ID consistency and resolves definitions before ordinary construction, class-wide inference and binding. Both the old counted and new inline graph paths use the core reconstruction machinery. Normal root-only graph writes allocate tokens afresh. Use the owning `CObjectGraph` overload explicitly when the original identity context (including nodes reachable only through opaque references) must be retained. ALife uses address32 for normal saves and a separate sequential-ID canonical export for semantic comparison. The application drops graph-wide ownership once ordinary reconstruction is complete and keeps no old identity history.

Canonical generated graphs with unknown classes/properties can be re-exported byte-for-byte in the tested cases, including a first definition inside an opaque field. Arbitrary whitespace of known headers/fields is normalized; preserved raw opaque values are not a guarantee of exact whole-document reproduction after arbitrary hand editing. The inline scanner recognizes the reserved quoted-class/hex-address syntax; custom formats can supply their own framing hooks. Binary/Wire still use counted graph envelopes. Semantic enum names are persisted in Binary/Wire, including named packed fields; raw native enum codecs without a semantic vocabulary cannot infer names. Consumer formats can explicitly opt out to supply their own historical mapping. These are intentional encoding changes, not universal compatibility promises.

Remaining: complete migration regression qualification, broader recovery outside structurally scan-capable named-field formats (whole-tree base narrowing, embedded population inference and instance-level inferred reflection are implemented), broaden independent custom structural framing tests, and expand tree-merge, allocation-failure and cross-process schema-change coverage. See [testing](testing.md) and [verification history](verification-history.md) for executed tests rather than treating the full acceptance inventory as already complete.
