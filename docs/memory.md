# Memory management and link-time providers

LORRS has one allocation protocol for its allocator-aware storage. The consuming
program supplies its implementation. There is no runtime registration, weak
symbol, library-specific CMake selection flag, or `LORRS_TRACK_ALLOCATIONS`
configuration. The protocol is available during native class registration,
before `main()`, and during static destruction. Allocation diagnostics are a
policy of the provider, not a memory tracker imposed by LORRS.

This is an implemented, tested integration mechanism, **not** a claim that every
allocation made by C++ standard-library types, user code, or an external SDK
is automatically intercepted. See [allocation boundaries](#allocation-boundaries).

## The simplest integration

In exactly one `.cpp` file of your application, at global scope:

```cpp
#include <lorrs/memory.hpp>
LORRS_DEFINE_DEFAULT_ALLOCATOR()
```

The macro defines two ordinary, non-inline externally linked functions. They
use the standard global C++ allocation functions (including the aligned forms
when needed). They ignore the source location and do not maintain tracking
records. No provider is silently added by the `lorrs::core` CMake target, the
installed package or any optional adapter. LORRS's own test programs and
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
signatures declared in `<lorrs/memory.hpp>`:

| Function | Contract |
|---|---|
| `lorrs::memory::allocate(bytes, alignment, location)` | Return non-null storage of at least `bytes` bytes, aligned to `alignment`, or throw (normally `std::bad_alloc`). A zero-byte request still returns deallocatable non-null storage. Alignment is a valid, nonzero power of two. The optional location at call sites defaults to `std::source_location::current()`. |
| `lorrs::memory::deallocate(p, bytes, alignment)` | Nonthrowing; free the matching allocation with its original byte count and alignment. A null pointer is a no-op. Do not assume the pointer is the address of a particular C++ object. |

The provider owns the allocation policy, including what to do on exhaustion,
whether to record diagnostic information, and how to store such records. It
must remain callable throughout the lifetime of every allocation. The provider
must not call back into LORRS to initialize a tracker which itself uses the
same tracker. If there is concurrent use by the application, the provider must
implement its own appropriate synchronization; LORRS's core is not generally
thread-safe.

Here is a complete example of a custom provider in a separate translation unit.
It forwards storage requests to the standard heap, and prints the allocation
site as a demonstration of the diagnostic interface. It is not a general
leak tracker. In a real game, substitute the application's own heap and
tracking implementation. This example does not replace global `new`/`delete`.

`memory_provider.cpp`:

```cpp
#include <lorrs/memory.hpp>
#include <cstdio>

namespace lorrs::memory {
void* allocate(std::size_t bytes, std::size_t alignment,
               std::source_location location) {
    auto* p = default_allocate(bytes, alignment);
    std::fprintf(stderr, "%s:%u allocated %zu bytes\n",
                 location.file_name(), static_cast<unsigned>(location.line()), bytes);
    return p;
}
void deallocate(void* p, std::size_t bytes, std::size_t alignment) noexcept {
    default_deallocate(p, bytes, alignment);
}
}
```

`consumer.cpp` (the identical file is used with either provider):

```cpp
#include <lorrs/lorrs.hpp>
#include <iostream>

struct Actor : lorrs::CObject {
    lorrs::memory::Vector<int> scores{1, 2};
    LORRS_DECLARE_CLASS(Actor, lorrs::CObject);
};
LORRS_BEGIN_CLASS(Actor, "Actor")
    LORRS_PROPERTY(scores, "Scores",
        lorrs::sequence_type<int, lorrs::memory::Allocator<int>>(
            lorrs::integer_type<int>()));
LORRS_END_CLASS()

int main() {
    // Class registration has already used the selected provider.
    auto actor = lorrs::memory::make_shared<Actor>();
    actor->scores.push_back(3);
    std::cout << actor->scores.size() << '\n';
    return actor->scores.size() == 3 ? 0 : 1;
}
```

`default_provider.cpp` (alternative to `memory_provider.cpp`):

```cpp
#include <lorrs/memory.hpp>
LORRS_DEFINE_DEFAULT_ALLOCATOR()
```

With a C++20 compiler, compile the caller once and link it twice. The following
commands are Unix-style examples; keep outputs in a generated build directory.

```sh
mkdir -p build/memory-example
c++ -std=c++20 -Iinclude -c consumer.cpp -o build/memory-example/consumer.o
c++ -std=c++20 -Iinclude -c memory_provider.cpp -o build/memory-example/custom.o
c++ -std=c++20 -Iinclude -c default_provider.cpp -o build/memory-example/default.o
c++ build/memory-example/consumer.o build/memory-example/custom.o -o build/memory-example/custom
c++ build/memory-example/consumer.o build/memory-example/default.o -o build/memory-example/default
./build/memory-example/custom
./build/memory-example/default
```

With CMake, add *one* provider source (or an application-owned object target
containing the definitions) to the final program, and link `lorrs::core` as usual.
The definitions have the same C++ signature in every configuration. LORRS may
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
not a limitation of the LORRS interface.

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

| API in `lorrs::memory` | Use |
|---|---|
| `Allocator<T>` | Stateless standard-conforming allocator, including rebinding by `std::allocator_traits`. All instances are interchangeable because the linked provider never changes. |
| `Vector<T>`, `Map<K,V,...>`, `Set<T,...>`, `UnorderedMap<K,V,...>`, `UnorderedSet<T,...>` | Ordinary STL containers using this allocator. These are type aliases, not custom collection implementations. |
| `make_shared<T>(args...)` | Uses `std::allocate_shared` to allocate object and control block through the provider. Returns normal `std::shared_ptr<T>`. |
| `share(std::unique_ptr<T>)` | Transfer a default-deleter unique pointer into a normal shared pointer with an allocator-aware control block. Existing object's original deletion behavior is preserved; allocation failure destroys the transferred object. |
| `make_unique<T>(args...)`, `UniquePtr<T>` | Exact-type ownership, with a deleter that calls the destructor and passes the exact original byte count/alignment to the provider. Constructor failure releases storage. Do not convert this deleter to a polymorphic base or to `std::default_delete`. |
| `Allocated` | Class-specific scalar allocation/deallocation forwarding for types that require the ordinary `std::unique_ptr<T>` deletion contract. Inherited by `CObject`, class metadata and opaque generic data. It is not a polymorphic ownership base in its own right. |

`Allocator<T>` validates multiplication before allocating `n * sizeof(T)`
bytes; oversized requests throw `std::bad_array_new_length`. Rebinding for
node-based containers, over-aligned types, zero-size requests, throwing
constructors, weak ownership, and provider allocation failures are tested.
Do not manually `delete` storage returned by `Allocator<T>::allocate` or
`memory::allocate`; use the matching deallocator, with objects destroyed as
appropriate. Conversely, do not pass arbitrary external pointers to the
provider.

Existing reflected `std::vector<T>` members remain valid. To use a
provider-aware vector, declare `memory::Vector<T>` and use
`sequence_type<T, memory::Allocator<T>>(element_descriptor)`, as in the example.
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

An important detail is that over-aligned scalar allocation through `Allocated`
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
LORRS does not silently change their deleters. An application may choose the
`Allocated` mixin for a non-reflected payload that uses scalar new/delete, or
its own paired allocator. Retaining an index still does not load a payload.

## Allocation boundaries

The following coverage describes the current implementation, not aspirations.

| Path | Current handling |
|---|---|
| Class/type descriptors, class registry, lifetime tokens, native reflected scalar factory objects | Provider-backed class allocation, allocator-aware collections and shared allocation |
| Catalog/list entries and name hash tables, purge scratch structures, retained setter guards | Provider-aware storage; native payload loader retains its ownership contract |
| Graph identity maps, nodes, worklists, context maps, serializer staging and layout maps | Provider-aware collections; graph and editor-created shared control blocks use `share` |
| Editor registry, navigation and history, metadata snapshot nodes/maps, scripting session storage | Provider-aware principal ownership and working containers |
| Localization key sets and translation maps | Provider-aware containers; contained native string allocations remain ordinary C++ |
| Duktape adapter and Duktape heap | Provider-aware C++ state and explicit Duktape allocation/reallocation/free callbacks for each heap. Callbacks use an aligned size prefix, copy on reallocation, and translate allocation failure to a null result without throwing across the C ABI. |
| Ordinary `std::string`, `std::any`, `std::function`, standard streams, standard exceptions and filesystem internals | Their own standard C++ allocation behavior. Some do not accept an allocator at all. |
| Remaining ordinary STL containers in public results, native fields, callbacks and parts of library storage | Standard allocator unless explicitly using `memory::Allocator`; no transparent injection of allocator template arguments |
| Qt/ncurses/ImGui and arbitrary third-party libraries | SDK- or application-specific mechanisms; no universal SDK heap interception is claimed. |

The application can use both a linked custom LORRS provider and its own
program-wide replacement global C++ allocation functions to route remaining
ordinary C++ allocations to a common underlying memory manager. Implement the
required standard forms and their failure/alignment semantics. This is an
application decision, not a LORRS requirement. If the global replacements
forward to the same heap, **do not** implement that heap in terms of
`memory::default_allocate` or global `operator new`, which would recurse.
Source attribution for ordinary C++ allocations going through global replacements
is necessarily more limited. C allocation and SDK callbacks still need their
own supported hooks. The default provider uses global C++ allocation, so an
application that already supplies correct global replacements can simply expand
the macro and continue using those replacements.

Further migration of library-owned storage and optional SDK heap integration
remain separate work; this is not a reason to replace all native strings,
callbacks or user property types with LORRS-specific wrappers. Nor does the
protocol itself provide a general `std::pmr::memory_resource` adapter or a
memory-tracking implementation. See [roadmap.md](roadmap.md) for remaining work.

## Potential PMR interoperability (not implemented)

A standard `std::pmr::memory_resource` adapter could forward byte counts and
alignments to the existing link-selected provider. Applications could explicitly
supply that resource to `std::pmr::polymorphic_allocator` and PMR containers,
without changing the provider contract or selecting a different allocator at
runtime. LORRS should not change the process-wide PMR default as a side effect
of initialization; that remains an application decision. An adapter intended for
pre-main use would also have to remain valid throughout static destruction.

PMR's uses-allocator construction can propagate a resource into nested
allocator-aware values such as `std::pmr::vector<std::pmr::string>`. This does
not change the allocation behavior of ordinary `std::string`, `std::any` or
`std::function`. Allocator-aware string support and migration of library-owned
storage would be separate work. Container copying, assignment and swapping need
particular care with different PMR resources; a copy can select the current
default resource instead of retaining the source's resource.

PMR is complementary to the current stateless allocator, which does not need a
per-instance resource pointer or virtual resource dispatch. A PMR adapter would
normally attribute allocations to its forwarding function, since the standard
resource interface has no source-location parameter. Standard pool/monotonic
resources could use the provider-backed resource upstream, but the provider
would then see backing blocks rather than individual suballocations. No PMR
adapter or pool policy is claimed implemented at this checkpoint.

## Verification and troubleshooting

Use the [GNU Make launcher](build.md#gnu-make-launcher-recommended), for example
`make test CTEST_ARGS='-R memory'`. The dedicated tests exercise startup use,
source attribution, exact pointer/size/alignment pairing, rebind and container
ownership, zero/overflow requests, over-aligned objects and throwing
constructors, weak/shared ownership, control-block failure, native catalog
lifetime, injected failures during insertion and editing, and reflected
allocator-aware sequences across all configured illustrative formats. The
same-caller fixture builds one object file and links two providers. Negative
build tests reject missing or duplicate provider definitions. The independent
source-consumer test selects both default and custom providers in different
executables, including adapter heap attribution when Duktape is enabled.

- Undefined `lorrs::memory::allocate` or `deallocate`: add exactly one provider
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
  scoped LORRS protocol.

See [testing.md](testing.md) and [status.md](status.md) for verification scope;
not every compiler/platform or production optimization configuration has been
exercised.
