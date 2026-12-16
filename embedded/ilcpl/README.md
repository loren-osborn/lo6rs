# Interlanguage Call Portability Layer (ILCPL)

![ILCPL — interlocking blue and purple links connecting C++ and other programming languages](docs/images/ilcpl-logo.png)

[![ILCPL line coverage][badge-ilcpl-coverage]][link-ilcpl-coverage]

[badge-ilcpl-coverage]: https://raw.githubusercontent.com/loren-osborn/lo6rs/coverage-publication/ilcpl.svg
[link-ilcpl-coverage]: https://github.com/loren-osborn/lo6rs/blob/coverage-publication/ilcpl.md

ILCPL is an independent C++20 library under development for predictable,
bidirectional function calls between C++ and other programming languages.
It is currently developed in the LO6RS repository as an in-tree component,
not a separately distributed dependency. ILCPL does not depend on LO6RS or
its type system, allocation utilities, reflection, or serialization facilities.

**Status:** Initial native invocation (Phase B) and LO6RS integration (Phase D)
are complete. Native handles, explicit base conversions, member functions,
constructors, reverse calls, registered enum signatures and the initial Node/V8
binding are implemented. Independent Lua and Duktape reference bindings and
advanced native object semantics remain Phase C work; LO6RS already exercises
all three engines through its application adapters. See the roadmap for the
precise qualification boundary.

