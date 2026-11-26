# Building, configuring and consuming LORRS

## Requirements

The core is a header-only C++20 library with no third-party dependencies. Optional adapters contribute C++ source files directly to the consuming target. No static or shared LORRS library artifact is required or produced for normal consumption. CMake 3.20+ is required for this repository's build/package/test machinery; GNU Make is an optional launcher. RTTI and exceptions are used; builds disabling either are not supported. The project version is 0.1.0, not a promise of stable API or file-format compatibility.

### GNU Make launcher (recommended)

Run from the repository root:

```sh
make             # configure and build using CMake
make test        # configure, build, and run CTest
make clean       # clean generated build outputs, retain CMake cache
```

The launcher does not compile C++ or implement a second dependency graph. CMake remains the build-system authority. The default build directory is `build`; use separate subdirectories for different compilers, configurations or features. The launcher rejects paths outside the relative `build/` tree and `..` components; this is a convenience check, not a sandbox for arbitrary command-line arguments or filesystem symlinks.

```sh
make test BUILD_DIR=build/gcc CONFIG=Debug JOBS=2 \
  CMAKE_ARGS='-DCMAKE_CXX_COMPILER=g++'
make test BUILD_DIR=build/release CONFIG=Release JOBS=2
make test BUILD_DIR=build/gcc CTEST_ARGS='-R ^contract.catalog.'
make list-tests BUILD_DIR=build/gcc
make install BUILD_DIR=build/core PREFIX="$HOME/.local" \
  CMAKE_ARGS='-DBUILD_TESTING=OFF -DLORRS_BUILD_EXAMPLES=OFF'
```

| Launcher variable | Default / purpose |
|---|---|
| `BUILD_DIR` | `build`; choose `build/<profile>` for separate caches |
| `CONFIG` | `Debug`; CMake build type and multi-config selection |
| `JOBS` | `2`; CMake build parallelism |
| `CMAKE_ARGS` | Additional configure flags such as `-D` or `-G` |
| `CTEST_ARGS` | Additional test filters or parallelism (empty means full suite) |
| `CMAKE`, `CTEST` | `cmake`, `ctest`; overridable command paths |
| `PREFIX` | `$HOME/.local`; explicit install destination for headers and CMake metadata |

CMake cache settings persist across invocations. Use a new profile for compiler/generator changes; supply the same feature options for reproducible configurations. `make help` lists launcher targets. `make clean` is a no-op if the selected cache does not exist. For a completely fresh configuration, remove only the chosen generated build directory yourself. GNU Make is not required for a native CMake consumer.

### Direct CMake (equivalent)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

These commands build the dependency-free configuration, tests and examples. On a multi-config generator (e.g. Visual Studio), use `cmake --build build --config Debug` and `ctest --test-dir build -C Debug --output-on-failure`; executable paths may include a configuration directory. These are intended portable build instructions, not evidence of native Windows or macOS testing.

## Options and optional adapters

| CMake option (default) | Effect / dependency |
|---|---|
| `BUILD_TESTING` (ON in standalone) | Standard top-level CTest switch; not imposed on a consuming parent project. |
| `LORRS_BUILD_TESTS` (ON standalone, OFF embedded) | Enable LORRS's test targets; standalone also respects `BUILD_TESTING`. Embedded testing requires the parent to enable CTest and installation support. |
| `LORRS_INSTALL` (ON standalone or when LORRS tests requested, OFF otherwise) | Generate header/core package installation rules; required for the installed-consumer test. |
| `LORRS_BUILD_EXAMPLES` (ON standalone, OFF embedded) | Build three demonstrations; also register demo tests when testing is enabled. |
| `LORRS_BUILD_BENCHMARKS` (OFF) | Build both resource purge benchmarks; when testing is enabled, register small correctness-only smoke runs. See [performance.md](performance.md). |
| `LORRS_COLLECT_LOCALIZATION` (OFF) | Enable source-string extraction in consumers of `lorrs::core`. |
| `LORRS_WITH_DUKTAPE` (OFF) | Expose `lorrs_duktape` source target; Duktape 2.x development headers and library. Experimental bridge, verified with available Linux runtime. |
| `LORRS_WITH_NCURSES` (OFF) | Expose `lorrs_ncurses` source target; curses headers and library. Unix tests require Python 3 and PTY support. |
| `LORRS_WITH_QT` (OFF) | Expose `lorrs_qt` source target; Qt 5 or 6 Widgets development SDK. Unverified in delivery environment; CTest uses offscreen Qt. |
| `LORRS_WITH_IMGUI` (OFF) | Expose `lorrs_imgui` source target; ImGui CMake target, pkg-config package, or headers/library. Unverified in delivery environment. Host supplies render loop. |
| `LORRS_DUKTAPE_DEBIAN_ABI` (OFF) | Explicit Linux fallback for missing headers with the tested Duktape 2.7 runtime ABI. |
| `LORRS_NCURSES_DEBIAN_ABI` (OFF) | Explicit Linux fallback for missing headers with the tested ncursesw 6 runtime ABI. |

