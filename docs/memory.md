# Memory management and link-time providers

LO6RS has one allocation protocol for its allocator-aware storage. The consuming
program supplies its implementation. There is no runtime registration, weak
symbol, library-specific CMake selection flag, or `LO6RS_TRACK_ALLOCATIONS`
configuration. The protocol is available during native class registration,
before `main()`, and during static destruction. Allocation diagnostics are a
policy of the provider, not a memory tracker imposed by LO6RS.

This is an implemented, tested integration mechanism, **not** a claim that every
allocation made by C++ standard-library types, user code, or an external SDK
is automatically intercepted. See [allocation boundaries](#allocation-boundaries).

Programs registering classes also supply the separate [metadata contract](metadata-contract.md). Memory-only clients and clients using only narrow native value descriptors without class registration do not need it.

## Contents

- [The simplest integration](#the-simplest-integration)
- [Supplying your own provider](#supplying-your-own-provider)
- [Standard C++ allocation adapters](#standard-c-allocation-adapters)
- [Type-erased values](#type-erased-values)
- [Allocation boundaries](#allocation-boundaries)
- [PMR interoperability and strings](#pmr-interoperability-and-strings)
- [Verification and troubleshooting](#verification-and-troubleshooting)

## The simplest integration

In exactly one `.cpp` file of your application, at global scope:

```cpp
#include <lo6rs/memory.hpp>
LO6RS_DEFINE_DEFAULT_ALLOCATOR()
```

The macro defines two ordinary, non-inline externally linked functions. They
use the standard global C++ allocation functions (including the aligned forms
when needed). They ignore the source location and do not maintain tracking
records. No provider is silently added by the `lo6rs::core` CMake target, the
installed package or any optional adapter. LO6RS's own test programs and
examples supply this macro through an explicit test/example fixture.

A simple standalone program can expand the macro in its main source file, as
in [quickstart.md](quickstart.md). A larger program can put it in `memory.cpp`.
Never expand it in a header that is included by several translation units. If a
program uses the allocation protocol and omits the provider, the link fails;
including two ordinary provider definitions also fails. The negative linkage
tests cover both mistakes. In particular, adding this header alone does not
implicitly install a default implementation.

## Supplying your own provider

Omit the convenience macro and define the following functions with the exact
signatures declared in `<lo6rs/memory.hpp>`:

| Function | Contract |
|---|---|
| `lo6rs::memory::allocate(bytes, alignment, location)` | Return non-null storage of at least `bytes` bytes, aligned to `alignment`, or throw (normally `std::bad_alloc`). A zero-byte request still returns deallocatable non-null storage. Alignment is a valid, nonzero power of two. The optional location at call sites defaults to `std::source_location::current()`. |
| `lo6rs::memory::deallocate(p, bytes, alignment)` | Nonthrowing; free the matching allocation with its original byte count and alignment. A null pointer is a no-op. Do not assume the pointer is the address of a particular C++ object. |

The provider owns the allocation policy, including what to do on exhaustion,
whether to record diagnostic information, and how to store such records. It
must remain callable throughout the lifetime of every allocation. The provider
must not call back into LO6RS to initialize a tracker which itself uses the
same tracker. If there is concurrent use by the application, the provider must
implement its own appropriate synchronization; LO6RS's core is not generally
thread-safe.

Here is a complete example of a custom provider in a separate translation unit.
It forwards storage requests to the standard heap, and prints the allocation
site as a demonstration of the diagnostic interface. It is not a general
leak tracker. In a real game, substitute the application's own heap and
tracking implementation. This example does not replace global `new`/`delete`.

`memory_provider.cpp`:

<!-- lo6rs-example: custom_provider -->

```cpp
#include <lo6rs/memory.hpp>
#include <cstdio>

namespace lo6rs::memory {
void* allocate(std::size_t bytes, std::size_t alignment,
               std::source_location location) {
    auto* allocation_ptr = default_allocate(bytes, alignment);
    std::fprintf(stderr, "%s:%u allocated %zu bytes\n",
                 location.file_name(), static_cast<unsigned>(location.line()), bytes);
    return allocation_ptr;
}
void deallocate(void* allocation_ptr, std::size_t bytes, std::size_t alignment) noexcept {
    default_deallocate(allocation_ptr, bytes, alignment);
}
}
```

`consumer.cpp` (the identical file is used with either provider):

<!-- lo6rs-example: memory_consumer -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <iostream>
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

struct CActor : lo6rs::CObject {
    lo6rs::memory::Vector<int> m_scores{1, 2};
    LO6RS_DECLARE_CLASS(CActor, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Actor")
    LO6RS_PROPERTY_NAMED(m_scores, "scores", "Scores",
        lo6rs::sequence_type<int, lo6rs::memory::CAllocator<int>>(
            lo6rs::integer_type<int>()));
LO6RS_END_CLASS()

int main() {
    // Class registration has already used the selected provider.
    auto actor_ptr = lo6rs::memory::make_shared<CActor>();
    actor_ptr->m_scores.push_back(3);
    std::cout << actor_ptr->m_scores.size() << '\n';
    return actor_ptr->m_scores.size() == 3 ? 0 : 1;
}
```

`default_provider.cpp` (alternative to `memory_provider.cpp`):

<!-- lo6rs-example: default_provider -->

```cpp
#include <lo6rs/memory.hpp>
LO6RS_DEFINE_DEFAULT_ALLOCATOR()
```

With a C++20 compiler, compile the caller once and link it twice. The following
commands are Unix-style examples; keep outputs in a generated build directory.

```sh
mkdir -p build/memory-example
c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include -c consumer.cpp -o build/memory-example/consumer.o
c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include -c memory_provider.cpp -o build/memory-example/custom.o
c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include -c default_provider.cpp -o build/memory-example/default.o
c++ build/memory-example/consumer.o build/memory-example/custom.o -o build/memory-example/custom
c++ build/memory-example/consumer.o build/memory-example/default.o -o build/memory-example/default
./build/memory-example/custom
./build/memory-example/default
```

With CMake, add *one* provider source (or an application-owned object target
containing the definitions) to the final program, and link `lo6rs::core` as usual.
The definitions have the same C++ signature in every configuration. LO6RS may
remain header-only or acquire ordinary `.cpp` implementations without changing
this contract. Shared-library/DLL symbol visibility and resolution need separate
platform-specific integration; the currently supported consumption model is
source embedding or headers in the final program.

### First use and teardown

The linked functions are available without calling an initialization API. If
an application memory manager needs construction, a function-local static
accessor is a natural way to initialize it on first use, even during native
reflection startup. Do not rely on the dynamic initialization order of an
unrelated global object. Static local initialization is synchronized by the
language, but it is not a general synchronization mechanism for later calls.
Recursive entry into the same static initializer is invalid. A bootstrap heap,
fixed storage or constant-initialized state can avoid allocator recursion.

The manager must outlive static registries, descriptor weak references,
thread-local storage and all other objects using it. For example, a manager with
trivially destructible process-lifetime bookkeeping can remain usable during
static teardown. Do not destroy a backing heap merely because `main` returned.
If a leak report is produced before static teardown completes, expected live
registries may still appear in it. The custom provider in
[`tests/memory/provider.cpp`](../tests/memory/provider.cpp) demonstrates a
first-use state with bounded bootstrap records, exact pairing checks and
allocation-failure injection. Its fixed capacity is a test-fixture constraint,
not a limitation of the LO6RS interface.

### Tracking versus production

`std::source_location` is part of the invariant provider interface, regardless
of optimization level. It carries source file, line, function and column when
available. Direct protocol calls capture the caller's location; container
allocation normally captures a location inside an allocator adapter or the
standard library, and class-specific allocation captures its forwarding site.
Those locations are intentionally acceptable diagnostic attribution. No extra
per-container location field is needed. The linked provider can retain the
location for each live allocation if desired.

A production provider simply ignores the location and does not build tracking
records, locks or tracking branches. The same caller objects can link against
that provider without recompiling. Link-time optimization (LTO) may eliminate
unused source-location arguments and strings, especially for the default
provider, but ISO C++ does not guarantee this. Without LTO the call and metadata
may remain. The library does **not** guarantee a zero-overhead binary or removal
of filenames from debug information; inspect the desired optimized toolchain
and executable. The allocation protocol itself is unchanged by `NDEBUG`.

A controlled Linux GCC 14.2 / Clang 17 experiment used a caller with a unique
allocation-site filename and line, compiled once with `-O2 -flto`, then linked
against each provider (Clang using LLD). The diagnostic executable reported the
site correctly; `strings` found the distinctive filename in that executable
but not in the default-provider executable. The probe used an external consumer
of the allocated storage to prevent elimination of the entire allocation.
This is an observed result for that small probe, not a whole-library binary
size or production overhead guarantee.

## Standard C++ allocation adapters

| API in `lo6rs::memory` | Use |
|---|---|
| `CAllocator<T>` | Stateless standard-conforming allocator, including rebinding by `std::allocator_traits`. All instances are interchangeable because the linked provider never changes. |
| `String` | `std::basic_string<char, std::char_traits<char>, CAllocator<char>>`; stateless provider-backed character storage, normal copy/move semantics. |
| `resource()` | Borrow the program-lifetime `std::pmr::memory_resource*` forwarding to the linked provider. No global PMR default change. |
| `Vector<T>`, `Map<K,V,...>`, `Set<T,...>`, `UnorderedMap<K,V,...>`, `UnorderedSet<T,...>` | Ordinary STL containers using this allocator. These are type aliases, not custom collection implementations. |
| `make_shared<T>(args...)` | Uses `std::allocate_shared` to allocate object and control block through the provider. Returns normal `std::shared_ptr<T>`. |
| `share(std::unique_ptr<T>)` | Transfer a default-deleter unique pointer into a normal shared pointer with an allocator-aware control block. Existing object's original deletion behavior is preserved; allocation failure destroys the transferred object. |
| `make_unique<T>(args...)`, `UniquePtr<T>` | Exact-type ownership, with a deleter that calls the destructor and passes the exact original byte count/alignment to the provider. Constructor failure releases storage. Do not convert this deleter to a polymorphic base or to `std::default_delete`. |
| `CAllocated` | Class-specific scalar allocation/deallocation forwarding for types that require the ordinary `std::unique_ptr<T>` deletion contract. Inherited by `CObject`, class metadata and opaque generic data. It is not a polymorphic ownership base in its own right. |

`CAllocator<T>` validates multiplication before allocating `n * sizeof(T)`
bytes; oversized requests throw `std::bad_array_new_length`. Rebinding for
node-based containers, over-aligned types, zero-size requests, throwing
constructors, weak ownership, and provider allocation failures are tested.
Do not manually `delete` storage returned by `CAllocator<T>::allocate` or
`memory::allocate`; use the matching deallocator, with objects destroyed as
appropriate. Conversely, do not pass arbitrary external pointers to the
provider.

Existing reflected `std::vector<T>` members remain valid. To use a
provider-aware vector, declare `memory::Vector<T>` and use
`sequence_type<T, memory::CAllocator<T>>(element_descriptor)`, as in the example.
This is a distinct native type from `std::vector<T>`; reflection checks that
actual type. The vector codec and sequence descriptor accept default-constructible,
always-equal allocator types, and preserve the same file representation. Stateful
allocators requiring propagation/selection are not supported by this generic
sequence descriptor. Ordinary application-defined types and allocator choices
remain permissible with appropriate custom codecs and descriptors.

### Native object ownership

The ordinary scalar `new T`/`delete` pair for `CObject` subclasses without custom
class-specific allocation uses the linked provider. `CClassInfo::create` and
unknown-object factories still return standard `std::unique_ptr<CObject>`;
virtual destruction reaches the matching class-specific deallocation. A native
subclass that overrides allocation must provide compatible deallocation too.
Avoid explicitly bypassing class allocation with `::new` and then deleting
through the class's default delete. Placement construction into caller-owned
storage is supported; destroy it without deallocating caller-owned storage.

An important detail is that over-aligned scalar allocation through `CAllocated`
reserves an aligned size prefix. This lets the unsized aligned delete (including
a throwing constructor's cleanup) supply the exact original bytes/alignment to
the provider. Thus the provider may see a larger allocation and a different
base address than the native object's address. This prefix is allocation-pairing
machinery, **not** tracking metadata, and is present even with the default
provider. The ordinary unaligned scalar path uses sized class deletion without
a prefix. The mixin does not add class-specific array or nothrow allocation
overloads; do not use it as a general replacement for every C++ `new` form.
Use ordinary throwing scalar factories or the allocator-aware smart-pointer
helpers for the covered paths.

`std::make_shared<T>` does not use a class-specific scalar `operator new`;
use `memory::make_shared<T>` when you want its allocation routed explicitly.
A resource loader still returns the original `std::unique_ptr<T>` type. For
non-reflected payloads, the loader controls allocation and matching deletion;
LO6RS does not silently change their deleters. An application may choose the
`CAllocated` mixin for a non-reflected payload that uses scalar new/delete, or
its own paired allocator. Retaining an index still does not load a payload.

## Type-erased values

Include `<lo6rs/memory/any.hpp>` (also included by `<lo6rs/memory.hpp>`)
for `lo6rs::memory::any`, `any_cast`, `make_any`, and `bad_any_cast`.
In the standard backend these names are aliases/using-declarations for the
standard-library facilities. The temporary MSVC backend wraps `boost::any`,
providing the same names, pointer/reference/value casts, empty/reset/swap,
copy/move, type queries, emplacement and factories. Bad casts still throw
`std::bad_any_cast`. The header needs neither an allocation nor a metadata
provider. Use the LO6RS names in all LO6RS-facing code: native `std::any` is
not interchangeable with the Boost-backed type. See [backend selection](build.md#type-erased-value-backend).

The Boost adapter implements emplacement by constructing a temporary and
moving (or copying) it into Boost.Any. Unlike genuine in-place construction,
this may perform an additional move/copy and may propagate its exception.
Neither backend routes its own payload allocation through the LO6RS provider.

## Allocation boundaries

The following coverage describes the current implementation, not aspirations.

| Path | Current handling |
|---|---|
| Class/type descriptors, class registry, lifetime tokens, native reflected scalar factory objects | Provider-backed class allocation, allocator-aware collections and shared allocation |
| Catalog/list entries and name hash tables, purge scratch structures, retained setter guards | Provider-aware storage including the owned `CName` strings and lookup keys; native payload loader retains its ownership contract |
| Graph identity maps, nodes, worklists, context maps, serializer staging and layout maps | Provider-aware collections; graph and editor-created shared control blocks use `share` |
| Editor registry, navigation and history, metadata snapshot nodes/maps, scripting session storage | Provider-aware principal ownership and working containers |
| Localization key sets and translation maps | Provider-aware containers, source text, optional context and stored translations; public translated `std::string` results, `CTranslationEntry` translation strings and some provenance/file temporaries remain native C++. |
| Allocator-aware reflected strings and PMR containers | `memory::String`, explicitly bound `std::pmr::string` and `std::pmr::vector<T>` (including nested PMR-aware elements); built-in string codecs fill managed character buffers directly. |
| Preserved opaque fields and layout | Provider-backed token spellings, keys, original class names, schema/order strings, preserved headers, whitespace and child/property containers. Native format callbacks and rendered string results can still use ordinary strings. |
| Duktape adapter and Duktape heap | Provider-aware C++ state and explicit Duktape allocation/reallocation/free callbacks for each heap. Callbacks use an aligned size prefix, copy on reallocation, and translate allocation failure to a null result without throwing across the C ABI. |
| Ordinary `std::string`, `memory::any` (standard or Boost backend), `std::function`, standard streams, standard exceptions and filesystem internals | Their own allocation behavior. Some do not accept an allocator at all. |
| Remaining ordinary STL containers in public results, native fields, callbacks and parts of library storage | Standard allocator unless explicitly using `memory::CAllocator`; no transparent injection of allocator template arguments |
| Qt/ncurses/ImGui and arbitrary third-party libraries | SDK- or application-specific mechanisms; no universal SDK heap interception is claimed. |

The application can use both a linked custom LO6RS provider and its own
program-wide replacement global C++ allocation functions to route remaining
ordinary C++ allocations to a common underlying memory manager. Implement the
required standard forms and their failure/alignment semantics. This is an
application decision, not a LO6RS requirement. If the global replacements
forward to the same heap, **do not** implement that heap in terms of
`memory::default_allocate` or global `operator new`, which would recurse.
Source attribution for ordinary C++ allocations going through global replacements
is necessarily more limited. C allocation and SDK callbacks still need their
own supported hooks. The default provider uses global C++ allocation, so an
application that already supplies correct global replacements can simply expand
the macro and continue using those replacements.

Further migration of library-owned storage and optional SDK heap integration
remain separate work; this is not a reason to replace all native strings,
callbacks or user property types with LO6RS-specific wrappers. Nor does the
protocol itself provide a memory-tracking implementation. See [roadmap.md](roadmap.md) for remaining work.

## PMR interoperability and strings

`memory::resource()` returns a borrowed pointer to one process-lifetime
`std::pmr::memory_resource` which forwards byte counts and alignments to the
same link-selected allocation provider. It is initialized on first use in
static storage, needs no heap allocation for the adapter itself, and remains
valid through static destruction. The resource compares equal to itself; do
not delete it. No call to `std::pmr::set_default_resource()` is made by LO6RS.
The provider still needs to be safe during startup and teardown.

Here is a complete program using both standard allocator interfaces:

<!-- lo6rs-example: pmr_strings -->

```cpp
#include <lo6rs/memory.hpp>
#include <memory_resource>
#include <string>
#include <vector>
#include <stdexcept>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()

int main() {
    // All dynamic character storage is allocated by the linked provider.
    lo6rs::memory::String title(256, 'x');
    std::pmr::string text(256, 'y', lo6rs::memory::resource());

    // Uses-allocator construction propagates the resource into each string.
    std::pmr::vector<std::pmr::string> labels(lo6rs::memory::resource());
    labels.emplace_back(256, 'z');
    if (labels.front().get_allocator().resource() != lo6rs::memory::resource())
        throw std::runtime_error("unexpected allocation resource");

    // Explicit allocator on copy: the implicit PMR copy constructor may use
    // the current process-wide default resource instead of the source's.
    auto copy = std::pmr::string(text, text.get_allocator());
    if (copy != text || title.size() != 256)
        throw std::runtime_error("unexpected string value");
}
```

To use a custom provider, remove the default macro and link your own two
provider definitions, exactly as above. PMR does not introduce another
allocator selection mechanism. The C++ standard `memory_resource` interface
has no source-location parameter, so diagnostics normally attribute these
requests to LO6RS's PMR forwarding function rather than the initiating PMR
container operation. A pool or `std::pmr::monotonic_buffer_resource` may use
`memory::resource()` upstream; the provider then tracks the backing blocks,
not each pooled suballocation. A pool must outlive its clients. None is
installed automatically.

### Reflected strings and serialization

A plain `std::string` remains a valid native type (`string_type()`). Its
allocator is fixed in its type; setting the PMR default does **not** redirect
plain `std::string`. Use the standard `memory::String` alias (no stateful
resource pointer) or explicitly construct `std::pmr::string` with the provider
resource. For example:

<!-- lo6rs-example: reflected_strings -->

```cpp
#include <lo6rs/lo6rs.hpp>
LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

struct CCaption : lo6rs::CObject {
    lo6rs::memory::String m_title;
    std::pmr::string m_body{lo6rs::memory::resource()};
    LO6RS_DECLARE_CLASS(CCaption, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CCaption, "Caption", "Caption")
    LO6RS_PROPERTY_NAMED(m_title, "title", "Title", lo6rs::value_type<lo6rs::memory::String>());
    LO6RS_PROPERTY_NAMED(m_body, "body", "Body", lo6rs::value_type<std::pmr::string>());
LO6RS_END_CLASS()

int main() {
    CCaption a, b;
    a.m_title.assign(256, 't');
    a.m_body.assign(256, 'b');
    std::stringstream bytes;
    auto& format = lo6rs::serialization::format<lo6rs::serialization::CText>();
    lo6rs::serialization::write_object(bytes, a, format);
    lo6rs::serialization::read_object_strict(bytes, b, format);
    return a.m_title == b.m_title && a.m_body == b.m_body ? 0 : 1;
}
```

Both allocator-aware string types have the same built-in Text, Binary and
Wire encoding as `std::string`, including length limits, embedded nulls,
and escaping. Built-in readers fill the managed storage directly. Custom
formats use their existing `CCodec<std::string,F>` (including explicit
specializations) with a native-string temporary on read and write; specialize `CCodec` for your managed string
if a custom format needs another representation or wants to avoid that
allocation. Direct codec reads of `std::pmr::string` and reflection-created
PMR string snapshots choose LO6RS's resource explicitly. Assigning a decoded
or edited value preserves the native destination's existing resource. The
engine-neutral scripting bridge recognizes all three types and retains its
ordinary `std::string` script-value boundary.

**Copy and lifetime caveats:** A normal `std::pmr::string` copy constructor
may use the process-wide default resource, including copies of a PMR string
inside `std::any` made outside the explicit reflected snapshot path. The
allocator in a destination PMR string is not propagated by assignment.
Use `memory::String` when all copies should unconditionally use the linked
provider and no runtime resource choice is necessary. The standard PMR vector
specialization is supported by `sequence_type<T, std::pmr::polymorphic_allocator<T>>`
and the normal `CCodec` dispatch. A decoded vector or reflected snapshot is
created with the provider; descriptor reads stage into the destination's
allocator before swapping, and editor composition uses the provider for its
working vector. Nested allocator-aware elements inherit their container's
resource by the standard PMR construction protocol. For example:

```cpp
using Texts = std::pmr::vector<std::pmr::string>;
Texts texts{lo6rs::memory::resource()};
texts.emplace_back(300, 'x');
auto descriptor = lo6rs::sequence_type<
    std::pmr::string, std::pmr::polymorphic_allocator<std::pmr::string>>(
        lo6rs::value_type<std::pmr::string>());
```

Application-created `std::any` copies and arbitrary aggregate types can still
invoke the standard PMR copy/default-resource rules. General non-PMR stateful
allocators are not automatically given a resource-selection policy. Do not
swap containers with unequal non-propagating allocators.

`CLocalizedString` now owns its source and optional context as `memory::String`
values; `source()` and `context()` return const references to those types.
The constructor accepts string views and copies them; no borrowed input
lifetime is retained. Language packs own stored translations through the
provider as well. `translate()` still returns an ordinary `std::string`, and
the serialized key/translation representation is unchanged. See
[localization.md](localization.md) for the accessor migration note.

Reflection `CName::m_programmatic` and `CName::m_human` now own `memory::String`
values, constructed from string views; resource/class catalog lookup keys
use the same allocator. Preserved `CGenericValue::m_spelling`, `CGenericProperty`
keys and header spellings, `CGenericData` schema/order/class-name/format text,
and `CObjectLayout` text and keys also use provider-backed storage. Their
collections use provider-aware containers. This preserves serialization
representations while changing source-level member types: use
`std::string_view(name.m_human)` for borrowed text, `std::string(name.m_human)`
for an ordinary owning copy, and `auto` or the documented `memory::Vector`
for generic field collections. `CGenericProperty` and `CFieldLayout` accept
string views and copy their text. Native format callbacks and public
ordinary-string results are unchanged. Some other storage, including graph
identities/bodies, metadata snapshot display strings, editor identifiers,
provenance and internal temporaries, still uses ordinary strings.
Neither the adapter nor an allocator-aware container changes allocation
inside `std::any`, `std::function`, or other non-allocator-aware types. A
stateless managed string also avoids unnecessary PMR virtual dispatch and
resource state when the linked provider is the only allocator needed. The
application remains free to supply ordinary global new/delete replacements
for native allocations; LO6RS does not require or install them.

## Verification and troubleshooting

Use the [GNU Make launcher](build.md#gnu-make-launcher-recommended), for example
`make test CTEST_ARGS='-R memory'`. The dedicated tests exercise startup use,
source attribution, exact pointer/size/alignment pairing, rebind and container
ownership, zero/overflow requests, over-aligned objects and throwing
constructors, weak/shared ownership, control-block failure, native catalog
lifetime, injected failures during insertion and editing, and reflected
allocator-aware sequences across all configured illustrative formats. The
same-caller fixture builds one object file (including a pre-main PMR string) and links two providers. The PMR suite (`tests/memory/pmr.cpp`) checks provider ownership of long strings, nested propagation, alignment/zero requests, failure and truncation, unchanged global defaults, pools, all three format encodings, custom format compatibility, reflection, editing, localization and scripting; provider-backed reflected names and opaque metadata; PMR sequence round-trips, nested string editing, and preservation of the destination resource. Negative
build tests reject missing or duplicate provider definitions. The independent
source-consumer test selects both default and custom providers in different
executables, including adapter heap attribution when Duktape is enabled.

- Undefined `lo6rs::memory::allocate` or `deallocate`: add exactly one provider
  implementation to the final target.
- Duplicate provider symbols: remove either the macro or the custom provider,
  and check whether several translation units expanded the macro.
- Recursion during startup: inspect bootstrap allocations, global replacements
  and any logging/container use inside the provider.
- Invalid free or size mismatch: check that matching allocation/deletion forms
  were used, including custom derived classes, aligned storage and external
  resource payloads. The provider receives its own allocation base, not
  necessarily an object address.
- Unattributed standard-library allocations: consult the boundaries above; an
  ordinary `std::allocator` or type-erased value does not automatically use the
  scoped LO6RS protocol.

See [testing.md](testing.md) and [status.md](status.md) for verification scope;
not every compiler/platform or production optimization configuration has been
exercised.