The badge displays line coverage from ILCPL's own source in the parent
Debug job. Click it for the highlighted source ZIP, measured revision and
GCC branch-record diagnostics. Branch percentages remain in the report,
not the badge: false indications of untested behavior from repeated and
unreachable compiler-generated records overwhelm the useful signal, making
the aggregate branch-record percentage effectively meaningless as a
test-quality metric. See [coverage reporting](https://github.com/loren-osborn/lo6rs/blob/main/docs/testing.md#coverage-and-serialization-fuzzing)
for measurement and artifact lifetime details.

## Build and test

Requires a C++20 compiler and CMake 3.20 or later. No external library or
scripting SDK is required for the core or its standalone unit tests. Optional
Node integration tests require a matching SDK.

From this directory:

```sh
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

For an independent source consumer, add the directory and link the CMake
interface target:

```cmake
add_subdirectory(path/to/ilcpl)
target_link_libraries(my_application PRIVATE ilcpl::core)
```

The public include root is `include/`, and the namespace is `ilcpl`.
Standalone builds enable the project's tests by default. Embedded builds
leave them disabled by default; set `ILCPL_BUILD_TESTS=ON` and enable CTest
in the enclosing project to include them. Standalone builds also respect
CTest's `BUILD_TESTING` option. Standalone tests include an isolated CMake
build-contract test. The nested test compiles representative targets and
checks full test registration without rebuilding the entire unit suite twice.
Set `ILCPL_BUILD_CONTRACT_TESTS=OFF` for a fast unit-only run.
Use `-DILCPL_WARNINGS_AS_ERRORS=ON` for the strict CI warning policy (`/WX`
on MSVC, `-Werror` on GCC/Clang). The default is `OFF`; the option applies
only to project-owned development targets, including the isolated test builds,
not to consumers of `ilcpl::core`. The compiler-policy contract tests actual
fatal and nonfatal diagnostics and both runtime configurations.

The root `CMakeLists.txt` defines the independent core and its installation
contract; `cmake/tests.cmake` owns native and independent build tests,
`cmake/node.cmake` owns the optional Node binding, `cmake/compiler-policy.cmake`
owns private compiler switches, and `cmake/developer.cmake` owns maintenance
commands. These files are included in the ILCPL directory
scope. `tests/cmake/` verifies standalone, embedded and relocated installed
consumers without depending on LO6RS.

### Installed core consumers

Standalone builds also support an optional local installation of the core:

```sh
cmake -S . -B build -DILCPL_BUILD_TESTS=OFF
cmake --build build
cmake --install build --prefix /path/to/prefix
```

In a separate CMake project, with the prefix in `CMAKE_PREFIX_PATH`:

```cmake
find_package(ilcpl 0.1 CONFIG REQUIRED)
target_link_libraries(my_application PRIVATE ilcpl::core)
```

The package exports only the header-only C++20 core, with no SDK, test or
maintenance targets. Optional engine bindings remain source-built. The
installed package supports relocation with relative CMake install directories
and same-minor-version compatibility. `ILCPL_INSTALL` defaults to `ON` for
standalone builds and `OFF` for embedded builds. The independent build contract
also builds and runs a relocated installed consumer without RTTI or exceptions
on supported compilers. LO6RS installs the independent ILCPL core alongside
its own headers and resolves it through the installed package config. Ordinary
source embedding installs neither package unless requested.

## Developer maintenance

The core build needs neither clang-format nor Doxygen. To maintain the
source formatting and generate documentation, install the optional tools
and use the same target names as LO6RS:

```sh
cmake --build build --target format
cmake --build build --target format-check
cmake --build build --target doxygen
cmake --build build --target doxygen-markdown
```

The parent LO6RS targets also invoke these targets, including in builds
with tests disabled. See [reference generation](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/reference.md) for
version settings, output locations and the independent build contract.

See the [C++ naming conventions](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/naming-conventions.md) for the shared rules, compatibility mappings and qualification evidence.

## Native type identity

Include `<ilcpl/type_identity.hpp>` (also available through `<ilcpl/ilcpl.hpp>`):

```cpp
using Count = int;
static_assert(ilcpl::type_id<Count>() == ilcpl::type_id<int>());
static_assert(ilcpl::type_id<int>() != ilcpl::type_id<int&>());
```

`CTypeId` identifies an exact C++ type without RTTI, allocation or value
construction. See the [type identity contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/type-identity.md) for
semantics and limitations.

## Structural type registration

`CTypeCatalog` recursively registers pointer, reference and qualified types.
See the [structural type catalog contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/type-catalog.md) and
[canonical name lookup](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/type-names.md).

LO6RS also builds and runs the independent ILCPL tests when its own tests
are enabled; this does not link ILCPL into the LO6RS production target.

## Boundary values

`BoundaryValue` and `CNumericCapabilities` let bindings retain the source value
and describe type preferences independently of the numeric transport type.
See the [boundary values contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/boundary-values.md).

## Primitive conversions

`convert<T>()` and `CEnumDescriptor<E>` provide checked conversion results
with ranks and structured errors. See the [conversion contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/conversions.md).

## Native functions

`CFunction::bind` registers an ordinary free/static function and exposes its
checked neutral invocation interface. The [native function guide](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/native-functions.md)
explains registration, overload selection, ownership and the lightweight
prepared-call interface for application adapters.

## Overload resolution

`resolve_overload` and `invoke_overload` compare viable functions without
executing rejected candidates. `cast_native` allows checked explicit native
typing, including a type found by normalized name. See the
[overload resolution contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/overloads.md).

## Native object handles

`CObjectRegistry` and `CObjectHandle` support retained native objects, read-only
views and deferred destruction. See the [object handle contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/object-handles.md).

## Native methods and constructors

`CMethod` and `CConstructor` expose checked member calls and native object
construction. See the [native objects contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/native-objects.md).

## Native class interfaces

`CClass` groups named member overloads, property accessors and constructors
behind an introspectable native interface. See the [class contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/native-classes.md).

## Reverse calls and callbacks

`CCallableHandle`, `CCallableDirectory` and `CScriptFunction` provide retained
callables, named lookup and checked native-to-script calls. See the
[callable and error contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/callables.md).

## Shared application state

`CSharedState` lets cooperating bindings exchange retained native objects,
callables and primitive values. See the [shared state contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/shared-state.md).

## Optional Node/V8 binding

Build with `-DILCPL_WITH_NODE=ON` to enable the first real SDK reference
binding and its Node-API tests. See the [Node binding contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/node-binding.md)
for installation, scope and limitations. The core remains SDK-independent.

## Design and development

- [Design contract](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/design-contract.md): agreed requirements and boundaries.
- [Development roadmap](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/roadmap.md): small, independently testable milestones.
- [Open design decisions](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/design-decisions.md): provisional policies and deferred questions.

ILCPL's generic language bindings are intended to be optional reference
implementations. Applications should be able to supply their own bindings
without adopting any particular scripting engine. Core development begins with
engine-independent tests, followed by real SDK integration tests.

ILCPL is licensed under the [MIT License](LICENSE), copied from LO6RS.

Development follows the [shared C++ coding standard](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/coding-style.md),
identical to the LO6RS policy.

## Checked callable invocation

Include `<ilcpl/callables.hpp>`. For a neutral handle, call
`auto result = ilcpl::try_invoke_callable(handle, arguments);`.
On failure, `result.getError()` exposes the invocation code, optional argument
index, conversion category and an owned copy of any engine message. On success,
`result.value()` is an optional boundary value. An empty optional means a void
return. A populated optional containing CNull means an explicit null.

For an exact signature, `adapter.tryInvoke(args...)` returns a read-only
CValueOrError with an owned value, std::monostate for void, or a borrowed
std::reference_wrapper for reference returns. The caller must keep the referent
alive. A moved-from adapter reports INVALID_CALLABLE. With compiler exceptions
enabled, thrown callbacks report NATIVE_EXCEPTION. Direct operator() retains
the original adapter contract, including propagation of application exceptions
and the requirement for a live target. Without compiler exceptions, callbacks
must report failures explicitly. The ordinary CInvocationResult ABI remains
available. The standalone diagnostics require no LO6RS metadata or RTTI.
