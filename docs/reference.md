# API reference and generation

Use this guide when you need declaration signatures, template parameters,
macro contracts, documentation comments or source locations. The handwritten
[usage guides](index.md) and [source layout](development/source-layout.md)
explain how the mechanisms fit together; generated documentation supplements
rather than replaces them.

For the current source migration, see [pre-alpha migration](pre-alpha-migration.md).
The generated reference predates the latest interface cleanup; use the
handwritten guide and headers until the pinned regeneration is qualified.

## Contents

- [Source-linked API contracts](#source-linked-api-contracts)
- [GitHub-readable Markdown](#github-readable-markdown)
- [Regenerate and review](#regenerate-and-review)
- [Local HTML](#local-html)
- [Coverage and limitations](#coverage-and-limitations)

## Source-linked API contracts

The following maintained index is usable directly on GitHub even when Doxygen
is unavailable. Each row links to the declaration that owns the contract and
its longer usage guide. It is a curated reference, not generated Doxygen
output or a promise of stable pre-release API. The source remains authoritative.

| Contract | Authoritative declaration | Use and restrictions |
|---|---|---|
| `CObject`, `CObjectView` | [Object identity](../include/lo6rs/reflection/object.hpp), [borrowed view](../include/lo6rs/reflection/object_view.hpp) | Native member storage and lifetime token; views do not keep the object alive or provide synchronization. |
| `CClassInfo`, registration | [Class builder](../include/lo6rs/reflection/class_info.hpp), [registry](../include/lo6rs/reflection/registry.hpp) | Parent first, stable address, validated publication, exact factory result. No unloading or post-publication mutation. |
| Class and bridge macros | [Macros](../include/lo6rs/reflection/macros.hpp), [bridge contracts](../include/lo6rs/reflection/bridge_contract.hpp) | Place declaration in the native class; define once in a TU. Expose inherited virtual signatures in a header when needed. [Example](runtime-classes.md#generated-native-bridges). |
| `CType`, `CNativeTypeBase<T>`, `CNativeType<T>` | [Descriptor](../include/lo6rs/reflection/type.hpp), [native binding](../include/lo6rs/reflection/native_type.hpp) | Semantic values, boxed snapshots, native lifetime, paired codecs; optional capabilities must be honored. [Types](semantic-types.md). |
| `CProperty`, `CMethod`, `CParameter` | [Property](../include/lo6rs/reflection/property.hpp), [method](../include/lo6rs/reflection/method.hpp), [parameters](../include/lo6rs/reflection/method_parameters.hpp) | Reflected access on compatible live native objects, checked invocation, managed setters and defaults. |
| `CFallbackValue`, `CFallbackStorage` | [Fallback value](../include/lo6rs/fallback_value.hpp) | Four canonical storage alternatives for promoted fields, with exact original CType and wire evidence. [Guide](fallback-values.md). |
| `CRuntimeValue`, `CRuntimeDefinedClass` | [Owned value](../include/lo6rs/runtime_value.hpp), [runtime class facade](../include/lo6rs/runtime_class.hpp) | Independent descriptor-backed storage and authoritative runtime definitions; native bridge ABI remains compiled. [Runtime guide](runtime-classes.md). |
| `CMetadataSchema`, `metadata::CSnapshot` | [Provider contract](../include/lo6rs/metadata_contract.hpp), [inspection](../include/lo6rs/metadata.hpp) | One linked schema provider, immutable definitions, read-only projection; metadata is not automatically serialized. |
| Allocation | [Provider and adapters](../include/lo6rs/memory.hpp) | Exactly one program-wide implementation; provider lifetime spans native startup and teardown. [Memory](memory.md). |
| `CSerializationOptions`, `CContext`, `CFormat` | [Caller options](../include/lo6rs/formats/options.hpp), [operation context](../include/lo6rs/formats/context.hpp), [physical hooks](../include/lo6rs/formats/descriptor.hpp) | [Limits, policy and semantic knowledge](serialization-options.md); private execution state, bounded recursion, synchronous borrowed hooks. |
| Native `CCodec<T,F>` / inventory | [Format facade](../include/lo6rs/formats.hpp), [registry](../include/lo6rs/formats/registry.hpp) | Compile-time inventory must be consistent across consuming TUs. [Custom formats](serialization.md#adding-a-format). |
| Compiled profiles | [Common document API](../include/lo6rs/configured_stream.hpp), [Text/Wire execution](../include/lo6rs/stream/document.hpp), [Binary configuration](../include/lo6rs/binary/configuration.hpp), [Binary document](../include/lo6rs/binary/document.hpp) | Reusable validated profiles; document-local session, physical representation and bounds independent of reflected traversal. |
| Reader knowledge | [Knowledge facts and analysis](../include/lo6rs/stream/knowledge.hpp), [Binary document API](../include/lo6rs/binary/document.hpp) | Static prerequisites and evidence, not actual reading or digest verification. [Example](configured-binary.md#what-does-the-reader-need-to-know). |
| Named modes and class policy | [Registry](../include/lo6rs/serialization/modes.hpp), [object hook](../include/lo6rs/reflection/object_base.hpp) | Application request IDs select immutable prepared plans through an exact-class application override or virtual root/direct-object policy. Explicit `registerClassLayout`, `registerClassDocument` and `registerOrdinaryClassMode` distinguish the choices; [complete example](named-serialization.md). Opt-in [native Text](named-serialization.md#opt-in-nested-text-document-bodies) and [bounded Binary/Wire embedded selection](named-serialization.md#opt-in-bounded-binary-and-wire-embedded-bodies) preserve ordinary document class and identity framing within their supported profiles. |
| Packed records | [Bounded bits](../include/lo6rs/stream/bounded_bits.hpp), [bit record values](../include/lo6rs/stream/bit_record_values.hpp), [EOF records](../include/lo6rs/stream/record_stream.hpp) | Opt-in fixed/compact ranges, mixed groups, frozen variants, independent record streams; [programming guide](packed-records.md). |
| Stream components | [Component facade](../include/lo6rs/stream_components.hpp), [field framing](../include/lo6rs/stream/fields.hpp), [section plan](../include/lo6rs/stream/sections.hpp) | Representation, boundary and dependency validation. [Composition](stream-formats.md#component-vocabulary). |
| Ordered structural layouts | [Value composition](../include/lo6rs/stream/record_values.hpp), [recursive references](../include/lo6rs/stream/recursive_record_values.hpp), [bulk bytes](../include/lo6rs/stream/record_blob.hpp), [native layout](../include/lo6rs/stream/record_layout.hpp), [typed locals](../include/lo6rs/stream/record_locals.hpp), [reflected layout](../include/lo6rs/serialization/record_layout.hpp) | Trusted executable field plans, independent physical value representations and bounded native record I/O; `forClass<T>()` and `forContextualClass<T>()` start direct reflected value binding, explicit inline and shared-owning tree bodies, metadata and complete-record checks. [Usage and limits](record-layouts.md). |
| Private owning and polymorphic bodies | [Binary alternatives](../include/lo6rs/serialization/binary_object_values.hpp), [recursive definition set](../include/lo6rs/stream/recursive_record_values.hpp), [replacement preflight](../include/lo6rs/serialization/record_ownership.hpp) | Exact approved class factories, private tree ownership, repeated identity rejection; [storage choices](advanced-workflows.md#3-choose-nested-storage-ownership-and-identity-independently). |
| External schema and supplementary data | [Scoped external selector](../include/lo6rs/serialization/external_record_schema.hpp), [supplementary inventory](../include/lo6rs/serialization/supplementary_metadata.hpp), [asset read transaction](../include/lo6rs/serialization/asset_context.hpp) | Explicit trusted provider/evidence, separately bounded carrier and staged context changes; [knowledge and rollback](advanced-workflows.md#5-establish-knowledge-and-preservation-before-reading-or-writing). |
| Transformed physical frames | [Byte transform pipeline](../include/lo6rs/stream/byte_transforms.hpp), [typed framed values](../include/lo6rs/stream/record_values.hpp) | Independently bounded representations, reverse decoding, optional adapters; [core-only complete example](byte-transforms.md#a-complete-composition). |
| Object metadata coverage | [Coverage contract](../include/lo6rs/serialization/metadata_coverage.hpp) | Query prepared object-body capabilities; reject dynamic or retained information unsupported by fixed bindings. [Usage and limits](record-layouts.md#object-metadata-preservation). |
| Optional Text dynamic extension | [Extension component](../include/lo6rs/serialization/text_dynamic_extension.hpp) | Composes typed dynamic fields after an explicitly delimited primary Text body. [Grammar and scope](record-layouts.md#optional-text-dynamic-property-extension). |
| Named record slots | [Slot composition](../include/lo6rs/stream/record_named_slots.hpp), [reflected binding](../include/lo6rs/serialization/record_layout.hpp) | Ordered nullable positions with independent name/body codecs and explicit duplicate policy; [complete example](named-record-slots.md). |
| Structural Text object names | [Known class name](../include/lo6rs/serialization/text_class_name.hpp), [direct object envelopes](../include/lo6rs/serialization/text_object.hpp) | Optional matching identifiers for definite values and required canonical names for standalone factory dispatch; [compiled example](record-layouts.md#punctuation-delimited-text-bodies-and-object-identification). |
| `CColor` | [Color class and compatibility descriptor](../include/lo6rs/color.hpp) | Ordinary reflected channels and compact default class bodies; [alternate BGRA example](semantic-types.md#reflected-color-and-application-defined-representations). |
| `CPoint<T>`, `CLine<T>`, `CRectangle<T>` | [Point](../include/lo6rs/point.hpp), [compound geometry](../include/lo6rs/reflected_geometry.hpp) | Reflected coordinate pairs and point pairs with compact defaults; [registry-selected endpoints and compatibility binding](semantic-types.md#reflected-points-lines-and-rectangles). |
| Historical geometry qualification (example, not core API) | [Example-owned adapters](../examples/support/lo6rs_example/legacy_geometry.hpp) | Application-side use of explicit field projections and interaction views; [historical geometry fixtures and public API example](legacy-geometry.md). |
| `CPolygon<T>` | [Polygon class](../include/lo6rs/polygon.hpp) | Reflected positional point list with compact defaults and registry-selected vertex bodies. [Example](semantic-types.md#reflected-polygons). |
| `CVirtualMap`, `CMap<K,V>` | [Map facade](../include/lo6rs/maps.hpp), [common map contract](../include/lo6rs/maps/virtual_map.hpp), [storage](../include/lo6rs/maps/map.hpp), [descriptor](../include/lo6rs/maps/map_type.hpp) | Independent typed keys and mapped values, native associative codec/traversal reuse, generic editing. [Collections](collections.md#native-lo6rs-maps). |
| Direct-object I/O | [Read](../include/lo6rs/serialization/object_read.hpp), [write](../include/lo6rs/serialization/object_write.hpp) | Caller owns destination. Stage reflected values before assignment; rollback cannot undo arbitrary external native side effects. |
| Owning trees and forests | [Read](../include/lo6rs/tree/read.hpp), [write](../include/lo6rs/tree/write.hpp) | Reject aliases, cycles and non-owning relationships not representable in the tree contract. Bounded forest does not read past its extent. |
| Graphs | [Graph owner](../include/lo6rs/graph/object_graph.hpp), [read](../include/lo6rs/graph/read.hpp), [write](../include/lo6rs/graph/write.hpp) | Identity-preserving population ownership. Keep the graph or appropriate strong owners alive. [Lifetime](serialization.md#object-lifetime-after-reconstruction). |
| Portable runtime schemas | [Schema records and installation](../include/lo6rs/schema_definitions.hpp), [Text envelope](../include/lo6rs/text_runtime_schema.hpp) | Semantic declarations and authorized native base factories, not executable native metadata. [Complete example](schema-definitions.md#basic-workflow). |
| Binary class metadata | [Physical metadata codec](../include/lo6rs/binary/class_metadata_codec.hpp), [class dictionary](../include/lo6rs/binary/class_dictionary.hpp), [standalone storage](../include/lo6rs/binary/class_dictionary_storage.hpp) | Internal physical encoding is separate from class identity and reconciliation; layout evidence alone does not install classes. [Binary implementation map](configured-binary.md#implementation-map). |
| Unknown recovery | [Evidence definitions](../include/lo6rs/unknown_definitions.hpp), [instance property views](../include/lo6rs/property_view.hpp) | Opt-in, read-scoped evidence; candidate proof precedes promotion, unsupported physical provenance fails closed. [Recovery guide](unknown-recovery.md). |
| Lists and catalogs | [List facade](../include/lo6rs/lists.hpp), [common list contract](../include/lo6rs/lists/virtual_list.hpp), [positional lists](../include/lo6rs/lists/positional_list.hpp), [property descriptors](../include/lo6rs/lists/positional_type.hpp), [catalog facade](../include/lo6rs/catalogs.hpp), [retaining index](../include/lo6rs/resources/index.hpp), [borrow](../include/lo6rs/resources/borrow.hpp) | Ordinary positional storage or named stable entries, distinct residency and explicit purge for resources. [Collections](collections.md), [catalogs](catalogs.md). |
| File discovery | [Directory](../include/lo6rs/filesystem_catalog.hpp), [virtual filesystem](../include/lo6rs/virtual_filesystem.hpp), [PhysicsFS](../include/lo6rs/physfs.hpp) | Register lazy decoders; discovery does not preload assets. Optional SDK stays outside the core. |
| Editing | [Session facade](../include/lo6rs/editor/session.hpp), [session declaration](../include/lo6rs/editor/detail/session_declaration.hpp), [registry](../include/lo6rs/editor/registry.hpp) | Borrow live targets; optional undo retains values, not object ownership. [Editor guide](editor-scripting.md). |
| Scripting | [Engine-neutral session](../include/lo6rs/scripting/session.hpp), [declarations](../include/lo6rs/script_class_declarations.hpp) | Trusted synchronous native access and class definition publication. Engine handles remain adapter-specific. [Scripting guide](scripting.md). |
| Optional engines | [Duktape](../include/lo6rs/duktape.hpp), [Node/V8](../include/lo6rs/node.hpp), [Lua](../include/lo6rs/lua.hpp) | Adapter and supplied session lifetimes, checked retained callables, owning-thread use. |
| Localization | [Source keys and packs](../include/lo6rs/localization.hpp) | Context-qualified source strings, explicit selected pack lifetime and independent extraction scope. [Localization](localization.md). |

For a task-oriented path through the advanced entry points, use [advanced programming workflows](advanced-workflows.md).

For implementation dependencies, use the [contributor source layout](development/source-layout.md).
For executable use cases, use the [documentation index](index.md#choose-a-reading-path)
and [test inventory](testing.md#test-layers-and-where-to-add-cases).

## GitHub-readable Markdown

Doxygen supports Markdown in source comments, but it does not directly emit
Markdown API pages. Its XML output contains declaration and documentation data.
LO6RS converts that data into GitHub-flavored Markdown, using a small Python
standard-library tool in `tools/scripts/doxygen-markdown.py`. This avoids a
second documentation generator or a JavaScript package dependency.

Open the [checked-in API reference](api/README.md) in the ordinary GitHub file browser.
The index links to headers, classes, structures and namespaces. Pages include
Doxygen-extracted signatures, overloads, enum values, common documentation
markup, cross-references and repository-relative source links. Generated
pages are intended to be checked into Git; no GitHub Pages deployment or
external publication is necessary.

The owner generated and checked in the first full reference at `33082e4`
(496 compound pages and an index), after the converter was repaired to retain
repeated member/enum IDs reported by Doxygen 1.18.0. The subsequent closeout
review checked the existing pages and source links and corrected local rendering
issues. Regression fixtures exercise the converter without requiring Doxygen.
The final rendering adjustments were applied to the existing pages because the
original XML and Doxygen executable were unavailable for a fresh extraction.
The December 16 reference repair regenerates from the pinned Doxygen 1.18.0
XML and tests the real generated API, including macro-generated declarations.
The source-linked contracts above, [public header map](index.md#public-header-map)
and [contributor source layout](development/source-layout.md) remain authoritative
navigation aids.

## Regenerate and review

With Doxygen and Python 3 (3.8 or newer) installed, from the repository root:

```sh
make doxygen-markdown
# Or use a selected CMake build directory:
cmake --build build --target doxygen-markdown
```

This explicit developer command first removes and recreates the dedicated
`doxygen/` output directory in the selected build tree, then runs Doxygen and
writes the generated Markdown to `docs/api/`. Both `doxygen` and
`doxygen-markdown` perform the clean extraction on every invocation, including
for the embedded ILCPL project in its own build directory. This removes stale
HTML, XML and auxiliary files from earlier API revisions. The converter renders
the entire reference before replacing pages, removes obsolete generated pages
and refuses an output directory containing handwritten files or symlinks.
Failed Doxygen extraction does not run the converter or remove the previous
Markdown reference. Inspect and commit all generated additions, changes and
deletions with the corresponding API changes. Do not place handwritten guides
inside `docs/api/`.

To convert already available Doxygen XML, or preview into a separate directory:

```sh
python3 -B -S tools/scripts/doxygen-markdown.py \
  --xml build/doxygen/xml --output build/doxygen/markdown --source-root .
```

Generate directly into the eventual destination rather than moving generated
pages: relative source links are calculated from that destination. To check
freshness, run `make doxygen-markdown` in a clean checkout with the intended
Doxygen version, then inspect `git status --short -- docs/api` and
`git diff -- docs/api`. New untracked pages also need review. A different Doxygen
version may change extracted declarations even when the source is unchanged.
[CI](ci.md) regenerates with Doxygen 1.18.0 and runs
`python3 -B -S tools/scripts/check-reference.py` to reject any differences
from the committed reference, including newly generated or deleted pages.
The converter contract can be tested without Doxygen:

```sh
python3 -B -S tests/documentation/test_doxygen_markdown.py -v
ctest --test-dir build -R '^lo6rs_doxygen_markdown_tools$' --output-on-failure
```

## Compiler-dependent API availability

The primary reference models a C++20 compiler with exception support and
`LO6RS_ENABLE_EXCEPTIONS=1` so it can include opt-in throwing APIs as well as
result APIs. This is a documentation profile, **not** a change to the library's
default propagation policy or evidence that every native configuration builds.
The Doxyfile expands the real declaration macros instead of substituting
separate function signatures.

When adding or changing a conditionally declared function, type, or member,
place the appropriate Doxygen annotation on the declaration:

- `@exceptionsonly` for entries declared only with `LO6RS_HAS_EXCEPTIONS`.
- `@throwingoptin` for entries declared only with `LO6RS_ENABLE_EXCEPTIONS`
  (which also requires compiler exception support).

Neither annotation is appropriate for a declaration available in both modes
whose implementation alone changes. Use the narrower requirement, and remove
the annotation when a guard is removed. Doxygen can merge same-named constrained
specializations in a single compound page; distinguish their conditional
member declarations rather than claiming the entire merged API is unavailable.
Automatic inherited documentation is disabled: a conditional base declaration's
availability must not be copied to an unconditional override. Provide explicit
shared prose or links where needed.

The API check validates the extracted native macro members and source annotations.
With the pinned generator, also compare the two restricted XML-only profiles
(no opt-in propagation and no compiler exception support):

```sh
python3 -B -S tests/documentation/test_doxygen_api.py -v
python3 -B -S tools/scripts/check-doxygen-api.py \
  --source-root . --xml build/ninja-gcc-debug-err_as_val_only-rtti/doxygen/xml \
  --doxygen doxygen
```

Adjust the XML path to the selected build directory. This check is part of the
existing generated-reference CI job; it does not add C++ build matrix lanes.

## Local HTML

Doxygen still produces its full HTML and XML reference for local browsing:

```sh
make doxygen
# Open build/doxygen/html/index.html in a local browser.
```

Doxygen reads the project README and C/C++ headers, not the handwritten
guide tree or generated `docs/api` Markdown. README links to Markdown guides
use explicit repository URLs so Doxygen does not treat those destinations as
unregistered internal pages. These URLs point to the published `main` branch;
the local guide files remain available in the checkout. Doxygen warnings fail
the extraction before the Markdown converter runs.

Both documentation targets are optional and never participate in the normal
compile, install or engine-detection paths. Missing tools cause actionable
errors only when their corresponding generation target is requested. The
HTML and XML artifacts remain in the selected build tree and are not checked
in. The clean-rebuild guarantee applies to the CMake/Make targets; direct
`doxygen Doxyfile` invocation does not perform the CMake cleanup step.

## Coverage and limitations

The converter uses a documented subset of Doxygen XML. It preserves the
literal declaration text Doxygen reports, along with common prose, inline
code, examples, lists, parameters and references. Unrecognized documentation
markup falls back to its textual content; it does not reproduce every
Doxygen graph, layout or search feature. Output strips trailing horizontal
whitespace, using Markdown backslash hard breaks for explicit XML line breaks.
Parameter names and descriptions are rendered together. Standalone concept
compounds are not currently included; consult their source definitions.
References to external or excluded
compounds remain text. The C++ headers are authoritative for constraints,
macros and exact signatures, especially where Doxygen's C++20 parser cannot
fully represent them. Do not treat an undocumented member as a supported
public contract simply because it is listed in the generated output.

Doxygen may reuse a member ID for multiple declarations, notably constrained
C++ template specializations. The converter preserves each reported occurrence
and its source location rather than discarding distinct declarations. The first
occurrence retains the original anchor; later occurrences use unique suffixes
that cannot collide with original XML IDs. XML references that share an ID
resolve to its first occurrence in the preferred owning compound, because the
XML ID cannot distinguish the alternatives. Consult the linked source for the
actual constraints and declarations; affected pages display a warning. Invalid IDs and duplicate compound IDs
are still rejected.

Doxygen extraction includes developer-facing implementation declarations as
well as public interfaces. Headers under `detail/` are not public extension
contracts merely because a generated reference describes them. The source
map and usage guides identify the supported entry points.

The parent `doxygen` and `doxygen-markdown` targets also generate ILCPL's
independent reference in its own build directory and `embedded/ilcpl/docs/api`,
respectively. Commit both generated trees. See [ILCPL reference generation](../embedded/ilcpl/docs/reference.md).
