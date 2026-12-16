# Stability recovery and remaining feature roadmap

**Planning checkpoint: 2026-12-16.** Scope assessed on
`03ee03d1` (`make_RTTI_and_exceptions_optional`), including owner
format/reference commit `16d6b4bd` and exception inventory. This is a
prioritized consolidation, not implementation, a new release contract, or an
assertion that untested behavior is broken. The owner directs that existing
inconsistencies and failures, especially actual compiler-exception-disabled
operation, take precedence over additional features.

## How to use this checklist

- **Stable development checkpoint:** coherent existing behavior, actual
  compiler exception/RTTI independence, qualified optional throwing APIs,
  and green CI for the exact revision. Do not require every desired feature
  to reach this checkpoint.
- **Feature completion:** implement the remaining agreed capabilities in
  bounded consumer-driven increments, maintaining the stable checkpoint.
- **Release candidate:** establish the exact supported API, formats,
  toolchains and SDKs, run full qualification and close or explicitly
  defer any remaining agreed release obligations with the owner.

Severity in Group A reflects correctness/qualification impact, not effort:
**critical** = a broken required build, invalid identity, data corruption or
unreliable failure handling; **high** = substantial behavior/contract or
engineering impediment; **moderate** = clarity/maintenance or optional
improvement unless it independently blocks CI. Fix a newly observed CI or
data-integrity defect immediately, irrespective of its position. A design
inconsistency may be real without evidence of a particular runtime failure.
Items not reproduced on this checkpoint are labeled qualification, design
work or review, not claimed failures.

Origins: **Design** (original or later confirmed requirement);
**CI/compiler** (observed failure, toolchain or measured CI cost);
**Owner code review** (implementation examined by owner);
**Audit** (documented code/interface/qualification review);
**ZaxReadTest** (independent historical-format consumer; generic needs recorded
as R01–R25, distinct from earlier review item numbers);
**ALife** (application acceptance and exposed defects);
**Design discussion** (new direction or proposed improvement, with owner
approval where recorded). Multiple origins may apply. These are terse
provenance categories, not claims about who authored particular code.
Specific source documents are linked with each item. Later owner
clarifications take precedence over historical checkpoints. No completed
subfeature needs reimplementation merely because an older checklist says
it is open; requalify it on the exact candidate.

## A. Inconsistencies, existing-contract corrections and stability gates

### A01 — Finish actual compiler-exception independence (critical, known failure)

**Origin:** Design; CI/compiler; owner direction. **Evidence:**
[prioritized header inventory](exception-migration-inventory.csv),
[blocker inventory](development/exception-migration-blockers.md),
[portability restoration](development/portability-restoration.md),
[error handling](error-handling.md),
[decisions](design-migration/decisions.md).

On `16d6b4bd`, GCC 14.2 C++20 preprocessing with
`-fno-exceptions -fno-rtti -DLO6RS_ENABLE_EXCEPTIONS=0` reached 281 of 334
tracked LO6RS headers and contained 11 try, 18 catch and 623 throw keywords.
The syntax-only probe found 1,069 distinct diagnostic line locations in 98
headers; these include cascades and missing APIs, not 1,069 independent
defects. Existing result-first slices are useful but do not establish
end-to-end disabled-mode behavior.

- [ ] Core: complete class identity/bootstrap (A03), native descriptors,
  CType capabilities and lifetime/validation/conversion, property/method
  registration, class factories, runtime values and diagnostic operations.
  Correct the native-to-erased interface and its callers together.
- [ ] Collections/resources: collections, retaining indices, loaders,
  purges, catalogs and ownership-aware property bindings. Preserve error
  categories, null/deleted identity and published state.
- [ ] Formats/stream: complete erased and configured codec interfaces,
  primitives, record/section/layout execution, limits, exact framing,
  transport and checked output.
- [ ] Serialization/Binary: complete direct/reflected record and schema
  operations, dictionaries, reconciliation, discovery, document and asset
  sessions, dynamic/retained data, supplementary metadata and custom
  callbacks. A file with no literal throw can still call missing legacy APIs.
- [ ] Graph/tree: finish paired traversal, ownership/identity, staged body
  construction, custom and inline bodies, finalization and publication.
  Preserve aliases, forward references, cycles and distinct tree rejection
  policies (A04).
- [ ] Editor: route commands, codec and history replay, reads/writes and
  managed property mutations through outcomes; preserve undo and rollback.
- [ ] Scripting: finish session/native argument and invocation operations,
  callback error contracts and language-native error translation. Do not
  replace script-language control flow with C++ exceptions. Keep ILCPL
  independent.
- [ ] Optional adapters: qualify already-supported backends with the real
  compiler configurations and their SDK limitations. A foreign SDK need not
  be advertised as exception-disabled unless it actually supports that mode.
- [ ] Retire transitional `CLegacyException`, unchecked legacy entry points
  and internal throw/return bridges as the consuming call chains migrate.
  Preserve actual guarded dependency catches where appropriate; do not
  eliminate useful functionality by wrapping it in a compiler-feature guard.
- [ ] Verify result APIs in all supported modes; throwing conveniences only
  under `LO6RS_ENABLE_EXCEPTIONS=1` with compiler support. Throw at the
  original report site using the shared implementation and diagnostic;
  distinguish compiler support from optional native propagation. Preserve
  immutable typed success/error ownership, source context and
  `propagateFailure`; no public extraction of move-only values. True
  memory exhaustion is outside the agreed recovery guarantee; malformed
  lengths, overflow and budget exhaustion are reportable, not assertions.

