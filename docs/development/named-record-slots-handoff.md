# Named nullable structural slots — December 10, 2026

## Baseline and scope

Start from this bundle's actual `main`. The previous verified checkpoint is
`a515439b36f27a33badbe9f3e0dc5b71171e28da`. Feature commit
`3e869f1a00aeaac0d6f90a70aaa52b6325f4171e` implements a bounded R13 increment.
Use `record_named_slot()` to compose independent presence, name and body
representations, and `record_named_slots()` to apply an exact duplicate policy
to the existing sequence boundary. Native staging can use a preceding typed
local to supply the number of slots. `namedSharedObjects()` binds two direct
native properties (`std::vector<std::string>` and a nullable vector of
`std::shared_ptr<T>`) in one physical step. Equal extents, empty names at absent
positions and nonnull bodies at present positions are enforced. Names need not
be concrete class names; a trusted predicate can accept known slot names before
reading bodies. Explicit ordinary reflection and native default formats remain
unchanged. Contextual profiles, reflected ownership preflight, metadata
preservation, private reconstruction and tree identity rejection are reused.
See the [compiled programming example](../named-record-slots.md).

## Qualification

Strict Clang 17 Debug selected CTest: 9/9 passed (0.76 s). This includes the
new named-slot suite and header probe, the exact new published example, and
existing stream, recursive, owned, mixed-string, binary-object, reflected and
contextual record suites. Strict GCC 14.2 compiled and ran the expanded new
suite with fatal GNU warning flags. Naming/style/reference tool unit tests
27/27 passed, plus the public name and style-sync audits. The new test first
failed to compile because its header did not exist; later the test harness
needed to recognize the existing out-of-range exception. Final tests cover
independent golden bytes, explicit duplicate allowance/refusal, unknown names,
empty and absent positions, malformed presence and terminator, huge counts,
collection limits, every truncated prefix of the main fixture, wrong profile,
polymorphic alias/null checks, existing-target identity/metadata preservation,
and failed binding rollback. No warning, validation or fixture relaxation.
No complete CI, SDK, sanitizer, installed-package, pinned formatter or fresh
Doxygen qualification is claimed; the pinned tools were unavailable locally.

## Remaining scope and active priority

This is not complete R13 qualification. Other storage shapes, named collections
without flags, reflected local-dependent pairs, actual catalog name-to-index
translation, portable evidence, graph references, global allocation accounting
and authentic independent consumer acceptance remain open. Trusted callbacks
must honor the existing bounds, ownership and rollback contracts. This increment
has not modified any separate consumer repository. The owner requested a
[documentation and comprehensibility review](documentation-review.md) before
further features. Use that as the active task and retain the technical roadmap
for the owner's explicit resumption.
