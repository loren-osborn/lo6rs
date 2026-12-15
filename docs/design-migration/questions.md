# Design migration questions

All 75 original questions are retained by subject and substance; wording is condensed for review. IDs are permanent. Status and conclusions belong in [decisions.md](decisions.md).

## Topic 01 — Error and exception object model

### Q01.01 — Error inheritance and serialization (original Q01)

Distinct reflected error subclasses, generic error codes, or both?

### Q01.02 — Exception ownership (original Q02)

Eager immutable error ownership, lazy conversion, or either?

### Q01.03 — Exception hierarchy (original Q03)

One exception carrying a polymorphic error, or typed C++ exception subclasses?

### Q01.04 — Diagnostic ownership (original Q04)

Does the error own captured frames or do results/exceptions own them separately?

### Q01.05 — Publication and immutability (original Q05)

Mutable construction followed by const ownership, or enforce freezing through reflection too?

### Q01.06 — Captured diagnostics (original Q13)

Name the persistent trace; independently reflected/serializable or only part of an error?

## Topic 02 — Diagnostic information and lifetime

### Q02.01 — Active mechanism (original Q07)

Choose its name and whether diagnostic state and propagation preference are one object or separate.

### Q02.02 — Propagation (original Q08)

Explicit parameter, implicit current object, or hybrid? Consider concurrency and reentrancy.

### Q02.03 — Nested frames (original Q09)

Stack-local parent-linked frames or push/pop on shared state?

### Q02.04 — Frame contents (original Q10)

Fixed fields, arbitrary named values, or polymorphic reflected frames? Include operation, class, property, index, file, offset, source location, resource and application values.

### Q02.05 — Granularity (original Q11)

Every significant call, semantic boundaries, or implementation discretion?

### Q02.06 — Verbosity (original Q12)

Configurable production/developer detail or uniform collection?

### Q02.07 — Operation state (original Q67)

Should serialization/editor/script/resource operations own, borrow, or independently receive the active diagnostic object?

## Topic 03 — Failure reporting and public APIs

### Q03.01 — Propagation preference (original Q14)

Boolean or enum; immutable for the lifetime of a diagnostic object?

### Q03.02 — Failure macro (original Q15)

Accept error object, type and arguments, code and arguments, or multiple forms? Explicit diagnostic argument or convention?

### Q03.03 — Result conversion (original Q16)

Compatible intermediate failure convertible to result types or explicit result type at every return?

### Q03.04 — API naming (original Q17)

read/readOrThrow, tryRead/read, readResult/read, or throwing namespace?

### Q03.05 — Common implementation visibility (original Q18)

Public policy-selectable functions or internal shared implementation behind unambiguous entry points?

### Q03.06 — Existing errors (original Q19)

Propagate exact error; allow ascent-only information when unavailable during descent? How preserve immutability?

## Topic 04 — Recovery and speculative operations

### Q04.01 — Speculation (original Q20)

Allow child result-only preference? Distinguish no-match from operational failure?

### Q04.02 — Recovery callbacks (original Q21)

When invoke relative to diagnostic creation? Full error, provisional description or mismatch object? Retain recovered diagnostics?

### Q04.03 — Unknown discovery (original Q68)

Immediate global registration or provisional until validated and authorized? What survives failed reads?

## Topic 05 — Allocation and failure guarantees

### Q05.01 — Error construction failure (original Q06)

Emergency non-reflected diagnostic or termination for allocation/metadata/capture failure?

### Q05.02 — Memory exhaustion (original Q22)

Fatal, selectively recoverable or universally recoverable? Distinguish configured limits.

### Q05.03 — Programming errors (original Q23)

Terminate, assert or return errors for invalid casts, result misuse, bad declarations, duplicate static registration and ownership violations? Debug/release differences?

### Q05.04 — Application exceptions (original Q24)

Translate, forbid or configure exceptions from callbacks, constructors, accessors and allocators? Translate unknown exceptions?

## Topic 06 — Property operations and transactions

### Q06.01 — Transaction guarantees (original Q25)

Always unchanged on failure or documented weaker guarantees? Differences for native/scripted/unknown objects?

### Q06.02 — Rollback failure (original Q26)

Terminate, distinct error, inconsistent marker, or require nonfailing restoration?

### Q06.03 — Native property contracts (original Q27)

Which validation, copy, assignment, construction, restoration and destruction operations are fallible? Support types with weaker guarantees?

## Topic 07 — Polymorphic class information

### Q07.01 — Base interface (original Q28)

Which naming, properties, inheritance, construction/destruction, methods, native identity, serialization and editing responsibilities belong in CClassInfo?

### Q07.02 — Shared implementation (original Q29)

Common stored metadata and behavior or primarily abstract virtual interface?

### Q07.03 — Implementation names (original Q30)

CNormalClassInfo, CScriptClassInfo, CUnknownClassInfo, CRemappedClassInfo; separate CRuntimeClassInfo?

### Q07.04 — Inheritance (original Q31)

Direct subclasses or intermediate bases for shared dynamic machinery?

### Q07.05 — Native identity (original Q39)

Separate facility or optional virtual capability? How identify underlying C++ implementation?

### Q07.06 — Construction (original Q40)

Universal interface with unsupported result or optional capability? Abstract/native/script/unknown/remapped behavior?

### Q07.07 — Self-reflection (original Q41)

Should CClassInfo derive from CObject and all implementations be reflected/serializable? Bootstrap implications?

### Q07.08 — Intrinsic versus effective (original Q62)

Should getClassInfo always be intrinsic, with explicit mapper lookup or mapper-aware accessor?

## Topic 08 — Class registration, identity and lifetime

### Q08.01 — Registration (original Q32)

Normal/script/unknown global; remapped mapper-local. Automatic construction registration or separate validated publication?

