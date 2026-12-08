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
| Pointer local variable or parameter | lower_snake_case, optional `_ptr` | `data_ptr`, `ptr` |
| Boolean local variable or parameter | lower_snake_case, optional `_bool` | `is_valid` |
| String local variable or parameter | lower_snake_case, optional `_str` or `_cstr` | `value_str` |
| Pointer instance/static member | `m_` / `sm_`, optional `p` marker | `m_pObject` |
| Boolean instance/static member | `m_` / `sm_`, optional `b` marker | `m_bReady` |
| String instance/static member | `m_` / `sm_`, optional `s` marker | `m_sValue` |
| Named constant | UPPER_SNAKE_CASE | `MAX_COUNT` |
| Mutable namespace/global variable | `g_` + lowerCamelCase | `g_registry` |
| Mutable namespace/global pointer | `g_`, optional `p` marker | `g_pRegistry` |
| Mutable namespace/global Boolean | `g_`, optional `b` marker | `g_bIsValid` |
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
constant. Use the optional type markers `p`, `b` and `s` in camelCase variable
names, or `_ptr`, `_bool` and `_str` in snake_case locals and parameters,
only when they add semantic clarity. Omit redundant markers (`p_ptr`,
`ptr_ptr`, `ok_bool`, `is_valid_bool`). Prefer `ptr` to `p` outside a tight
loop or lambda, or use a descriptive role such as `data_ptr`. Predicates
usually convey their Boolean nature. For string-heavy code, `_cstr` may
identify a genuinely NUL-terminated C string where that distinction matters;
`char*` alone does not imply termination. Prefer `cstr` to `cs` unless the
meaning is glaringly obvious. Scope prefixes `m_`, `sm_` and `g_` remain
required. Prefer more descriptive names for long-lived or widely scoped
variables. There is no length-based exemption or requirement. A base name
of up to five characters (excluding scope and type markers, including digits
and underscores) is merely a useful cleanup search heuristic. Judge individual
declarations and uses in context, not solely their spelling.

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
Do not add type markers for other native types. String markers may describe
string objects, views or genuine C strings, but not arbitrary character buffers.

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

`.clang-tidy` provides an advisory spelling and scope check; it does not
require pointer suffixes. The compiler-derived audit validates recognized
explicit type markers and casing, but missing or redundant designations are
not mechanical violations. It cannot prove C-string termination or determine
semantic clarity. Review candidates in context and never run blanket auto-fixes
on externally visible or stringified identifiers.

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
candidate findings exit 1. The audit checks canonical pointer, Boolean and string types,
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
