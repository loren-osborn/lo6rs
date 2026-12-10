# Mixed record representations and selected-region evidence

## Baseline and scope

Continued the complete main history at `5bcb49e1c0121f6d110a806e1fd5f5a27a67e83b`,
which contains both the owner-confirmed external CI green revision `684d0a2`
and the focused derived-serialization checkpoint `f299f098`. No older patches
were replayed. This increment does not change the release scope or declare any
R01–R19 request complete.

## Delivered

- R14: opt-in `length_prefixed_terminated_string` with required trailing NUL
  excluded from the encoded byte count, explicit embedded-NUL policy and
  bounded sequential I/O. Existing string codecs and wire defaults are
  unchanged. Independent known-answer mixed records exercise differing string
  representations, mapped enum widths and Boolean bytes, semantic editing,
  limits, malformed data and nonseekable boundaries. A contextual reflected
  record exercises omitted-state preservation and late-error rollback.
- R06: `CByteDigestRegion`, `make_region_digest_evidence` and
  `verify_region_digest` combine explicitly ordered byte ranges from already
  available buffers, with checked offsets, aggregate and collection limits,
  algorithm checking and independent checksum fixtures. Repeated/overlapping
  ranges contribute each occurrence in order; no source identity or range
  delimiters are implicitly hashed. This is a bounded staging helper, not a
  streaming checksum engine, automatic schema/range discovery, or portable
  plan declaration. See the byte-transforms and record-layouts guides.

## Qualification

- Strict Clang 17 Debug, no zlib: nine selected CTest suites passed (0.15 s
  aggregate CTest wall time): mixed record strings, region checksums, stream
  record layout, ordered object values, reflected record layout, contextual
  record layout, knowledge checksum, byte transforms and transform framing.
- Strict GCC 14.2 and Clang ASan/UBSan with leak detection: both new standalone
  suites passed; both new independent header probes passed.
- Separate zlib-enabled Clang configuration: binary inline bodies and DEFLATE
  transforms passed (0.21 s aggregate CTest wall time).
- All 65 frozen fixture hashes match. Public naming/style-sync checks and
  whitespace checks passed. Pinned clang-format and Doxygen are unavailable
  in this environment; their checks and reference regeneration are unqualified.
- Separate ZaxReadTest main `b300c83c4f6664f7c0e0726ff602379129d76ec2`:
  existing `src/legacy_record_formats.cpp` passed strict syntax-only compilation
  against the LO6RS headers after supplying its ILCPL include dependency. This
  does not establish adoption of new APIs or authentic fixture acceptance.
- Red-first logs record the absent APIs before implementation. Initial direct
  link and consumer include-path failures were corrected in subsequent runs.
  Full exact-candidate CI, complete serial runtime budget, ALife and authentic
  consumer acceptance remain unqualified. No tests or assertions were relaxed.

## Next increments

Ownership-bearing reflected parent bindings and contextual transactions remain
blocked on typed ownership, alias/cycle policy, replacement, omitted state and
late-error/context rollback. Keep the value-only guard. Existing ordered
polymorphic child and exact-inline paths are not a substitute for independently
composable binary class/name/presence/graph edges (R12). Continue R12 and R14
public API composition qualification, then R13/R16 and the remaining worklist;
advance R05–R07 staged dependent metadata or coordinated bounded cursors when
independent of ownership. Do not treat the new helper as completion of R06.
