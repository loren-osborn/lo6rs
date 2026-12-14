# Exception migration sprint 04 — December 14, 2026

Baseline: `60389225545f33db57b5be2fb60e40ff5e61733b` (sprint 03 main bundle).
Priority: eliminate mandatory exception support, preserve source-site reporting,
keep existing representations and owner authority, and keep CI performance under
observation. No remote push. This is a locally qualified migration checkpoint,
not a claim of full CI success or release readiness.

## Implementation checkpoints

| Commit | Scope |
| --- | --- |
| `c00774a3` | Exact finite floating-point decimal evidence through result-first and optional throwing entry points; preserve allocator and exact representation; guard old byte/integer adapters. |
| `24f12aab` | Bounded region and digest evidence result APIs, separate narrow limits/region headers, validate alignment/extents and aggregate budgets before staging; mismatches remain query outcomes. |
| `dd2825fb` | Validated unknown-class construction and whole captured-metadata budget checks before publication or consumption. Existing population uses checked construction through a temporary adapter. |
| `99f3d364` | Retained-property edits use shared source-site implementation; optional throwing APIs are absent when disabled, with temporary internal adapters for editor, property-view and scripting callers. |
| `43ba1413` | RAII guards for runtime raw storage and staged class registration; erase the exact staged owner on failure rather than assuming it is the last registered owner. |

These five implementation commits change 27 distinct files (+643/-139 lines).
The separate documentation checkpoint is not counted as implementation.

## Qualification

- Each of the first four checkpoints passed its narrow test executable with
  GCC and Clang, strict warnings as errors, in three modes: optional exceptions
  enabled, compiler exceptions available but optional API and RTTI disabled,
  and compiler exceptions plus RTTI disabled. 24 invocations in total; repeated
  suites, not 24 unique cases. The private validation-token refinement was
  additionally rechecked in the disabled GCC configuration.
- Clang Release CMake, SDKs off, standard any: 9/9 selected CTest entries pass
  at the fourth checkpoint (numeric encoding, knowledge/region checksums,
  transform framing, unknown definitions and enabled/disabled result suites).
- Final RAII changes independently passed strict Clang direct runtime-value
  lifetime and native-probe runs and runtime-class produce/consume runs,
  including duplicate publication ownership cleanup and invalid construction
  allocation balance. Existing registry validation remains fallible/legacy.
- ASan/UBSan: physical-evidence and metadata/retained-property result suites
  passed at the fourth checkpoint. No sanitizer qualification claimed for the
  entire core or the fifth change.
- Full umbrella Clang syntax probe with RTTI disabled passed at the fourth
  checkpoint. With compiler exceptions also disabled it fails in legacy
  session, catalog and asset-context contracts. Earlier numeric/checksum and
  unknown-definition blockers are no longer first in the compiler output.
- Full external CI, Apple/MSVC, Boost.Any portability, optional SDKs, pinned
  formatting and Doxygen, complete header/test matrix and private consumer
  integration remain unqualified. No full CI speedup claimed. Two narrow
  test targets added to existing jobs; no new full CI jobs.

## Progress and remaining work

The reproducible lexical inventory (comments and strings excluded) reports
2,038 -> 2,024 explicit throw tokens, 83 -> 81 catch clauses, and 89 -> 106
`LO6RS_FAIL` call sites (excluding its two macro definitions). Guarded throws,
rethrows and transitional paths count in these totals. They are not a measure
of percentage completion, nor an exact count of compiler dependencies.

The result-first metadata and edit paths are useful to the forthcoming
transactional mapper, but no root mapper, child promotion or block-dispatch
implementation is claimed. Retained editing stages the new value before
commit; this does not guarantee rollback for arbitrary native property types.

The next high-priority work remains foundation and complete call chains:

1. Separate legacy by-value diagnostic throwing/catching from the reflected
   diagnostic representation. Preserve error categories where current internal
   recovery depends on them; remove temporary adapters at migration completion.
2. Resolve the narrow CObject base, allocator provider and class-info bootstrap
   dependencies before changing CError from std::runtime_error to CObject.
   Do not introduce multiple inheritance or configuration-dependent object
   layouts. Serializing the immutable diagnostic snapshot and cause remains
   outstanding. Genuine OOM is outside the recovery guarantee.
3. Migrate virtual CType validation, construction, copying, assignment and
   restoration contracts, including reliable commit/rollback capabilities.
   Then migrate complete session/catalog/asset and higher-level object graph
   call chains instead of indefinitely adding isolated primitive APIs.
4. Continue the documented root/child mapper and named block-dispatch roadmap
   after the required foundations; application controls promotion and execution.
5. Request fresh owner CI logs when pushed; measure bottlenecks rather than
   claim a speedup from local narrow tests. Keep strict diagnostics and existing
   behavior; preserve the 45-minute interim and 10-minute long-term CI targets.

Owner decisions in decisions.md and roadmap R01–R25 remain authoritative.