Prefer normal SDK builds. ABI fallbacks are not portable substitutes for headers, and do not install dependencies. An explicitly requested but unavailable SDK causes configuration failure. The core does not choose a UI at build time; applications link desired adapters and inject a backend when creating a session. The optional targets are CMake interface targets with source files and SDK usage requirements; they are not exported in the installed package. Their names remain `lorrs_duktape`, `lorrs_ncurses`, `lorrs_qt` and `lorrs_imgui`.

## Matched Linux verification configurations

With normal Duktape/curses development SDKs installed, use the following options without the two Debian ABI flags. The recorded Linux environment had the corresponding runtimes, so the fallback flags were enabled there.

```sh
cmake -S . -B build/gcc -DCMAKE_CXX_COMPILER=g++ \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DLORRS_BUILD_EXAMPLES=ON \
  -DLORRS_WITH_DUKTAPE=ON -DLORRS_DUKTAPE_DEBIAN_ABI=ON \
  -DLORRS_WITH_NCURSES=ON -DLORRS_NCURSES_DEBIAN_ABI=ON
cmake -S . -B build/clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DLORRS_BUILD_EXAMPLES=ON \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DLORRS_WITH_DUKTAPE=ON -DLORRS_DUKTAPE_DEBIAN_ABI=ON \
  -DLORRS_WITH_NCURSES=ON -DLORRS_NCURSES_DEBIAN_ABI=ON
cmake --build build/gcc --parallel 2
cmake --build build/clang --parallel 2
ctest --test-dir build/gcc --output-on-failure
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build/clang --output-on-failure
```

See [testing.md](testing.md) for exact inventory comparison and [status.md](status.md) for recorded results. For Release verification, use new build directories with `-DCMAKE_BUILD_TYPE=Release` and the same feature options. Do not compare only aggregate counts; review tests missing from either build. GUI-enabled builds need separate verification with the actual SDKs.

## Consume the library

### From source

In an application CMake project, use the source checkout directly:

```cmake
cmake_minimum_required(VERSION 3.20)
project(my_game LANGUAGES CXX)

# Select only the optional SDK adapters your application uses.
set(LORRS_WITH_NCURSES ON)
# The following defaults are already OFF when embedded; explicit for clarity.
set(LORRS_BUILD_TESTS OFF)
set(LORRS_BUILD_EXAMPLES OFF)
set(LORRS_INSTALL OFF)
add_subdirectory(vendor/lorrs)

add_executable(my_game main.cpp memory.cpp)
target_link_libraries(my_game PRIVATE lorrs::core lorrs_ncurses)
# Only if the application provides a custom format-set header:
# target_include_directories(my_game PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/config")
# target_compile_definitions(my_game PRIVATE LORRS_FORMAT_CONFIG="game_formats.hpp")
```

The CMake `target_link_libraries` spelling here attaches **usage requirements**, not a LORRS binary. `lorrs::core` supplies headers and C++20 requirements. An optional adapter adds its `.cpp` to the consuming target, plus the SDK's include directories, compile definitions and link dependencies. The adapter is compiled with that target's compiler options, includes, preprocessor configuration, instrumentation and optimization. Dependencies such as the external ncurses or Duktape library may still be separately linked. Link each source-contributing adapter privately into the final application target (or a single application-owned component); do not propagate its sources through several intermediate targets that would compile the same definitions repeatedly. Test-only static archive fixtures verify the class-registration contract; they are not a way to build or distribute LORRS itself.

