# Research — external compatibility evidence

**Non-normative.** This directory contains external observations, comparison against a particular LO6RS revision, owner-stated intentions, hypotheses, and candidate acceptance tests. It is not the approved design specification, implementation status, or release roadmap. Findings should be reviewed before they become requirements; do not silently promote them to the roadmap or change code solely because a research note suggests it.

| Record | Contents |
|---|---|
| [NuVelocity compatibility survey, 2026-11-27](nuvelocity-compatibility-2026-11-27.md) | Source-based inventory of reflection, property kinds, persistence, editing implications, gaps and proposed validation |
| [Binary asset decoder survey](nuvelocity-binary-formats-2026-11-27.md) | Mode 3/4 frame and sequence envelopes, mixed text/binary requirements and verification boundaries |
| [Original Velocity owner source observations](velocity-owner-source-observations-2026-11-28.md) | Reported binary/XML methods, CFrame candidate layout, named persistence vs numeric network deltas; certainty and remaining evidence gaps |
| [Original Velocity three-format acceptance](velocity-three-format-acceptance-2026-11-27.md) | FreeRS42 level schema, pinned engine source, Stats.dat and bounded Wire investigation |
| [Native derivative experiment](automatic-native-derivatives-2026-11-27.md) | Historical standalone method-layer experiment, preceding production R04 |
| [Dynamic properties and image data](nuvelocity-dynamic-properties-and-images.md) | Owner's latest interpretation and concrete candidate architecture/acceptance scenarios; unresolved decisions |
| [Lua integration probe](lua-integration-probe-2026-11-28.md) | Research-only language-independence experiment, executed with the installed Lua 5.4 runtime; SDK and production adapter remain open |
| [Composable serialization design recovery](composable-serialization-2026-12-06.md) | Recovered text/binary representation, nested encoding, shared dictionaries and multiple-destination intent; audit of existing components and candidate increments |
| [Continuation prompt](continuation-prompt.md) | Standalone handoff for a new ChatGPT thread, including established project decisions, release gates and research boundaries |

The authoritative direction remains [agreed design](../design-decisions-2026-11-25.md), with [roadmap](../roadmap.md), [release plan](../release-plan.md) and [status](../status.md) for planning and evidence. The original research checkpoint did not change these files' requirements. The subsequent owner direction makes external compatibility a development acceptance target; see the release-plan addendum. No exact compatibility is yet established.

The 2026-11-28 owning-tree population checkpoint updates the continuation prompt
and implementation documents; it adds no external format evidence. The exact
Velocity/NuVelocity grammar, upstream revision and authentic fixtures remain open.

The subsequent 2026-11-28 recovery checkpoint adds bounded structural base
discovery for capable named-field trees and physically embedded population
aggregation. These are LO6RS implementation findings, not new evidence about
Velocity or NuVelocity's actual grammar. See the updated continuation prompt
and verification history.

The following Gate C development checkpoints add maps, image/bulk values,
geometry, nullable C strings, intentional title-mode properties, consumer
metadata evidence and synthetic staged graph sections/alternate identities.
These are independent implementation results, not recovered Velocity bytes.
The binary persistence survey and owner source observations remain the evidence
for original-format hypotheses; exact compatibility is still unverified.

The next Gate B/C synthetic fixtures exercise parameterized staged graph
construction, specialized graph bodies, file-local resource-name dictionaries,
per-field payload wrapping, revised Text opaque layout preservation and staged
framed binary recovery with an opaque context key. No authentic historical
format evidence was added. The owner's concern about explicit placeholder
macros in ordinary examples is recorded as R04 in the release plan; the
owner has clarified that both bridge types belong in the normal class
definition terminator. Generated unknown and runtime bridges now consume the scoped X-macro method contract; ordinary examples have migrated. See the continuation prompt for inheritance and enforcement limitations. No new historical-format evidence was obtained.

The subsequent native-bridge conformance checkpoint adds header-visible method
contracts for automatic inherited bridge generation across translation units,
and adds compile/link enforcement for native bridge declarations. The subsequent two-parent reconciliation restores R03: exceptional unknown-factory obligations belong to explicit permissive base packs, not ordinary reflection or strict loading. These are LO6RS implementation findings, not new
Velocity-format evidence. See the continuation prompt and Gate A–D audit.

The standalone files in `experiments/` are archived research source evidence,
not current API examples or production build targets. Their original native
identifiers are retained; use the [current naming conventions](../development/naming-conventions.md)
for new code.
