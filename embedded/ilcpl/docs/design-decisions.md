# Design decisions and deferred questions

The [design contract](design-contract.md) records agreed requirements. This
ledger preserves the original discussion numbering so that a later decision
can be tied to its motivating question. `Iterative` means that implementation
may begin without resolving every detail. `Deferred` means no initial feature
is required. Proposed policies are not silently promoted to requirements.

| # | Subject | Status and remaining work |
|---:|---|---|
| 1 | Descriptor names | Agreed provisionally; include CFunction and CConstructor. |
| 2 | Native type coverage | Iterative; extend structural representation through concrete tests. |
| 3 | Identity and normalized names | B1 implements exact template-based identity within one linked program, independent of RTTI and names. Recursive pointer/reference/cv registration is implemented in B2; B3 implements explicit leaf names and normalized pointer/reference/cv lookup. Cross-shared-library identity, aliases and extended grammar remain. No new dependency; any temporary dependency needs separate approval. |
| 4 | Automatic registration | Agreed; recursively register constituent types, without implicitly exposing members. |
| 5 | Boundary values | B4 implements direct primitive and enum values; defer void, undefined and omitted-argument details until required. |
| 6 | Numeric capabilities | B4 implements binding-provided category, signedness and optional width preferences without engine-specific core logic. |
| 7 | Numeric width preferences | Iterative; avoid unnecessary narrowing, prefer meaningful source widths, then conventional native widths. B7 uses source width or conventional int width for integer ties, and no default floating width. Equal rank and width ties remain ambiguous. |
| 8 | Integer conversion tolerance | Fixed configurable 1/256 agreed; inclusive boundary is the initial proposal. No magnitude scaling. |
| 9 | Other numeric conversions | Iterative; precision loss, special values, Boolean/enum semantics and range boundaries. |
| 10 | String grammar | Initial decimal grammar agreed; defer thousands separators and extended syntax. |
| 11 | Custom implicit conversions | Deferred; exposed constructors address the first use cases. |
| 12 | Conversion ranking | B7 compares per-argument rank, notation and width preferences without summing costs. Refine additional native types iteratively. |
| 13 | Inheritance and visibility | One scripting member per overload set agreed. Ordinary C++ hiding is the proposed default; decide explicitly exposed base overloads and qualified calls later. `ClassName__methodName` is a suggested binding spelling, not a shared API mandate. Qualified virtual base calls must preserve their intended nonvirtual semantics. |
| 14 | Default arguments | Agreed; reject ambiguous calls, not merely the presence of legal declarations. |
| 15 | Explicit native type selection | B7 supports checked explicit primitive casts by template type or runtime CTypeId; binding syntax remains deferred. |
| 16 | Handle identity | Agreed; globally unique non-reused IDs within a running instance; scope visibility separately. |
| 17 | Ownership and state | C1 implements owned/shared/explicitly invalidated borrowed handles and outermost-call collection. C7 provides opt-in shared values; real engine finalizers, cross-engine qualification and cycles remain. |
| 18 | Value/reference semantics | Preserve native semantics internally; advanced smart-pointer and move-only transfer deferred until required. |
| 19 | Mutable primitive references | C2 accepts native cell handles for mutable references; Node exposes arithmetic reference cells with a checked value property and typed factories. Other bindings and advanced ownership transfer remain. |
| 20 | Proxy reflection | C3 exposes exact-type class metadata, one method per overload group, properties and reserved read-only class fallback. Binding-specific reflection and inheritance remain. |
| 21 | Callable identity | C4 implements named directory lookup on every call and retained callable identities; Node captures rooted functions and late-bound receiver properties in C6; other engine bindings remain. |
| 22 | First-class callables | Agreed; distinguish callable wrappers from raw native function pointers. |
| 23 | Returns | Agreed; same general conversion policies as arguments; no return-type overload selection. |
| 24 | Fallback | Agreed in principle; base implementation for non-pure virtuals, reject incomplete pure-virtual implementations. LO6RS owns runtime-class policy. |
| 25 | Errors | C4/C5 use explicit typed results and engine-neutral error categories. Fixed native signatures require an explicit failure policy (permitted native exception, application fallback, or termination); no fabricated default. Node engine exception translation is verified in C6; other language bindings remain. |
| 26 | Execution | Single-threaded, synchronous; reentrancy as supported. Threading and async deferred. |
| 27 | Roadmap | Agreed with independent ILCPL separation; see the [roadmap](roadmap.md). |
| 28 | Enums and bitfields | Actual positioned native values only; no second ordinal. Refine sparse values, flag combinations and packed composition iteratively. |

## Additional separation decisions

- The project is named Interlanguage Call Portability Layer (`embedded/ilcpl/`), with
  namespace `ilcpl`. It has its own README, copied MIT license, build and tests.
- LO6RS will consume ILCPL as an embedded component, not an external dependency.
  Separate distribution remains deferred. The optional standalone core install
  exports `ilcpl::core`; embedded installation is opt-in and has no SDK dependency.
- Generic scripting binding interfaces and optional reference adapters belong
  to ILCPL; LO6RS-specific extensions belong in LO6RS.
- ILCPL cannot import LO6RS allocation or type-erasure facilities. Establish
  its own application-configurable facilities as real requirements emerge.
- Native type identities and textual names are separate from LO6RS wire names.
  See [LO6RS integration decisions](../../../docs/ilcpl-integration.md).

## B1 implementation decision

The type identity token is the address of a distinct inline template object for
each exact C++ type, hidden behind the equality-comparable `CTypeId` API. The
identity is not a name, persistent identifier, or cross-shared-library ABI
contract. No registration side effects occur at this stage; recursive
descriptor registration is B2. This is a deliberately narrow implementation
decision, not a change to the agreed requirements. Other deferred decisions
remain open and do not block B1.
