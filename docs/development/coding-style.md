# Shared C++ coding standard

This policy applies equally to LO6RS and ILCPL, including implementation,
public APIs, tests, examples and handwritten API documentation. ILCPL carries
an identical standalone copy in `embedded/ilcpl/docs/coding-style.md`. The existing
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
| Pointer local variable or parameter | lower_snake_case + `_ptr` | `source_object_ptr` |
| Boolean local variable or parameter | lower_snake_case + `_bool` | `is_valid_bool` |
| Pointer instance member | `m_p` + PascalCase | `m_pObject` |
| Pointer static member | `sm_p` + PascalCase | `sm_pObject` |
| Boolean instance member | `m_b` + PascalCase | `m_bIsValid` |
| Boolean static member | `sm_b` + PascalCase | `sm_bIsValid` |
| Named constant | UPPER_SNAKE_CASE | `MAX_COUNT` |
| Mutable namespace/global variable | `g_` + lowerCamelCase | `g_registry` |
| Mutable namespace/global pointer | `g_p` + PascalCase | `g_pRegistry` |
| Mutable namespace/global Boolean | `g_b` + PascalCase | `g_bIsValid` |
| Type alias, concept, template type parameter | PascalCase | `ObjectList`, `Serializable`, `ValueType` |
| Namespace, C++ filename | lower_snake_case | `object_registry.hpp` |
| Macro | Project-prefixed UPPER_SNAKE_CASE | `ILCPL_ENABLE_EXCEPTIONS` |

Use `C` on aggregate and encapsulated class types alike, independent of the
`class` or `struct` keyword. The same rule is applied to unions. Conventional
short template parameters such as `T` are fine. Avoid naming aliases after
implementation types unless that is their purpose. Avoid mutable globals when
possible. Named constants take precedence over scope and pointer prefixes;
ordinary static data members are not necessarily constants. A runtime local
`const bool` or pointer is still an ordinary local, not automatically a named
constant. The only type markers are `C` for class/struct/union names, `p` for
pointers and `b` for Booleans in the camelCase variable conventions. In
snake_case local and parameter names use `_ptr` or `_bool` instead of a type
prefix. These pointer and Boolean type markers apply only to variable base
names containing more than four characters. Count letters, digits and
underscores in the base name, excluding scope prefixes and the type marker
itself. For names of one through four characters omit the type marker:
`int* src`, `bool flag`, `int* a_12`, `int* m_data`, `bool sm_ok`,
`int* g_v123`. At five characters the ordinary rules apply:
`int* value_ptr`, `bool ready_bool`, `int* m_pValue`, `bool m_bReady`.
Existing identifier spelling and casing rules still apply.
Retain the scope prefixes `m_`, `sm_` and `g_` for members and globals.
The exception does not change class names, named constants, or other naming
categories. For pointer and Boolean members/globals, the audit interprets
`p` or `b` immediately followed by an uppercase letter as a type marker.

The pointer rule covers raw pointers, function pointers and standard
unique/shared/weak smart pointers (including aliases and deduced types). The
Boolean rule covers `bool`, including cv-qualified values and Boolean
references. Apply only one type marker, for the outermost meaningful type:
`bool* flag_ptr`, `bool& flag_bool`, `std::shared_ptr<bool> flag_ptr` and
`bool* m_pFlag`, never `flag_bool_ptr` or `m_pbFlag`. Non-Boolean references,
iterators, non-pointer handle wrappers, `std::function`, optional values and
containers (including
`std::vector<bool>`) do not acquire type markers from their contents. Functions
and methods never acquire Hungarian notation, regardless of their result type.
Named constants and enumerators use UPPER_SNAKE_CASE without type markers.
Do not add string markers (`s`/`_str`) or markers for other native types.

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

For naming changes, audit identifier uses,
macro stringification, fixtures and external names before each tranche. Update
handwritten documentation and regenerate both API reference trees using the
pinned tools. Run affected tests before and after each tranche, followed by the
complete compiler matrix before declaring the migration finished. Coverage is
informational, not an arbitrary percentage gate.

`.clang-tidy` provides an expanded advisory subset of the naming rules,
including instance/static members, constants, and raw pointer parameters and
locals with the `_ptr` suffix (short unmarked names are exempted by an ignored
regex). The compiler-derived audit checks both missing and unnecessary type
markers at the four/five-character boundary. clang-tidy alone does not diagnose all
unnecessary short-name markers. It is not yet a complete policy checker:
Boolean markers, smart pointers, compound member prefixes, standard-library
interoperability exceptions, and actual compiler-aware qualification require
review and refinement. Never run blanket
auto-fixes on externally visible or stringified identifiers. Run the check with
an appropriate CMake compilation database, review the diagnostics, and migrate
by subsystem. No broad naming exceptions should silently exempt legacy code.

The parent CI formatting job requires the two copies of this policy and the
`.clang-tidy` configurations to match byte for byte. The naming checker
remains advisory until the remaining identifier migration is qualified.

The parent CI formatting job also runs `tools/scripts/check-public-type-names.py`
and its regression tests. The lexical guard checks project-prefixed macro definitions, literal class, struct and
union declarations and scoped enum names and values in the public headers,
implementation sources, examples, benchmarks and tests of both libraries, as
well as fenced C++ examples in handwritten Markdown documentation. Generated
API reference trees are excluded from the Markdown scan. It
recognizes aligned declarations, `final`, specializations and explicit
unknown-object generation macro calls. Its declaration scan intentionally ignores preprocessor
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

For a reproducible compiler-derived candidate inventory, configure with
`-DCMAKE_EXPORT_COMPILE_COMMANDS=ON` and run:

```sh
python tools/scripts/audit-type-markers.py \
    --compile-commands build/compile_commands.json \
    --libclang /path/to/libclang.so \
    --resource-dir "$(clang++ -print-resource-dir)" > naming-audit.tsv
```

Use a libclang version compatible with the Clang compilation flags and SDK.
`--match 'tests/*'` restricts source files; repeat it for additional globs.
Distinct compile configurations for a source are kept, and duplicate findings
are combined. Exit status 2 means an incomplete audit (including failed
translation-unit parses or no selected commands). `--fail-on-findings` makes
candidate findings exit 1. The audit checks canonical pointer/Boolean types,
scope names, ordinary local names, method/free-function names and aliases.
It is advisory: compile-time constant classification uses the declaration
extent and source context, including multiline and shared declarations. File-scope
variables use the global naming rules. The narrowly reviewed standard traits,
external ABI names, compatibility callbacks and macro aliases are suppressed
by exact source path, semantic owner, spelling and declaration category;
`--include-exceptions` includes those findings for review. Additional external
overrides, dependent templates, macro expansions and absent SDK configurations
still need review. It never rewrites
source. The pure rule tests run in CI; set `LIBCLANG_PATH` to exercise the
optional live compiler integration test as well.

For managed resources with an owner callback, prefer
`LO6RS_SET_RESOURCE_WITH_CALLBACK(m_model, next, onModelChanging)` and
`LO6RS_RESOURCE_PROPERTY_NAMED_WITH_CALLBACK(m_model, "model", "Model", onModelChanging)`.
An explicit callback must exist; the historical token-pasted optional callback
remains supported for interoperability and its dedicated compatibility test.
