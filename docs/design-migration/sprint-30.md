# Exception migration sprint 30

Baseline: `d83226a15335b3092c7ec5a4c7d3ce43a1c44dd7`, recovered from the
owner's exact Sprint 29 bundle. Verified its complete history, ancestry from
`8be3f33f213906f8b19eaa7f8dfa71e0f0cf8279`, and clean independent clone.
No remote operations. Four implementation commits (19 files, +574/-110 lines):

- `00050d3c`: fixed fundamental identities and concrete descriptor metaclasses
  now reside in static `optional<CNormalClassInfo>` storage, rather than a
  separately allocated descriptor object. The construction guard preserves
  provisional publication and clears the slot before destroying an incomplete
  definition; the tests cover parent-construction and registration failure.
  Parent resolution and final registration retain their existing ordering.
- `16a08389`: profile-aware graph class-name resolution returns a native result
  (successful null means genuine nonmatch). Excluded spellings, ambiguous
  aliases and invalid profiles propagate through actual graph authorization
  rather than escaping as legacy exceptions. Loader and policy semantics remain
  application-controlled. Legacy class lookup callers keep adapters.
- `6ab74291`: `CBinaryDocumentSession::readClassImpl` replaces the legacy
  virtual read-class operation; the old spelling is a nonvirtual adapter for
  legacy callers. Configured Binary class indices, external class strings and
  versioned external class references share native input and authorization
  results with the active diagnostic context. Null identity, invalid indices,
  truncation, missing version mappings, denied and accepted version mismatches,
  and custom index overflow are tested through the virtual session boundary.
  Matching versions do not invoke the policy callback. Application callbacks
  can still throw in capable builds; surrounding section/session setup is legacy.
- `107b1dd6`: the existing positional graph reader and ordinary table component
  now use result-native header acquisition where the format provides native
  count, suffix and field hooks. Packed Binary/Wire keep their exact physical
  layout; counted legacy Text keeps its delimiters. This grammar is independent
  of configurable property collection framing. Count, name and address errors
  are returned before native construction; no partial record vector is
  published. The first body is left unread. Table item/document finishing also
  shares native grammar. Legacy custom identity overrides and custom table
  grammars without native suffixes keep their original path. Actual reflected
  body reconstruction and final document/graph publication still adapt results.

## Foundational linkage decision remains open

This sprint removes the separate allocation of the fixed fundamental/class
metadata objects, including the descriptor metaclasses. It does not remove
allocation of dynamic metadata payloads or registry entries. Application
class builders still have their existing allocation path. The narrow
`CObject`/`CError` ABI and its diagnostic and descriptor hooks remain; no new
mandatory linked object or provider was introduced. Startup registration is
still incomplete for the owner-directed architecture. The first actual
compiler-disabled umbrella blocker is unchanged at `reflection/type.hpp:30`.

The sprint 29 scratch experiment established that a separately linked
foundation can replace three diagnostic hooks, but needs that foundation and
an allocator. The proposed production choice (requires explicit owner
approval) is to provide a small always-linked LO6RS foundation implementation
as part of the normal CMake target, requiring even narrow diagnostic users to
link that implementation and the memory provider while not requiring the
application metadata schema. Preserve source-level incomplete `CClassInfo`
for narrow consumers and separate the provider-backed dynamic contents.
If zero linked objects and zero allocator-provider linkage for narrow result
users remain hard constraints, continue by splitting foundational class ABI
and variable metadata operations within the header-only architecture instead.
The experiment does not establish that this latter approach is impossible.
Do not silently change that contract, introduce nullable class identity or
substitute termination for ordinary metadata access. This is Q11.06's
outstanding source/linkage decision, not a reconsideration of static identity.

## Qualification

Direct strict Linux builds use `-std=c++20 -O0 -g0 -Wall -Wextra -Wpedantic
-Werror -Iinclude -Iembedded/ilcpl/include`, plus the listed mode flags.
Compiler versions: Clang 17, GCC 14. `tests/memory/default.cpp` is linked where
needed; full reflected graph and Binary session tests also link
`tests/metadata_contract/empty.cpp`. The exact shell invocations and output
are supplied in the delivery verification archive.

- Fundamental bootstrap: GCC and Clang, propagation enabled and passive
  (`-fno-rtti`) passed; no application metadata schema provider. Neighboring
  Clang self-reflection, diagnostic reflection and class-publication tests
  passed. Full reflection is not an actual-disabled capability yet.
- Existing `tests/graph.cpp` passed with the Merge Text configured inventory
  (`-DLO6RS_FORMAT_CONFIG=\"merge_text_config.hpp\" -Itests/build_contracts`)
  and native propagation enabled. Includes class loader rejection, raw table
  and counted Text round trips, concatenated documents, limits and truncation.
- New `tests/binary_class_reference_results.cpp` passed with Clang native
  propagation enabled and passive/no-RTTI. The 64-bit custom test index
  exercises a version overflow that the normal uint32 index rejects earlier.
  Earlier unsuccessful development attempts (rvalue result access, immutable
  result assignment, and an out-of-range test setup using a uint32 codec) were
  corrected before committing. No full disabled Binary session claimed.
- Expanded `tests/graph_record_results.cpp`: GCC and Clang each passed with
  `-DLO6RS_ENABLE_EXCEPTIONS=1`, `-fno-rtti`, and
  `-fno-exceptions -fno-rtti`. Every truncated packed header prefix is tested,
  together with count/identity mismatches, null names/addresses, body boundary
  and packed suffix behavior. This is physical record acquisition only.
- CMake preset `ninja-clang-debug-err_as_val_only-nortti` and
  `ninja-gcc-debug-noexcept-nortti`: configure, build
  `lo6rs_graph_record_result_disabled_tests --parallel 1`, and run its exact
  CTest selection; 1/1 passed in each tree. No cache replacement.
- Full Clang umbrella syntax: passive no-RTTI passes; actual disabled
  `-fno-exceptions -fno-rtti` fails at the known `reflection/type.hpp:30`
  legacy throw and subsequent unmigrated code. The gate is not relaxed.
- The actual-disabled graph record suite passes Clang AddressSanitizer and
  UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`). The existing
  configured Binary compatibility-authority executable passes Clang with
  propagation enabled, including configured graph and version policy behavior.

Not qualified: complete core build or CTest matrix, source/installed package
consumer contracts, GCC full reflected Binary session, native MSVC/Apple,
Release, pinned clang-format/Doxygen, optional SDKs, full-suite sanitizers,
ZaxReadTest or ALife. No new external CI report or full CI timings; last
owner-confirmed full green remains `c00835f1`. Request fresh logs on push.

## Next work

Resolve Q11.06 explicitly; continue the actual metadata ABI/implementation
separation and remove the special hooks, rather than treating static storage
as completed startup initialization. Use the native class-reference and table
paths in complete object reconstruction: native body/reference acquisition,
custom and component envelopes, transactional reconstruction and rollback,
section setup/finalization, then tree/document wrappers and other erased
semantic capabilities. Retire transitional adapters only with their callers.
Keep the original R01–R25 roadmap, independent ILCPL, acceptance consumers,
all diagnostics and the strict real-disabled gate. No release waiver.
