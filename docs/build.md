# Building, configuring and consuming LORRS

## Requirements

The core is a header-only C++20 library with no third-party dependencies. CMake 3.20+ is required for this repository's build/package/test machinery. RTTI and exceptions are used; builds disabling either are not supported. The project version is 0.1.0, not a promise of stable API or file-format compatibility.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

These commands build the dependency-free configuration, tests and examples. On a multi-config generator (e.g. Visual Studio), use `cmake --build build --config Debug` and `ctest --test-dir build -C Debug --output-on-failure`; executable paths may include a configuration directory. These are intended portable build instructions, not evidence of native Windows or macOS testing.

## Options and optional adapters

| CMake option (default) | Effect / dependency |
|---|---|
| `BUILD_TESTING` (ON) | Build/register tests, including intentional negative build contracts. |
| `LORRS_BUILD_EXAMPLES` (ON) | Build three demonstrations; also register demo tests when testing is enabled. |
| `LORRS_COLLECT_LOCALIZATION` (OFF) | Enable source-string extraction in consumers of `lorrs::core`. |
| `LORRS_WITH_DUKTAPE` (OFF) | Build `lorrs_duktape`; Duktape 2.x development headers and library. Experimental bridge, verified with available Linux runtime. |
| `LORRS_WITH_NCURSES` (OFF) | Build `lorrs_ncurses`; curses headers and library. Unix tests require Python 3 and PTY support. |
| `LORRS_WITH_QT` (OFF) | Build `lorrs_qt`; Qt 5 or 6 Widgets development SDK. Unverified in delivery environment; CTest uses offscreen Qt. |
| `LORRS_WITH_IMGUI` (OFF) | Build `lorrs_imgui`; ImGui CMake target, pkg-config package, or headers/library. Unverified in delivery environment. Host supplies render loop. |
| `LORRS_DUKTAPE_DEBIAN_ABI` (OFF) | Explicit Linux fallback for missing headers with the tested Duktape 2.7 runtime ABI. |
| `LORRS_NCURSES_DEBIAN_ABI` (OFF) | Explicit Linux fallback for missing headers with the tested ncursesw 6 runtime ABI. |

Prefer normal SDK builds. ABI fallbacks are not portable substitutes for headers, and do not install dependencies. An explicitly requested but unavailable SDK causes configuration failure. The core does not choose a UI at build time; applications link desired adapters and inject a backend when creating a session. The optional targets are source-built rather than exported in the installed package.

## Matched Linux verification configurations

With normal Duktape/curses development SDKs installed, use the following options without the two Debian ABI flags. The recorded Linux environment had the corresponding runtimes, so the fallback flags were enabled there.

```sh
cmake -S . -B build-gcc -DCMAKE_CXX_COMPILER=g++ \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DLORRS_BUILD_EXAMPLES=ON \
  -DLORRS_WITH_DUKTAPE=ON -DLORRS_DUKTAPE_DEBIAN_ABI=ON \
  -DLORRS_WITH_NCURSES=ON -DLORRS_NCURSES_DEBIAN_ABI=ON
cmake -S . -B build-clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DLORRS_BUILD_EXAMPLES=ON \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DLORRS_WITH_DUKTAPE=ON -DLORRS_DUKTAPE_DEBIAN_ABI=ON \
  -DLORRS_WITH_NCURSES=ON -DLORRS_NCURSES_DEBIAN_ABI=ON
cmake --build build-gcc --parallel 2
cmake --build build-clang --parallel 2
ctest --test-dir build-gcc --output-on-failure
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build-clang --output-on-failure
```

See [testing.md](testing.md) for exact inventory comparison and [status.md](status.md) for recorded results. For Release verification, use new build directories with `-DCMAKE_BUILD_TYPE=Release` and the same feature options. Do not compare only aggregate counts; review tests missing from either build. GUI-enabled builds need separate verification with the actual SDKs.

## Consume the library

### From source

In an application CMake project:

```cmake
add_subdirectory(path/to/lorrs)
target_link_libraries(my_application PRIVATE lorrs::core)
```

Set desired options before adding the subdirectory. For simple standalone core programs, including headers and compiling with `-std=c++20 -I/path/to/lorrs/include` is sufficient. See [quickstart.md](quickstart.md) for complete examples.

### Installed package

```sh
cmake -S . -B build-core -DBUILD_TESTING=OFF -DLORRS_BUILD_EXAMPLES=OFF
cmake --install build-core --prefix "$HOME/.local"
```

In a downstream `CMakeLists.txt`:

```cmake
find_package(lorrs 0.1 CONFIG REQUIRED)
target_link_libraries(my_application PRIVATE lorrs::core)
```

Add `-DCMAKE_PREFIX_PATH="$HOME/.local"` when configuring that consumer if needed. Installation exports headers, the core CMake target/config and license; optional adapter libraries are not installed/exported. The independent `lorrs_installed_consumer` test installs into a disposable prefix and builds and runs a separate consumer. Its scope is the dependency-free core.

## Program-wide configuration

All participating translation units (including adapter sources) must use the same `LORRS_FORMAT_CONFIG` and localization extraction setting to avoid inconsistent inline/template definitions. Format configuration selects a closed compile-time set, not a runtime plug-in. See [serialization.md](serialization.md#adding-a-format). The editor can select a readable format from that set at runtime. `LORRS_COLLECT_LOCALIZATION` is distinct from choosing an active language pack. See [localization.md](localization.md).

## Troubleshooting

- A reflected class missing from startup enumeration when linked from a static archive: retain its defining TU with `LORRS_LINK_CLASS` or equivalent; see [architecture.md](architecture.md).
- Compile/link failures for a custom value: ensure paired codecs for **every** configured format, and visible declarations/out-of-line definitions. For non-final polymorphic deserialization targets, ensure the typed unknown factory is defined.
- A missing SDK or Python error: install the requested dependency or explicitly select a reduced configuration for that run; do not count absent tests as passing.
- A resource reference default constructor fails: register index 0 before constructing non-nullable references, or choose a nullable descriptor. Catalogs must outlive their references.