The embedded defaults leave the parent's tests, examples and install rules alone. To run LORRS's tests from an embedding build, explicitly enable `LORRS_BUILD_TESTS` and `LORRS_INSTALL` and enable CTest at the parent root. A standalone build remains the recommended way to run the full suite. For a simple core-only program, including headers and compiling with `-std=c++20 -I/path/to/lorrs/include` is sufficient. See [quickstart.md](quickstart.md) for complete examples.

### Application-owned memory management

The direct-source model is intentional: LORRS should use the host application's C++ build configuration and permit the host to supply its memory management, rather than require a separately compiled LORRS binary with an independent allocation ABI. The core already uses ordinary standard-library containers, `std::make_shared`, `std::make_unique` and ordinary C++ allocation. For example, an application can define its supported program-wide global `operator new`/`operator delete` replacements in `memory.cpp`. These must honor the C++ allocation contracts (including the required alignment, array, sized and nothrow forms as applicable), have correct lifetime from startup registration through static teardown, and use matching allocation/deallocation functions. LORRS does not supply or redefine these operators. The source-consumer integration test exercises ordinary application-provided replacement allocation and deallocation in the core and available Duktape C++ adapter.

**Boundary:** source embedding alone is not a general allocator-injection mechanism. An arbitrary project function such as `game_alloc` will not be called by standard-library allocators unless the application arranges that through supported replacements or a future explicit allocator policy. The current library does not offer an allocator template or `std::pmr::memory_resource` hook for every internal allocation. Class-specific allocation may not cover `make_shared` control blocks. C library allocations (`malloc`, `realloc`, etc.) inside Duktape, ncurses, Qt, ImGui, or other dependencies are subject to their own allocation APIs. No guarantee that every allocation is routed to a particular custom heap is made. Any broader per-resource/per-container allocator contract must be defined and tested separately; do not use unsafe token macros to redefine C++ keywords or STL allocation functions.

### Installed package

```sh
cmake -S . -B build/core -DBUILD_TESTING=OFF -DLORRS_BUILD_EXAMPLES=OFF
cmake --install build/core --prefix "$HOME/.local"
```

In a downstream `CMakeLists.txt`:

```cmake
find_package(lorrs 0.1 CONFIG REQUIRED)
target_link_libraries(my_application PRIVATE lorrs::core)
```

Add `-DCMAKE_PREFIX_PATH="$HOME/.local"` when configuring that consumer if needed. Installation exports headers, the core CMake target/config and license; optional adapter sources/targets are not installed/exported. The independent `lorrs_installed_consumer` test installs into a disposable prefix and builds and runs a separate consumer. Its scope is the dependency-free core.

## Program-wide configuration

All participating translation units **within the same final program** (including adapter sources) must use the same `LORRS_FORMAT_CONFIG` and localization extraction setting to avoid inconsistent inline/template definitions. Independent executables can select different configurations in the same CMake build. Format configuration selects a closed compile-time set, not a runtime plug-in. See [serialization.md](serialization.md#adding-a-format). The editor can select a readable format from that set at runtime. `LORRS_COLLECT_LOCALIZATION` is distinct from choosing an active language pack. See [localization.md](localization.md).

## Troubleshooting

- A reflected class missing from startup enumeration when linked from a static archive: retain its defining TU with `LORRS_LINK_CLASS` or equivalent; see [architecture.md](architecture.md).
- Compile/link failures for a custom value: ensure paired codecs for **every** configured format, and visible declarations/out-of-line definitions. For non-final polymorphic deserialization targets, ensure the typed unknown factory is defined.
- A missing SDK or Python error: install the requested dependency or explicitly select a reduced configuration for that run; do not count absent tests as passing.
- A resource reference default constructor fails: register index 0 before constructing non-nullable references, or choose a nullable descriptor. Catalogs must outlive their references.