### Q08.02 — Name uniqueness (original Q33)

One global definition per name? What if a native/script definition arrives after unknown registration?

### Q08.03 — Ownership (original Q34)

Registry ownership, shared ownership or borrowed definitions? Static versus dynamic lifetime?

### Q08.04 — Unregistration/replacement (original Q35)

Allow removal or replacement on engine shutdown, plugin unload or refinement? Existing object guarantees?

### Q08.05 — Unknown refinement (original Q36)

Mutate or create immutable revisions? Do existing objects benefit automatically?

### Q08.06 — Unknown name collisions (original Q37)

Different files with same unknown name: mapping, namespaces, rejection or other?

### Q08.07 — Script identity (original Q38)

Globally unique name or engine/environment identity? Same name in multiple engines?

### Q08.08 — Remapped identity (original Q44)

Object identity, mapper-local ID, version or combination? Persistent identity beyond mapper?

## Topic 09 — Remapped class definitions

### Q09.01 — Underlying definition (original Q42)

Always reference underlying CClassInfo or independent mapping? Support script/unknown targets?

### Q09.02 — Names (original Q43)

Expose historical name via common accessor and underlying name separately?

### Q09.03 — Completeness (original Q45)

Explicit complete exposed list or author differences then resolve exclusive effective definition?

### Q09.04 — Inheritance (original Q46)

Allow different apparent bases? Resolve remapped bases automatically?

### Q09.05 — Properties (original Q47)

Ordinary polymorphic descriptors or specialized mapping? Combine, split, synthesize and transform?

### Q09.06 — Methods (original Q48)

Historical/current/explicit-only methods? Does remapping govern scripting invocation?

### Q09.07 — Construction (original Q49)

Delegate, construct another class, initialize hidden properties or additional initialization?

### Q09.08 — Chaining (original Q50)

Allow remapped-to-remapped composition? Cycles, validation and authority?

### Q09.09 — Immutability (original Q51)

Freeze on installation? In-place mutation during operations or replace definitions?

### Q09.10 — Diagnostics (original Q70)

Expose historical names, native names or both? Configurable?

## Topic 10 — Compatibility mapper

### Q10.01 — Name and scope (original Q52)

CCompatibilityMapper or CRepresentationMapper? Historical compatibility only or general alternative representations?

### Q10.02 — Keys (original Q53)

Class name, class-info identity, native identity or other? Separate incoming name and outgoing identity lookup?

### Q10.03 — Multiplicity (original Q54)

One effective replacement per class or multiple alternatives with explicit selection?

### Q10.04 — Ownership (original Q55)

Own remaps, share immutable definitions, allow outliving mapper?

### Q10.05 — Composition (original Q56)

Compose general and title-specific mappings? Resolve conflicts how?

### Q10.06 — Mode ownership (original Q57)

Mapper, options, operation or independent policy? Reuse mapper across modes?

### Q10.07 — Codec overrides (original Q58)

Class, property, mapper or separate representation machinery? Precedence?

### Q10.08 — Other responsibilities (original Q59)

Keep resource catalogs and reconstruction observations with mapper or separate?

### Q10.09 — Mutation (original Q60)

Change mappings during operations or snapshot? Long-lived editor differences?

### Q10.10 — Serialization (original Q61)

Reflect/serialize mappers? Represent executable conversions and codecs how?

## Topic 11 — Subsystem integration

### Q11.01 — Property enumeration (original Q63)

Intrinsic by default and mapper-aware alternative, or explicit choice whenever active?

### Q11.02 — Editing (original Q64)

Consume effective class info/descriptors uniformly? Editor-specific capabilities?

### Q11.03 — Scripting (original Q65)

Expose mapped objects to scripts, including historical naming?

### Q11.04 — Operation state (original Q66)

Rename CContext to CSerializationSession or other? Remaining responsibilities?

### Q11.05 — Manifests (original Q69)

Describe effective definition only or intrinsic and remapped definitions?

### Q11.06 — Bootstrap (original Q73)

Owner settled ordinary class identity: static initialization and infallible access.
Remaining open source/linkage contract: may narrow result/diagnostic users be
required to link a small LO6RS foundation implementation and the memory
provider (but no application metadata schema)? The alternative retains the
current provider-free standalone header linkage and requires further separation
of foundational ABI from variable metadata. The scratch experiment and static
storage change are evidence, not approval. The request to continue after
sprint 30 did not settle the linkage question; sprint 31 preserves the existing
contract. Sprint 32 also preserves it; further implementation requests do not
approve a new linkage requirement. See [sprint 30](sprint-30.md),
[sprint 31](sprint-31.md) and [sprint 32](sprint-32.md).

## Topic 12 — Implementation and qualification

### Q12.01 — Sequence (original Q71)

Error infrastructure first then class info and mapper, or design interfaces jointly before implementation?

### Q12.02 — Transitional APIs (original Q72)

Temporary coexistence for small tested commits or coordinated replacement?

### Q12.03 — Build efficiency (original Q74)

Move implementation out of headers? Accept virtual dispatch to reduce templates and dependencies?

### Q12.04 — Acceptance (original Q75)

Equivalent diagnostics, absent disabled API, source-site throws, polymorphic consumption, isolated mappings and consistent editing/serialization; additional demonstrations?

Sprint 33 preserves Q11.06 and the existing narrow standalone source/linkage
contract. Owner's recommendation to prioritize high-density headers does not
approve a new mandatory linked foundation. See [sprint 33](sprint-33.md).

Sprint 34 retains Q11.06 without modification; try/catch prioritization is
not approval of new linkage. See [sprint 34](sprint-34.md).

Sprint 35 retains Q11.06 and the existing narrow linkage contract. See
[sprint 35](sprint-35.md).
