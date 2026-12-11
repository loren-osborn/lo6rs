# Recursive structural record values — December 10, 2026

## Baseline and implementation

The authoritative input is main `b3d4b4bd38597dd1cffb4a3d4bdad9954e24eca0`.
The complete history includes the owner formatting/reference and logo commits,
R14 mixed representations, R06 selected-region evidence and R12 binary object
staging. The last owner-confirmed external CI revision is still `684d0a2`.

The original native reflected serializers already traverse nested objects,
collections and identity-bearing graphs recursively. The configurable record
layer, however, previously captured nested codecs immediately; merely adding
more class layouts could not express self- or mutually recursive grammar
references without a consumer-defined indirection. The new generic
`CRecursiveRecordValues` in `stream/recursive_record_values.hpp` is a narrow
R16 foundation. It provides typed declarations, forward references, single
assignment and immutable preparation. A root retains the complete prepared
set; internal references are weak and indexed, avoiding ownership cycles in
ordinary recursive definitions. It does not require new uses of `memory::any`.
The root and each reference delegate on the same bounded transport and context,
charging one depth level in addition to the delegated codec's own depth charge.
Missing/duplicate/wrong-type definitions, premature execution, expired
references and mutations of prepared definitions reject. Zero-progress
recursive grammars fail at the depth bound. No class discriminator, count,
framing or extra metadata is inserted by this mechanism.

The new neutral fixture composes a single recursively declared native staging
node with a configured counted child collection, a nullable class-name-selected
reflected factory leaf and a trailing scalar. At depth 50 it reads and writes
independent 600-byte goldens, retains nonseekable boundaries, verifies exclusive
historical field selection and omitted-field factory defaults, checks semantic
edits at the deepest level, rejects every proper truncated prefix in both
plain-profile and asset-context modes, checks exact depth/byte/count limits,
and releases constructed leaves after late failures. A staged independent
profile commits only on successful outer asset completion; late failure rolls
back. A second fixture declares two distinct mutually recursive native storage
types. Definition lifetime, unproductive recursion and declaration errors are
independently checked. The guide has a complete executable example. Existing
wire contracts and the reflected ownership eligibility guard are unchanged.

## Boundaries and next work

The fixture is a 50-level native staging tree with reflected leaves, not a
50-level tree of recursively owning reflected parent fields. Do not confuse
these scopes. Continue actual reflected owning-field eligibility, typed shared
or unique storage and alias/cycle handling, exact replacement and resource
retention, contextual rollback and effective class selection. Qualify a
self-recursive reflected class, mutual class definitions, nullable polymorphic
owning arrays and deepest-level failures without duplicating the definitions.
Graph identity is independent of grammar references. Portable recursive schema
stamps, total allocation/object accounting, contextual editor navigation and
other R12–R19 requirements remain open. The depth charge is intentional and
conservative, not a guarantee of safety at arbitrary caller-selected limits.

Owner clarification: ZaxReadTest participates in determining LO6RS completion;
use authentic whole-asset attempts to drive both repositories in tandem.
Historical class definitions and format interpretation stay in the consumer;
only generic mechanisms and neutral fixtures belong here. Prefix traversal and
syntax-only consumer compilation are not full acceptance. No original release
gate is removed or added, and no game-specific code is changed in this increment.

## Qualification

Red-first test compilation failed because the recursive-value header did not
exist. Strict Clang 17 Debug no-zlib qualification includes the new recursive
suite and its independent public-header probe, its compiled documentation
example, and the selected stream, mixed representation, binary/ordered object,
reflected/contextual record, binary-inline and smart-object graph regressions.
The new fixture also passed strict GCC 14.2 and Clang ASan/UBSan with leak
checking. A separate strict zlib-linked DEFLATE test passed. Frozen fixtures,
public-type naming, style synchronization and whitespace checks are retained.
The verification archive contains the exact build and test output. The existing
ZaxReadTest `b300c83c4f6664f7c0e0726ff602379129d76ec2` record-format translation
unit passed strict syntax-only compilation against these headers; no Zax
source was modified and no authentic asset acceptance is claimed.

Pinned clang-format and Doxygen are unavailable in this environment; generated
API references and pinned formatting must be qualified before release. The
complete CI matrix, full ALife/scene and independent consumer acceptance, and
the comparable 45-second serial runtime target remain unqualified. No warning,
test, frozen fixture or release obligation was relaxed.
