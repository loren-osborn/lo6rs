# Documentation consistency and requirements audit — 2026-11-28

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](development/coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

Baseline: reconciled source `e5eaf4b` (both divergent histories retained).
Scope: every tracked Markdown file at that baseline, including usage guides,
planning, historical evidence, research, ALife and legacy fixtures. Compare API
examples and current claims with declarations, tests and integrated examples;
retain dated records as evidence, not as current API recommendations. This is
not a line-by-line proof of every behavioral claim or a new external research
campaign. No production C++ implementation or wire representation was changed.

## File-by-file disposition

| File | Review and disposition |
|---|---|
| `README.md` | Current overview and test/documentation pointers; retain provisional status. |
| `docs/architecture.md` | Update method registration, generated native bridges, implemented persistence revision and semantic types. |
| `docs/build.md` | Update build and documentation-test instructions; SDK/toolchain claims remain bounded. |
| `docs/catalogs.md` | Canonical registration/lookup are preferred; legacy aliases remain transitional; same-name tombstone revival is current. |
| `docs/design-decisions-2026-11-25.md` | Review all 15 sections; clarify later enum-containing packed-field encoding and distinguish implemented native runtime ownership from unresolved engine lifetimes. No new owner decisions. |
| `docs/editor-scripting.md` | Remove superseded planned property-presentation text; retain actual override/transaction boundaries. |
| `docs/gate-abcd-audit-2026-11-28.md` | Historical evidence, not a release qualification; post-merge qualifications are recorded separately. |
| `docs/index.md` | Update guide scope, implemented Text revision and audit link. |
| `docs/localization.md` | Checked source/context keys, packs, invariant persistence and origin-specific extraction; no behavior change required. |
| `docs/memory.md` | Correct strict-reader example and make complete provider/allocator examples executable. |
| `docs/metadata-contract.md` | Compile/run the published consumer contract example; retain unresolved optional policies. |
| `docs/performance.md` | Retain revision-specific measurements and methodology, not present-day benchmark claims. |
| `docs/quickstart.md` | Replace old ordinary-method-only example with generated virtual method X-macro, explicit fallback and runtime class construction; canonical asset name and strict read. Both programs executed. |
| `docs/release-plan.md` | Current integrated evidence and traceability; owner decisions remain resolved. |
| `docs/research/README.md` | Distinguish historical derivative enforcement from reconciled R03; no new external evidence. |
| `docs/research/automatic-native-derivatives-2026-11-27.md` | Preserve standalone experiment; label its old outstanding work as historical and link current generated contract. |
| `docs/research/continuation-prompt.md` | Synchronize full regression, documentation tests and remaining design work. |
| `docs/research/nuvelocity-binary-formats-2026-11-27.md` | Retain dated decoder survey and unverified assumptions; not an original Binary oracle. |
| `docs/research/nuvelocity-compatibility-2026-11-27.md` | Retain historical survey, implementation follow-ups and provenance; no exact format claim. |
| `docs/research/nuvelocity-dynamic-properties-and-images.md` | Remove contradictory open status for subsequently implemented generic dynamic properties. |
| `docs/research/velocity-owner-source-observations-2026-11-28.md` | Retain owner-reported observations and uncertainty; no original source newly inspected. |
| `docs/research/velocity-three-format-acceptance-2026-11-27.md` | Preserve recovered source pin and three-format targets; no authentic fixture validation. |
| `docs/roadmap.md` | Reconcile implemented capabilities, qualification status and remaining design obligations. |
| `docs/runtime-classes.md` | Replace obsolete manual native bridge recipe with scoped X-macro and generated factory; correct implemented features and read scopes. Both complete programs executed. |
| `docs/runtime-values.md` | Clarify implemented runtime layouts and inference; execute full value-lifetime example. |
| `docs/scene-tool.md` | Check application commands and fixture scope against source and scene acceptance; no change required. |
| `docs/scripting.md` | Clarify implemented class declarations and promoted access; retain persistent function lifetime boundary. |
| `docs/semantic-types.md` | Correct completed property families and semantic enum-containing packed values; retain specialized-editor limitations. |
| `docs/serialization.md` | Current strict/permissive API, default vs counted graph formats, metadata and implemented extension capabilities. |
| `docs/status.md` | Correct stale current claims, explicitly label historical checkpoints, record latest full run. |
| `docs/testing.md` | Document extraction/compilation of published examples, current formatting and qualification boundaries. |
| `docs/text-format-revision.md` | Describe implemented default and explicitly retained LegacyText, not a proposed migration. |
| `docs/unknown-recovery.md` | Update permissive examples, inference populations, typed views and captured metadata; execute complete recovery example. |
| `docs/verification-history.md` | Preserve old test results; append actual new results and their build scope. |
| `examples/alife/README.md` | Correct prototype reinstatement, integrated behavior and test invocation; all four acceptance suites passed. |
| `tests/fixtures/alife-legacy/README.md` | Historical frozen input purpose remains correct; no fixture migration or modification. |

## Design obligations: remaining work and evidence

The governing specification is [agreed design](design-decisions-2026-11-25.md).
The following is traceability, not a scope expansion or a new approval. Distinguish
an implemented capability needing tests from a missing feature, and a genuine
requirement from an explicitly unresolved or deferred policy.

| Section(s) | State and follow-up |
|---|---|
| §1–5, resource and ownership | Core retention, lazy residency, purge, stable indices, same-name revival, dependency order and cycle collection implemented. **R02 migration:** eliminate the ordinary asset dual-name representation and redundant alias APIs while retaining explicit legacy mapping. **Borrowed payload lifetime (§1):** audit the enforceable lifetime contract for references returned by access/preload and retained across explicit purge/deletion, not merely warn about dangling borrows. Establish a representative test and owner-reviewed policy if an API change is necessary. Native mutation outside managed paths is not automatically observable. |
| §6, §14, editing | Five-tier resolution, context decline, semantic validation, composite editing and property policies implemented. Verify actual Qt and ImGui SDK/event loop and richer contextual controls in a representative application. General graph deletion/transaction of arbitrary native side effects is not established; not automatically required. Direct descriptor self-reflection is explicitly eventual. |
| §7, lossless inference | **Undertracked correctness requirement:** the candidate loop in `serialization.hpp` consumes whole bounded samples and tries caller-ranked codecs; the recovery guide explicitly permits a decoder to round a value. Retaining original bytes is necessary but does not prove that the promoted typed interpretation accounts for every present value without loss. Add tests for precision-losing candidates, ambiguous ties and conservative rejection/opaque fallback; establish a format-aware losslessness contract, not a universal byte-equality test (legitimate spelling variants exist). Ranking and cross-read reconciliation remain policy decisions; do not globally publish provisional schema. |
| §7, R01/R03/R04 | Strict owning-tree semantics and automatic generated derivatives with inherited X-macro contracts are implemented. Explicit strict/permissive loaders restore strict-only independence. Automatic coverage of applicable recovery bases and complete recovery-code isolation remain outstanding, as does migration of older modal API uses. Dynamic descriptor targets still require runtime validation. |
| §7, physical formats | Generic scalar/structure, framed opaque data, sectioned graph, alternate identity, field wrapper, factory/body and resource dictionary tests exist. Revisit representative fixed-width/implicit IDs/tagged fields, version and metadata placement, combined offset/index and resource-table organization, and safe rejection of unsupported seek/framing/recovery combinations. These are candidate fixtures for the required extension boundary, not additional production formats. Use independent expected bytes and meaningful external acceptance. Original Velocity Text, Binary, Wire remain independent targets; no authenticated historical roundtrip yet. |
| §8, networking | Format extensibility active; synchronization, negotiation, deltas and index-mapping protocol deferred. No new XML/network requirement inferred. |
| §9, §13, authoritative runtime classes | Native layouts, typed lifetime, required/optional virtual dispatch, generated derivatives and engine-neutral declarations implemented. **Persistent engine-owned functions/closures** and context-destruction/expiry/error behavior need a real contract and tests. Exercise script-originated abstract subclasses with generated bridges and native calls in actual adapter/ALife, not only host-installed callbacks or isolated declaration tests. Context-dependent defaults/creation should be assessed against actual use cases; no invalid default may be fabricated. Unloading, arbitrary vtables and sandboxing remain outside the current scope. |
| §10, localization | Source/context extraction, separate origins, language fallback and invariant persistence implemented. Application archive traversal and language choice are not library obligations. |
| §11–12, qualification | Audit provider-owned storage vs ordinary allocations (native callbacks and third-party SDKs have separate ownership); verify clean optimized/sanitized builds, expanded fuzzing, platform/adapter matrix and packaging/license. Measure serial runtime goal without treating it as a new gate. |
| §15, consumer metadata | Early linked contract, typed validation, native/runtime definitions and recovered raw/typed evidence exist. Optional metadata default/inheritance/override policy and format-specific metadata placement/persistence remain to be decided or demonstrated where needed. Do not automatically treat all possible metadata policies as missing features. |

No entirely forgotten required subsystem was identified. The most important
less-visible follow-ups are the lossless inference rule, borrowed payload safety,
combined physical-format acceptance, and script-originated native dispatch with
persistent callable lifetimes. Track these in the roadmap/release plan before
public API freeze. Do not regard this document as proof that all acceptance
cases in the design have already been exercised.

## Verification and maintenance

- GCC 14.2, C++20, Linux, Debug `-O0 -g0`, engine-free, examples and tests ON:
  full incremental build of the reconciled production source and **173/173**
  original CTest entries passed (98.40 s, `-j2`). This includes all four ALife
  suites, scene acceptance, independent consumers and negative build contracts.
- Separate matching Ninja configuration: **11/11** documentation tests passed
  (0.04 s). Twelve exact fenced C++ translation units extracted from six
  guides; one caller object is linked with two interchangeable providers.
  `NDEBUG` is removed from these test translation units so their assertions
  continue to check behavior in optimized configurations. These are tests of
  the actual published examples, not duplicated source files.
- Combined configuration lists 184 entries. The two completed executions
  cover the 173 original and 11 new tests; not a single clean combined 184-test
  invocation. No compiler warning/error found in the original successful build
  log. See verification history for exact boundaries.
- Not repeated in this audit: optional SDK/engine matrix, native macOS, Windows,
  32-bit, sanitizer and full optimized tests, actual historical formats,
  real clang-format, exhaustive code coverage and final license review. No
  external research links revalidated. No universal correctness guarantee.

The obsolete complete runtime-method example was also extracted from the
baseline and compiled against its headers. It failed with the expected static
assertion: an abstract native class needs a compatible unknown factory or
method list. The new generated-method example passes. After the final prose
and CRLF-safe extraction updates, all 11 documentation tests passed again
(0.10 s). A static scan found no missing relative-link paths among the 37
Markdown files (36 existing plus this audit); external URLs were not checked.
