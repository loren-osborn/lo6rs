# Shared C++ coding standard

This policy applies equally to LO6RS and ILCPL, including implementation,
public APIs, tests, examples and handwritten API documentation. ILCPL carries
an identical standalone copy in `ILCPL/docs/coding-style.md`. The existing
clang-format configuration governs layout; naming is a separate concern.

## Identifiers

| Category | Convention | Example |
| --- | --- | --- |
| Class, struct, union | `C` + PascalCase | `CObjectRegistry`, `CConversionResult` |
| Scoped enumeration type | PascalCase, no `C` | `ConversionError` |
| Enumerator | UPPER_SNAKE_CASE | `OUT_OF_RANGE` |
| Member function (including static) | lowerCamelCase | `registerType()`, `getInstance()` |
| Namespace or free function | lower_snake_case | `register_type()` |
| Local variable or parameter | lower_snake_case | `object_count` |
| Instance data member (any visibility) | `m_` + lowerCamelCase | `m_objectCount` |
| Static data member | `sm_` + lowerCamelCase | `sm_objectCount` |
| Pointer variable or parameter | `p` + PascalCase | `pObject` |
| Pointer instance member | `m_p` + PascalCase | `m_pObject` |
| Pointer static member | `sm_p` + PascalCase | `sm_pObject` |
| Named constant | UPPER_SNAKE_CASE | `MAX_COUNT` |
| Mutable namespace/global variable | `g_` + lowerCamelCase | `g_registry` |
| Mutable namespace/global pointer | `g_p` + PascalCase | `g_pRegistry` |
| Type alias, concept, template type parameter | PascalCase | `ObjectList`, `Serializable`, `ValueType` |
| Namespace, C++ filename | lower_snake_case | `object_registry.hpp` |
| Macro | Project-prefixed UPPER_SNAKE_CASE | `ILCPL_ENABLE_EXCEPTIONS` |

Use `C` on aggregate and encapsulated class types alike, independent of the
`class` or `struct` keyword. The same rule is applied to unions. Conventional
short template parameters such as `T` are fine. Avoid naming aliases after
implementation types unless that is their purpose. Avoid mutable globals when
possible. Named constants take precedence over scope and pointer prefixes;
ordinary static data members are not necessarily constants. The pointer rule
covers raw pointers, function pointers and standard unique/shared/weak smart
pointers. It does not cover references, iterators, handles, `std::function`,
or containers of pointers. Do not encode other native types in identifiers.

Required names and standard interoperability conventions override these rules:
`begin`, `end`, `size`, `value_type`, operators, allocator interfaces,
standard customization points, and third-party overrides are examples. Keep
these exceptions narrow and explain non-obvious ones. Do not rename external
SDK names. Preserve exact serialized, reflected, script-visible and wire
identifiers, including strings derived through preprocessor stringification.
Changing an internal C++ identifier must not change an external data contract.

## Error handling and portability

Structured error reporting is the primary interface. Both libraries must
support builds with compiler exceptions and RTTI disabled independently.
Optional throwing convenience methods, when implemented, are thin wrappers
that invoke the structured-result API and translate its error into an
exception retaining the structured information. They must not duplicate the
underlying operation or change its behavior. Prefer `tryInvoke()` for an
always-available result API and `invoke()` for its optional throwing wrapper
when introducing such a pair; do not rename existing methods as part of an
unrelated change of behavior. Use `noexcept` only where the contract can be
upheld, not as a synonym for result-based error reporting.

Use separate numeric 0/1 configuration macros `LO6RS_ENABLE_EXCEPTIONS` and
`ILCPL_ENABLE_EXCEPTIONS` for the optional APIs; embedded defaults should agree
with the parent unless explicitly configured otherwise. Reject enabling the
throwing API with compiler exceptions disabled, and propagate the configuration
consistently across translation units. This is the agreed design for future
implementation, not a claim that the convenience APIs exist today.

## Readability and validation

Prefer descriptive scoped enums to opaque Boolean flags, explicit ownership
and lifetime contracts, small cohesive functions, and comments explaining
invariants and intent. Document public interfaces and failure conditions.
Use test-driven development and keep behavioral changes separate from naming
changes. Maintain the pinned formatting and API reference generation checks.

The initial rename migration is staged by subsystem. Audit identifier uses,
macro stringification, fixtures and external names before each tranche. Update
handwritten documentation and regenerate both API reference trees using the
pinned tools. Run affected tests before and after each tranche, followed by the
complete compiler matrix before declaring the migration finished. Coverage is
informational, not an arbitrary percentage gate.

`.clang-tidy` provides an expanded advisory subset of the naming rules,
including instance/static members, constants, raw pointer parameters and
locals. It is not yet a complete policy checker: smart pointers, compound
member prefixes, standard-library interoperability exceptions, and actual
compiler-aware qualification require review and refinement. Never run blanket
auto-fixes on externally visible or stringified identifiers. Run the check with
an appropriate CMake compilation database, review the diagnostics, and migrate
by subsystem. No broad naming exceptions should silently exempt legacy code.

The parent CI formatting job requires the two copies of this policy and the
`.clang-tidy` configurations to match byte for byte. The naming checker
remains advisory until the remaining identifier migration is qualified.

The parent CI formatting job also runs `tools/scripts/check-public-type-names.py`
and its regression tests. The lexical guard checks literal class, struct and
union declarations and scoped enum names and values in the public headers,
implementation sources, examples, benchmarks and tests of both libraries. It
recognizes aligned declarations, `final`, specializations and explicit
unknown-object generation macro calls. It intentionally ignores preprocessor
directives and qualified external declarations; complex initializer expressions
and other macro-generated identifiers require compiler-aware review. The
`lo6rs::memory::any` compatibility type mirrors `std::any`. Two exact external
C ABI declaration exceptions are `_win_st` in the ncurses adapter and
`duk_hthread` in the Duktape ABI declarations. The guard is not a substitute for
compiler-aware checks of the remaining naming categories.

Use explicit named reflection macros when native and persistent spellings
differ. For example, `LO6RS_PROPERTY_NAMED(m_count, "count", "Count", type)`
preserves the programmatic field name rather than deriving it from the native
member spelling. Use the same persistent name when attaching property metadata.