**How to work:** use the CSV in subsystem order, prioritizing active
try/catch sites before throws, but fix dependency roots even when their
keyword count is low. Run the existing disabled umbrella probe after each
coherent slice; write a focused success/error/rollback regression and test
both result and applicable throwing modes. Do not replace a recoverable
failure with an assertion or termination. Do not invent a second parallel
reflection or serialization system.

### A02 — Restore and continuously enforce green CI and RTTI independence (critical, qualification gate)

**Origin:** CI/compiler; Design. **Sources:**
[engineering priorities](development/near-term-engineering-priorities.md),
[CI](ci.md), [build](build.md), [verification history](verification-history.md),
[portability restoration](development/portability-restoration.md).

- [ ] Establish exact baseline. In the supplied bundle, `main` is
  `de90af1e`, an ancestor of the working branch, 22 commits behind the
  assessment checkpoint. `chatgpt/last_stable` is `c00835f1`, the last
  owner-confirmed externally green revision in the records. Neither
  `main` nor the later development HEAD has fresh full-matrix evidence.
  Preserve all refs; no reset, forced push, or promotion of unqualified WIP.
- [ ] Obtain fresh exact-revision CI logs when available. Address compiler,
  linker, runtime, timeout, warning, format and reference failures by actual
  cause. A cancelled/timed-out job is unqualified, not proof of a semantic
  defect or a pass. Record real log/revision/configuration; earlier fixes
  (including Doxygen and clang-format) are not automatically still red.
- [ ] Audit remaining native casts, erased capabilities, complete-object
  identity and offset semantics: LO6RS owns native CObject identity, not
  ILCPL. Compiler RTTI may be used for optional verification only; preserve
  safe casting, exact-type and unsupported-operation behavior. Previous
  no-RTTI umbrella and narrow tests are evidence, not full qualification.
- [ ] Run supported GCC, Linux Clang, Apple Clang and MSVC Debug/Release
  lanes, libstdc++/libc++, applicable 32-bit/SDK configurations and tests.
  Verify actual flags, consumer/source/install and header independence,
  provider/allocator and dependency contracts, positive and negative
  feature configurations consistent across TUs.
- [ ] Progressively repurpose existing lanes to actual disabled RTTI and
  exceptions, retaining approximately one fully enabled wrapper lane per
  compiler family. Lightweight tests cover the other valid combinations
  and invalid configuration rejection. Do not multiply full builds or turn
  a known-broken disabled build into a mandatory red gate prematurely.
- [ ] Requalify existing ALife/scene, native and script/SDK behavior,
  frozen fixtures, independent ILCPL, sanitizers and meaningful malformed
  input/ownership/rollback tests. Check warnings, pinned clang-format
  23.1.1, Doxygen 1.18.0, generated reference freshness and coverage
  publication. Keep line-only public badges and existing detailed reports;
  the untrustworthy numerical branch-record goals remain deferred.

**Exit:** exact intended candidate passes real required operations in the
disabled mode and supported CI matrix, with optional wrapper behavior
verified. At that point promote deliberately; CI keeps running during A01
rather than waiting for all A/B items.

### A03 — Consistent native class identity, registration and bootstrap (critical, prerequisite of A01)

