# Interlanguage Call Portability Layer (ILCPL)

ILCPL is an independent C++20 library under development for predictable,
bidirectional function calls between C++ and other programming languages.
It is currently developed in the LO6RS repository as an in-tree component,
not a separately distributed dependency. ILCPL does not depend on LO6RS or
its type system, allocation utilities, reflection, or serialization facilities.

**Status:** project foundation and design specification only. The native type
catalog, conversion and invocation machinery, object handles and scripting
bindings described in the design are not yet implemented in ILCPL. Existing
LO6RS invocation continues to use its existing implementation until migration.

## Build and test

Requires a C++20 compiler and CMake 3.20 or later. No external library or
scripting SDK is required for the current core or smoke test.

From this directory:

```sh
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

For an independent source consumer, add the directory and link the CMake
interface target:

```cmake
add_subdirectory(path/to/ILCPL)
target_link_libraries(my_application PRIVATE ilcpl::core)
```

The public include root is `include/`, and the namespace is `ilcpl`.
Standalone builds enable the project's tests by default. Embedded builds
leave them disabled by default; set `ILCPL_BUILD_TESTS=ON` and enable CTest
in the enclosing project to include them. Standalone builds also respect
CTest's `BUILD_TESTING` option. No installed package is provided yet.

## Design and development

- [Design contract](docs/design-contract.md): agreed requirements and boundaries.
- [Development roadmap](docs/roadmap.md): small, independently testable milestones.
- [Open design decisions](docs/design-decisions.md): provisional policies and deferred questions.

ILCPL's generic language bindings are intended to be optional reference
implementations. Applications should be able to supply their own bindings
without adopting any particular scripting engine. Core development begins with
engine-independent tests, followed by real SDK integration tests.

ILCPL is licensed under the [MIT License](LICENSE), copied from LO6RS.