**Origin:** Design; Owner code review; CI/compiler. **Sources:**
[macro roadmap](roadmap.md#doxygen-and-native-class-declaration-consistency--owner-direction-2026-12-16),
[decision log](design-migration/decisions.md),
[Q11.06 bootstrap](design-migration/questions.md#q1106--bootstrap-original-q73),
[class publication](development/exception-migration-blockers.md).

- [ ] Complete infallible `GetStaticClassInfo()` / virtual
  `GetClassInfo()` contract. Constructor receives the accessor's pointer slot,
  publishes identity before resolving parent/properties; maintain parent
  dependency and accessor-backed persistent references. Audit descriptor
  and CError hooks and identity lifetimes. No recoverable missing native
  class identity or nullable fallback.
- [ ] Resolve Q11.06 explicitly: narrow result/diagnostic users presently
  have a provider-free standalone linkage contract. A small linked
  foundation plus allocator (no application schema) works in a scratch
  experiment, but this contract change is not approved. Either retain the
  current header boundary by separating foundational ABI from dynamic
  metadata, or obtain owner approval for the linked foundation; test
  independent headers/linkage and static startup/teardown in both modes.
- [ ] Audit and generalize the matched declaration/begin/end registration
  macros; factor one shared implementation. Keep ordinary external,
  header-defined/inline, template, abstract and internal variants consistent;
  abstract factory policy is independent of generated recovery/runtime
  bridge policy. Preserve provider requirements, archive anchors, exact
  published class names, existing unknown/runtime bridges and Doxygen.
- [ ] Owner's proposed separate once-only property-definition function and
  debug initialization check: distinguish published identity from usable
  complete definition. `CClassInfo::isPublished()` exists; review explicit
  construction/defining/defined/published state or minimal debug checks.
  A second definition invocation must assert; valid recursive identity
  lookup must not fail just because properties are still being installed.
  Decide what may be queried during construction.
- [ ] Owner's proposed debug guard against normal class construction after
  program startup: C++20 inline constant-initialized shared flag is
  header-compatible, but portable C++ cannot know entry to main by itself;
  define an application-cooperative registration-seal operation. Ensure
  an explicit registry enrollment/anchor policy for template
  specializations and archive-linked classes (deferred dynamic
  initialization and uninstantiated templates cannot be discovered merely
  by setting a Boolean). Do not block runtime-defined classes; account
  for plugin/dynamic module support explicitly if ever needed.
- [ ] Test representative ordinary, inline, abstract, internal and template
  classes across TUs, archive retention, recursive identity, parent order,
  duplicate property definition and late native registration, runtime
  definitions after seal, and disabled exceptions/RTTI. Only then migrate
  individual classes, e.g. CColor before constrained CPoint templates.

### A04 — Preserve existing transaction, recovery and compatibility authority (critical, audit and partially migrated)

**Origin:** Design; CI/compiler migration; ZaxReadTest; ALife.
**Sources:** [Q06 and Q08–Q11](design-migration/decisions.md),
[asset contexts](asset-contexts.md), [authority clarification](development/compatibility-authority-2026-12-09.md),
[unknown recovery](unknown-recovery.md), [blockers](development/exception-migration-blockers.md).

- [ ] Prepare replacements and staged graph/tree/class/schema changes
  privately before publishing; for in-place edits require checked
  validation and dependable restoration where promised. Preserve first and
  restoration failures if rollback fails; do not imply file/network or
  arbitrary native side effects can be rolled back.
- [ ] Validate exclusive effective shims throughout serialization,
  deserialization, inheritance, unknown/polymorphic factory selection,
  direct/nested traversal, custom/opaque paths, editing and scripting.
  Native reflection must not mutate or become an automatic fallback.
  Permissive mode is authorization only within its explicit scope; ask an
  application callback before a disallowed mismatch becomes terminal.
- [ ] Audit existing operation-local discovery, retained unknown values,
  typed promotion/re-export, identity and provenance, context isolation,
  mismatch/no-match versus operational failure and speculative result-only
  scopes. Root registry versus local mapper transactional publication
  needs an explicit coherent contract; the more general layered mapper
  capabilities are B01. Do not globally publish incidental failed-read
  discoveries or treat an undecodable unframed boundary as known.
- [ ] Qualify existing managed/synthetic/view paths where already advertised;
  for unsupported new shapes reject before mutation. New editing/mapping
  capabilities are B02, not a reason to silently weaken current behavior.

### A05 — Correct collection/resource identity, mutation and lifetime interfaces (high)

**Origin:** Design; Owner code review; ALife; Audit.
**Sources:** [collections](collections.md), [catalogs](catalogs.md),
[interface review](development/interface-next.md#5-collection-resource-editor-and-scripting-contracts),
[roadmap §§1–5](roadmap.md#1-agreed-scope-and-evidence).

- [ ] Verify list/map read-only versus mutable views, replacement versus
  insertion/erasure, typed and erased mutator naming (owner specifically
  questioned CVirtualMap throwing mutators and typed/untyped set methods),
  borrowed address versus snapshot, resource handle versus unloaded view.
  Do not force lists/maps into one artificial contract.
- [ ] Complete canonical single-name catalog API migration without changing
  persistent name identity, same-name tombstone reinstatement or stable
  in-run indices. Audit loader failure, nullable/retaining indices, scoped
  borrows, callback/setter validation, purge, dependency DAG and supported
  cycle collection; successful prerequisite loads must not be rolled back
  just because a dependent failed. Preserve application-controlled loading
  and raw-reference shutdown preconditions. General shared-pointer cycles
  are not collected.
- [ ] Preserve validation, retention, defaults and ownership when editing,
  copying, serializing or invoking existing property shapes. Reject
  unsupported mutation instead of reporting success or relying on a throw
  removed from the disabled build. New storage shapes and editor controls
  are B11/B12.

### A06 — Remove transitional, redundant and title-specific code (high where correctness is affected; otherwise moderate)

**Origin:** Owner code review; Design; Audit.
**Sources:** [pre-alpha policy](development/pre-alpha-policy.md),
[interface worklist](development/interface-next.md#3-finish-isolating-meaningful-historical-qualification),
[geometry migration](legacy-geometry.md),
[image extraction](development/image-extraction-2026-12-09.md),
[roadmap](roadmap.md).

- [ ] Remove exception/RTTI transition paths as A01/A02 finish; do not
  remove functioning adapters before consumers have equivalent paths.
- [ ] Extract common lexical/field/collection services from the old counted
  Text tag (current Text inherits shared CLegacyText hooks); keep an
  explicit historical test/example format rather than guessing input.
  Replace exact old-type tests with capability/grammar checks.
- [ ] Replace historical resource-name-domain special cases only when
  general paired name codecs/context mappings preserve existing fixtures.
  Audit the `LEGACY_STRING` Binary encoding; useful generic behavior can
  be renamed descriptively without changing persisted values.
- [ ] Qualify reflected point/line/rectangle/polygon/color, including
  configured/nested/default bytes, constraints, metadata, editing,
  scripting, alignment/storage and ownership. Retire transitional
  `legacy_*_type` bridges only where replacement behavior is proven.
  Preserve lightweight native geometry where useful. Image/frame codec
  extraction to application/example is implemented; do not put CFrame,
  game-specific constants or archive parsers back in generic core.
- [ ] Audit engine-neutral and ILCPL conversions by actual usage, keeping
  the native invocation versus semantic CType boundary. Do not reopen
  qualified Phase D merely to add independent ILCPL features (B13).

### A07 — Finish interface consistency and naming review (moderate; higher for incorrect state/lifetime)

**Origin:** Owner code review; Audit. **Sources:**
[interface-next](development/interface-next.md),
[documentation review](development/documentation-review.md),
[naming conventions](development/naming-conventions.md).

- [ ] Finish options/execution separation: reusable CSerializationOptions
  versus active CContext state, identity carrier mutation, borrowed session
  lifetime and fresh independent-document construction. Preserve nested
  shared services only intentionally; avoid copied callbacks or identities
  that outlive their session.
- [ ] Clarify CPreparedSerializationPlan direct body versus complete
  document, category/operation capability, mode vocabulary, wrong-category
  rejection before I/O; consolidate shared staging without conflating
  bounded direct, tree, graph and independent document publication.
- [ ] Review naming proposals CDynamicPropertyType ->
  CDynamicPropertyTypeEntry, CSequenceType -> CVectorType and
  schema::CSchemaType -> CSchemaTypeDefinition. Type suffix denotes a real
  CType, not a tag or reflected declaration; do not accidentally change
  persistent class names, semantic names or wire representations. These
  spellings are proposed, not approved blanket renames.
- [ ] Review CType mandatory native lifetime/value operations versus optional
  capabilities, defaults, semantic/interaction/physical binding separation,
  unsupported operation results and public method discoverability; audit
  map/list/editor/resource/native invocation naming (A05).
  No forwarding compatibility aliases merely to postpone pre-alpha cleanup.
  Avoid an unrelated large API redesign to fix a narrow compiler error.

### A08 — Accurate documentation and safe inherited comments (moderate; CI-blocking if failing)

**Origin:** CI/Doxygen failure; Owner code review; Audit.
**Sources:** [Doxygen roadmap](roadmap.md#doxygen-and-native-class-declaration-consistency--owner-direction-2026-12-16),
[reference](reference.md), [review](development/documentation-review.md).

- [ ] Preserve already qualified real-macro extraction, conditional Text
  correction, availability annotations and the three-profile XML regression.
  The prior repair verified 39 core declaration macro invocations and 802
  availability notes; owner subsequently regenerated the reference. Run the
  actual pinned CI gate on the current candidate; documentation profiles
  are not native compilation evidence.
- [ ] Investigate restoring `INHERIT_DOCS=YES` safely. Turning it off
  prevented 111 erroneously copied availability notes onto unconditional
  overrides; class/member inheritance relationships still document normally.
  Try explicit override docs or separate verified availability from inherited
  description. Require correct three-profile output and meaningful inherited
  docs. Treat disabling comment inheritance as temporary correctness policy.
- [ ] Review handwritten guides, migration notes, status/capability
  declarations, examples, navigation and source/API agreement as the
  implementation changes. Keep old status/checkpoints explicitly historical.
  Compile complete examples; check links, source and installed consumers.

### A09 — Reduce measured build/CI turnaround without weakening qualification (high cost, secondary to A01/A02)

**Origin:** CI/compiler measurements; Owner priority.
**Sources:** [near-term priorities](development/near-term-engineering-priorities.md),
[build efficiency](development/build-efficiency.md),
[coverage review](development/coverage-recovery.md).

- [ ] Monitor critical-path measurements on fresh CI logs. Historical
  owner-confirmed green coverage job 114m51s, main instrumented build
  98m59.85s; MSVC Release main build reduced from 108m17s to 60m31s.
  No newer complete wall-clock measurement established here.
- [ ] Prioritize demonstrated redundant compilation, reviewed unity cohorts,
  caches, PCH/allocator reuse, transitive dependencies, memory-aware
  parallelism and avoid redundant configurations. Measure equivalent
  clean/incremental configure, compile/link, test and full CI times;
  compare inventories and actual source-line coverage. Avoid speculative
  optimization detours during exception migration.
- [ ] Interim target 45 minutes full CI; longer term 10 minutes; retain
  approximately 45 seconds comparable serial behavioral tests. Time goals
  are not permission to disable strict warnings, sanitizers, tests,
  profiling lanes or meaningful diagnostics. Numerical branch-coverage
  thresholds remain deferred because duplicated-inline GCC records are
  unreliable; do not invent a completion percentage.

### A10 — Source cohesion and remaining correctness/qualification audit (moderate unless defect found)

**Origin:** Owner code review; Audit; ALife.
**Sources:** [source cohesion review](development/source-cohesion-review-2026-12-08.md),
[documentation review](development/documentation-review.md),
[release plan](release-plan.md#quality-and-publication-criteria),
[testing](testing.md).

- [ ] Inspect long or incoherent implementation files (~200–250 lines is
  a review signal, not a limit). Split by real responsibilities, retain
  cohesive classes, clear names, independent includes, allocator and
  metadata startup/teardown contracts and installed consumer behavior.
  Review existing cohesion dispositions before repeating completed work.
- [ ] Track actual failures with regression tests, including validation,
  native/runtime object lifetime, resource cleanup, unsupported operations,
  malformed inputs, budget limits, deterministic replay and independently
  configured application formats. Do not advertise generic hostile-input
  security or arbitrary transaction guarantees.
- [ ] Audit noncopyable resource payloads versus copyable reflected values,
  static-init order, PMR and metadata provider linkage, and temporary MSVC
  Boost.Any workaround. Remove workaround only after supported MSVC and
  independent consumers qualify; no new mandatory third-party dependency.
- [ ] Reconcile older roadmap claims with current tests. Release-specific
  license/attribution, format versioning and full exact-candidate
  qualification remain B16, not a request to invent a new release gate.

## B. Remaining implementation, integration and feature work

Do not implement these to make the A checklist look shorter. A failure of
*already advertised* functionality or evidence of invalid state discovered
while pursuing B becomes a Group A defect. An unsupported but explicitly
rejected new case is not itself an existing bug. Priorities below are
recommended in dependency order, with consumer demand used to choose the
next bounded increment. R01–R25 are the independent consumer request IDs;
priorities P0/P1/P2 in their original assessment describe the consumer's
need, not a new set of release gates or permission to skip stabilization.

### B01 — Layered compatibility mappers and trusted context publication

- [ ] **Origin: Design (owner-confirmed Dec 14); consumer multi-game use.**
  Global state should be the root mapper; child overlays inherit and override
  class/loaded script/compatibility state. Allow application-approved promotion
  to a parent (possibly root), including a deliberate choice to retain
  discoveries from a failed read, never implicit promotion. Establish
  ownership, conflicts, deletion, lifetime, commit and nested savepoints,
  intrinsic versus effective definitions, and independent active diagnostics.
  Qualify rejection, siblings, repeated/nested objects and rollback.
  Existing strict authority/transaction defects remain A04.
  [Dec 14 decisions](design-migration/decisions.md),
  [context contract](asset-contexts.md).

### B02 — Contextual structural binding and editing (R08, R17)

- [ ] **R08 (ZaxReadTest; Design):** grouped masks/unknown bits, context-selected
  variants, reflected ownership and compound/synthetic/mapped/managed
  transactions. Preserve omitted native state, explicit effective metadata
  and exclusive shims; extend beyond the qualified direct native fields.
- [ ] **R17 (ZaxReadTest; multi-game editor):** nested typed projections,
  contextual field names/order/labels/controls, safe canonical validation,
  replacement and undo. Use read-only projection when a safe reverse
  mapping is not available. Same effective field resolver for I/O, editing
  and scripting.
  [R01–R11](development/derived-serialization-feedback.md),
  [R12–R19](development/historical-object-consumer-feedback.md),
  [context contract](asset-contexts.md).

### B03 — Historical recursive object composition and resource records (R12–R16, R18–R19)

**Origin:** ZaxReadTest. The [historical object assessment](development/historical-object-consumer-feedback.md)
and [current goals](development/current-goals-and-roadmap.md#historical-object-composition-addendum-r12r19)
record qualified subsets; do not restart from scratch.

- [ ] **R12:** extend qualified Binary name/null and private unique/shared
  factories and initial shared-owning reflected trees to uniquely owned
  reflected fields and additional containers, qualified graph reference
  representations and aggregate allocation limits. Keep authoritative
  class selection, object ownership and physical body grammar distinct.
- [ ] **R13:** independent name/value codecs and nullable named slots; extend
  qualified parallel name/shared-owner vectors with catalog name-to-index
  policy, local-dependent pairs, unflagged named arrays and exact duplicates.
- [ ] **R14:** use existing mixed plain/NUL-length string, fixed signature,
  Boolean pattern and explicit enum mapping primitives in authentic
  recursive records; extend portable declarations/composition as required.
- [ ] **R15:** context-selected dynamic entries, placement, name/type
  resolution, collision and order; preserve ordinary schema and added
  dynamic properties without inventing historical syntax.
- [ ] **R16:** extend typed recursive structural declarations and initial
  reflected owning-tree bodies to contextual, inherited/custom and derived
  metadata paths with independent verification.
- [ ] **R18:** integrate context-scoped resource name codecs with real catalog
  identities, unknown/null/default policy, retained mappings/evidence;
  never infer native index from historical index or mutate global names.
- [ ] **R19:** checked aggregates/terminal repetition and cross-record
  indexed relationships, aggregate bounds, exact terminal behavior.

### B04 — Transform and physical representation extensions (R01–R04)

**Origin:** ZaxReadTest (derived data/physical representation requests).
[Derived consumer assessment](development/derived-serialization-feedback.md).

- [ ] **R01:** bounded bidirectional transform composition is implemented for
  initial byte buffers; extend typed/stateful/streaming and portable
  declarations where a real record requires them, keeping independent
  stage budgets and exact consumption.
- [ ] **R02:** optional zlib RAW/ZLIB/GZIP exists; define dictionary,
  concatenation and unavailable-backend policy and portable evidence.
  No compulsory compression SDK or unrelated codec.
- [ ] **R03:** modular byte-delta/reset semantics implemented; extend other
  widths/predictors only when explicit arithmetic and actual data justify it.
- [ ] **R04:** planar checked shape/permutation and padding already exist;
  extend general views, stride/padding/bit layouts and real consumer
  integration, preserving original padding where required.

### B05 — Derived lengths, integrity and coupled streams (R05–R07)

**Origin:** ZaxReadTest. [Derived consumer assessment](development/derived-serialization-feedback.md).

- [ ] **R05:** extend earlier typed field dependencies and fixed-width
  self-inclusive frames to later dependencies, staged derivation, cycle
  rejection, redundant lengths and retained arbitrary padding; use
  variable-width self-inclusive framing only with a qualified solution.
- [ ] **R06:** integrate existing CRC-32/Adler-32 and selected bounded regions
  with record-range capture, prefix/trailer placement, external digest or
  schema-stamp providers, collision policy and portable evidence.
  A checksum verifies supplied data; it cannot reconstruct a missing schema.
- [ ] **R07:** coordinate control/data cursors, shared logical counts,
  checked offset/base/units/alignment/coverage and bounded assembly across
  paired streams. Existing checked byte regions are the starting point.

### B06 — Preserve physical and lexical evidence (R09–R10), then candidate selection (R11)

**Origin:** ZaxReadTest; Design. [Derived assessment](development/derived-serialization-feedback.md),
[consumer worklist](development/consumer-format-feedback.md),
[unknown recovery](unknown-recovery.md).

- [ ] **R09:** identify retained physical fragments by scope, typed identity,
  source/provenance and dependencies; replay original bytes when unchanged,
  selectively invalidate on edits, then regenerate, reject or archive.
  Keep semantic vs structural vs byte-exact fidelity distinct. Integrate
  external knowledge/high-fidelity data without pretending lossy evidence
  uniquely determines originals.
- [ ] **R10:** ordered lexical grammar and typed fields exist; add optional
  lookahead, variable occurrence/polymorphic nested composition and semantic
  edit preservation of spelling, line endings, null vs empty vs absent,
  and unrelated bytes. Define multi-artifact dependency, destination and
  staging contracts; application chooses publication.
- [ ] **R11:** after R09, implement bounded deterministic candidate
  selection with explicit fidelity and tie policy, selected identity,
  unavailable candidates and cache invalidation. Do not automatically relax
  input authorization or identify an unknown class from mere plausibility.

### B07 — Packed heterogeneous streams (R20–R25)

**Origin:** ZaxReadTest; packed-stream owner clarification.
[Requirements](development/packed-stream-requirements.md),
[assessment](development/packed-stream-assessment.md).

- [ ] **R20:** general reflected nested/owned mixed bit and aligned byte
  groups on a shared transport, explicit padding/discard and bit/byte
  boundary policy, portable evidence.
- [ ] **R21:** extend frozen tag variants and EOF-record helpers to owning
  polymorphism, bounded unknown tag retention, graph identities, record
  publication. Keep numeric physical tags separate from semantic variants.
- [ ] **R22:** integrate existing neutral lazy size/index/name example with
  actual resource catalogs, per-stream namespaces and reset policy, local
  versus wire ID distinction, unknown/alias policies and transactional state.
- [ ] **R23:** actual contextual resource facts and prior-field-dependent
  widths/bounds, fact revision/staleness checks and editor evidence.
  Do not infer stale facts without independent evidence.
- [ ] **R24:** bounded integer fixed/low-prefix codecs exist, including
  singleton and full width; qualify end-to-end. General checked biased/
  scaled integer and floating-point conversions, quantization, rounding,
  reject/clamp/saturation and limits remain.
- [ ] **R25:** retain executable independent neutral examples, exact bytes
  and negative tests; qualify actual consumer integration and complete CI.
  The compiler-feature requirement is A01/A02, not a second migration and
  not a new R26.

### B08 — General configurable serialization and portable physical/semantic plans

- [ ] **Origin: Design; ZaxReadTest.** Generalize mixed-bit/byte document,
  nested and graph execution and reflected property-level bindings; portable
  reflected component/structural declarations, stable dependency keys,
  context-aware prepared plan selection for newly allocated classes and
  selected addressable graph definitions, nonstandard envelopes and
  remaining non-native Text/asset profiles. Preserve ordinary Text/Binary/
  Wire defaults and per-class application override priority. A prepared
  inline body does not imply a separate document plan.
- [ ] **Origin: Design; consumer requirements.** Broader physical grammar:
  additional floating representations, variable integer encodings/byte
  permutations, character/bit integration (UTF-32 when needed), complete
  Unicode Text grammar, delimiter and indentation/escape framing; support
  only evidence-backed encodings with exact boundaries and negative tests.
- [ ] **Origin: Design; ZaxReadTest.** Actual reader knowledge/read-event
  provenance, provider selection and alternatives, verified/derived versus
  approximated facts, minimal prerequisite reporting, independent class/
  dictionary/catalog sources, portable schema preparation, aggregate nested
  limits, concrete host storage adapters and atomic multi-file publication
  where supported. No arbitrary executable data or JIT.
  [Serialization checklist](development/serialization-roadmap.md),
  [serialization design](serialization-design-2026-12-07.md),
  [record layouts](record-layouts.md), [physical profiles](physical-profile-guide.md).

### B09 — Supplementary metadata and self-describing format completion

- [ ] **Origin: Design; ZaxReadTest.** Integrate the existing experimental
  separate-buffer structural metadata carrier into explicit direct
  Binary/Wire document plans, then contextual variants, dictionary,
  tree/forest and graph identities, optional/map/variant typed paths,
  resources and permitted values. Verify primary bytes stay identical,
  alias destinations unique, duplicate/stale/invalid/missing entries
  rejected, independent limits and transactional publication. Do not
  silently add a suffix to existing formats or confuse the carrier with
  R09 opaque fragment retention.
- [ ] **Origin: Design; consumer schema evidence.** Extend partial
  self-describing Binary candidate, Text semantic/constraint/default and
  dynamic vocabulary evidence, on-demand portable runtime definitions,
  retained unmaterializable descriptions and safe inferred candidates,
  compatibility events beyond Text, schema/dictionary provider and
  contextual applicability. Finalize selected optional evidence and
  preserve explicit external/assumed schema profiles; distinguish omitted
  from empty or missing mandatory decoding knowledge. Named resource
  identity by target category/name, not redundant content fingerprint;
  indexed mapping separate. Decide any default promotion explicitly;
  editing inner metadata by hand is not a current priority.
  [Carrier worklist](development/supplementary-metadata.md),
  [serialization checklist](development/serialization-roadmap.md),
  [configured Binary](configured-binary.md).

### B10 — Named-stream dispatch and negotiated Wire protocol

- [ ] **Origin: Owner design discussion (Dec 14).** Configurable named
  stream blocks and advertised handlers, independent identifier, framing,
  payload and routing, with automatic execution on decode **or** explicitly
  requested execution later. The application owns selection, handler
  authorization, lifetime, error handling and transaction boundary.
  Do not automatically execute arbitrary reflected names.
- [ ] **Origin: Design / protocol work.** Finish protocol/authority
  configuration and reflectable reconciliation strategy, adaptive full
  transfer, bounded fragments where needed, stronger digest choices,
  timeout/error policies, live transport and initial-knowledge provisioning/
  additional modes where justified; qualify deterministic recording/replay.
  Existing mixed Wire negotiation subsets and static defaults remain.
  This is not a mandate to build a general networking stack or replication.
  [Named dispatch decision](design-migration/decisions.md#new-roadmap-requirement--named-stream-block-dispatch),
  [serialization checklist](development/serialization-roadmap.md).

### B11 — Semantic descriptors, collections and portable runtime definitions

- [ ] **Origin: Design; Owner code review; ALife.** Extend native semantic
  defaults/constraints, units/increments, enum/bitfield composition and
  compound/optional/variant/map capabilities as actual uses demand.
  Expand fixed/scalar list bindings, portable exact storage reconstruction
  and generalized map layouts; optional hash/insertion-order wrappers are
  not standalone gates. Native property, editor view and physical
  representation remain distinct. Existing contract defects are A05/A07.
- [ ] **Origin: Design / review.** Extend trusted authoritative runtime
  declarations, context defaults, application-selected metadata vocabulary
  rules (optional defaults, inheritance/overrides, extensibility and
  internal exemption policy), portable declarations of remaining supported
  types, runtime construction and scoped lifetime, and explicit safe
  capability/diagnostic interfaces. Some policy decisions remain open;
  ordinary definition identity is settled. Do not promise arbitrary vtable
  synthesis, class unloading/hot replacement or immutable native values
  can always be recovered.
  [Agreed requirements](roadmap.md), [semantic types](semantic-types.md),
  [runtime classes](runtime-classes.md), [schema definitions](schema-definitions.md).

### B12 — Editing, localization, application acceptance and adapters

- [ ] **Origin: ALife; Design; ZaxReadTest R17.** Complete safe embedded
  object views, compound/map key navigation, specialized controls and
  presentation metadata with qualified five-tier overrides; broader
  application-driven UI and localization, separate display translation
  from persistent names. Qualify actual Qt/ncurses/ImGui and PhysicsFS when
  within supported scope and SDKs available. Do not make ALife graphical UI
  or a specific SDK mandatory; generalized deletion/graph rewrite requires
  separate ownership policy.
- [ ] **Origin: ALife / integration.** Extend acceptance by exercising
  existing deterministic replay, tree/graph save/load, resource retention,
  editable reflected state and script-originated native/runtime classes;
  safe embedded Genome/terrain/heritable traits and richer script behavior
  are candidate application scenarios, not new core requirements.
  [Release plan](release-plan.md), [editor/scripting](editor-scripting.md),
  [roadmap ALife follow-up](roadmap.md#application-driven-stabilization-2026-11-28).

### B13 — Independent ILCPL and richer scripting capabilities

- [ ] **Origin: Original invocation design; integration review.** Keep
  independent ILCPL and LO6RS Phase D (initially qualified) separate.
  Finish standalone Duktape/Lua bindings, common conformance and actual
  cross-engine shared state, advanced reference cells/ownership transfer
  and callable/argument policies as needed (ILCPL C6/C7); native C++
  signatures, overloads and explicit retained handles without requiring CType.
  Existing LO6RS script transport supports a subset; extend ordinary safe
  embedded views, on-demand trusted external definitions, general callable
  marshaling, reentrancy/lifetime and language-specific errors only through
  well-specified boundaries. No new mandatory engine.
  [ILCPL roadmap](../embedded/ilcpl/docs/roadmap.md),
  [integration](ilcpl-integration.md), [scripting](scripting.md).

### B14 — Independent consumer acceptance throughout feature work

- [ ] **Origin: ZaxReadTest and owner direction; ALife.** Work with real,
  authorized independent historical fixtures and recovered class catalog
  as LO6RS evolves, not after the library is allegedly finished. Read
  complete assets, check semantic edits/re-exports, preserve original
  bytes where evidence permits, validate identity and cross-record
  relationships. Prefix reads, opaque-only replay and neutral synthetic
  tests alone are not proof. Route generic library defects to A and
  reusable missing capabilities to B; game-specific class definitions,
  parsing authority, wire constants and assets stay in the consumer.
  Retain independent ALife and scene acceptance for the existing contracts.
  [Current goals](development/current-goals-and-roadmap.md),
  [release plan](release-plan.md), [consumer feedback](development/consumer-format-feedback.md).

### B15 — Explicitly deferred convenience, policy and research

- [ ] **Origin: Owner brainstorming / CI.** Optional local incremental
  multi-compiler CI prequalification (GCC, Clang, MSVC via Wine where
  appropriate); custom badge accurately distinguishing cancelled, timed-out,
  failed, running, unknown and successful runs. Not a replacement for native
  Windows/Apple CI; no new mandatory full builds.
- [ ] **Origin: Owner code review / design discussion.** Revisit
  lo6rs::memory namespace naming only after compile repair (distinguish
  application-controlled allocation from semantic descriptor terminology).
  Unicode normalization/case folding, metadata extension policies,
  richer editor override ordering and unsupported runtime class lifecycle
  decisions are case-driven reviews, not permission for arbitrary defaults.
- [ ] **Origin: Research/design discussion.** Joint inverse reconstruction
  from JPEG and dithered images; approximate 3D from multiple renderings;
  additional codecs and optional storage/cycle optimizations only with
  actual use. General networking/replication, concurrency/real-time audio,
  arbitrary native vtable synthesis, hot unloading/replacement remain
  deferred or out of current scope, not initial-release requirements.
  General noncopyable reflected value snapshots/exclusive-ownership undo
  not established; noncopyable resource payloads remain supported.
  [Deferred roadmap](roadmap.md#5-deferred-optional-and-rejected-directions),
  [serialization deferred research](development/serialization-roadmap.md#deferred-research-not-initial-release-gates).

### B16 — Freeze and qualify 0.1.0 (publication work after agreed implementation scope)

- [ ] **Origin: Original release plan; CI; ALife; ZaxReadTest.** Revisit
  gates A–E without silently removing any agreed obligation. Freeze chosen
  default formats and explicit version/stability policy, clean platform
  and SDK matrix, strict Debug/Release, sanitizer/fuzz, allocator and
  malformed-input campaigns, source and installed package consumers,
  compiled docs, pinned format/reference, coverage publication, dependency
  licenses and final MIT attribution. Confirm actual independent consumer
  reads and meaningful re-exports within authorized scope, deterministic
  application acceptance and support matrix. State unavailable environments
  and unsupported features; seek owner approval for deferrals. No initial
  release or stable ABI claim based on focused tests.
  [Release plan](release-plan.md), [status](status.md), [verification history](verification-history.md).

## Practical self-directed development loop

1. Preserve the stable ref; develop on the exception branch. Inspect the
   dependency-ordered [inventory CSV](exception-migration-inventory.csv).
2. Start at A01 and bring A03 decisions forward when foundational identity
   blocks compilation. Use narrow tests and exact compiler diagnostics
   rather than the headline number of historical sprints. Re-run a single
   actual disabled umbrella probe to measure changes:

   ```sh
   cmake --preset ninja-gcc-debug-noexcept-nortti
   cmake --build --preset ninja-gcc-debug-noexcept-nortti --target lo6rs_development_core_probe
   ```

   Or, without configuring/linking, from the repository root:

   ```sh
   printf '#include <lo6rs/lo6rs.hpp>\n' |
     g++ -std=c++20 -Iinclude -Iembedded/ilcpl/include \
         -DLO6RS_ENABLE_EXCEPTIONS=0 -fno-exceptions -fno-rtti \
         -fmax-errors=0 -fsyntax-only -x c++ - > errors.log 2>&1
   git grep -n -w -E 'try|catch|throw' -- include/lo6rs/
   ```

   The standalone probe is intentionally currently red; do not mistake
   expected WIP failure for completed qualification. Use platform-appropriate
   compiler/preset on macOS or Windows.
3. Select one operation and trace callers/callees and error/rollback
   behavior. Add tests for success, malformed/invalid input, recovery and
   equivalent optional throwing behavior. Migrate the smallest complete
   path, not keyword substitutions alone. Follow `docs/error-handling.md`.
4. Keep independent cleanup changes separate; run relevant normal and
   disabled tests, compiler warnings and docs tooling. Record exact revision,
   variants, residual blockers and measured timings; avoid known-red
   regressions even when the whole migration gate is still unqualified.
   Preserve branch history and verified bundles.
5. Repeat until A01/A02 and all critical correctness blockers for the
   intended checkpoint are satisfied. Use A05–A10 as bounded improvements
   and verification tied to the touched code; defer harmless optional
   refinements with owner agreement rather than endlessly polishing.
   Begin B features only after explicit stable-checkpoint agreement.
6. After stability, choose one concrete consumer requirement and validate a
   small, complete neutral fixture plus authentic downstream acceptance as
   possible. No new feature merely to reach a sprint count.

## Source index and interpretation

This document reorganizes, does not cancel, the
[master roadmap](roadmap.md), [unified goals](development/current-goals-and-roadmap.md),
[release gates](release-plan.md), [near-term priorities](development/near-term-engineering-priorities.md),
[blocked exception migration](development/exception-migration-blockers.md),
[rolling serialization checklist](development/serialization-roadmap.md),
[design decisions](design-migration/decisions.md), [open questions](design-migration/questions.md),
[code/interface review](development/interface-next.md),
[documentation review](development/documentation-review.md),
[original consumer worklist](development/consumer-format-feedback.md),
[derived R01–R11](development/derived-serialization-feedback.md),
[historical R12–R19](development/historical-object-consumer-feedback.md) and
[packed R20–R25](development/packed-stream-assessment.md).
Earlier historical reports record scoped qualifications; use current code,
tests, exact revision and latest owner decisions to decide completion.
No library code, fixture, CI setting, persisted identity or requirement has
been changed by this planning checkpoint.
