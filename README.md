# LORRS

List-Oriented Rich Resource Reflection and Retention System (also affectionately LORRRRS). An independent C++20 library prototype for native-object reflection, semantic types, list references, stream serialization, graph editing and scripting. No original Velocity source or assets are included.

## Build and test

Requires CMake 3.20+, a C++20 compiler and a standard library. The core is header-oriented, has no third-party dependency, and is exposed as `lorrs::core` to CMake consumers. From a clone:

```sh
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/lorrs_demo
./build/lorrs_demo --legacy
./build/lorrs_demo --editor stream
./build/lorrs_graph_demo
./build/lorrs_graph_demo --inspect
./build/lorrs_catalog_demo
```

Use `-DLORRS_COLLECT_LOCALIZATION=ON` for editor-build translation extraction. Use `-DBUILD_TESTING=OFF` or `-DLORRS_BUILD_EXAMPLES=OFF` to omit those targets. With a multi-config generator use `--config Debug` and `ctest -C Debug` and the corresponding executable directory. Optional adapters are built separately:

| CMake option | Dependency | Adapter |
|---|---|---|
| `LORRS_WITH_DUKTAPE=ON` | Duktape 2.x SDK | `lorrs_duktape` |
| `LORRS_WITH_NCURSES=ON` | curses SDK; Python 3 for Unix integration tests | `lorrs_ncurses` |
| `LORRS_WITH_QT=ON` | Qt 5 or 6 Widgets SDK | `lorrs_qt` (experimental) |
| `LORRS_WITH_IMGUI=ON` | Dear ImGui headers/library | `lorrs_imgui` (experimental) |

For the tested Linux container only, explicit `LORRS_DUKTAPE_DEBIAN_ABI=ON` and `LORRS_NCURSES_DEBIAN_ABI=ON` opt into minimal declarations for the installed Debian runtime libraries without SDK headers. Prefer normal SDK builds elsewhere. These flags are not needed for the core.

## Install the dependency-free core

```sh
cmake -S . -B build-core -DBUILD_TESTING=OFF -DLORRS_BUILD_EXAMPLES=OFF
cmake --install build-core --prefix "$HOME/.local"
```

In a downstream CMake project, use `find_package(lorrs 0.1 CONFIG REQUIRED)` and `target_link_libraries(your_target PRIVATE lorrs::core)`. Supply `-DCMAKE_PREFIX_PATH="$HOME/.local"` if the installation is not found automatically. The installed core is header-only; optional toolkit and scripting adapters are still built from source. The independent `lorrs_installed_consumer` test verifies package discovery and a reflected round trip from a temporary installation prefix.

## Start here

```cpp
#include <lorrs/lorrs.hpp>
struct Actor : lorrs::CObject {
    int health = 75;
    int damage(int amount) { return health -= amount; }
    LORRS_DECLARE_CLASS(Actor, lorrs::CObject);
};
LORRS_BEGIN_CLASS(Actor, "Actor")
    LORRS_PROPERTY(health, "Current Health", lorrs::integer_type<int>(0,100));
    LORRS_METHOD(damage, "Take Damage", lorrs::integer_type<int>(),
                 lorrs::integer_type<int>(0,100));
LORRS_END_CLASS()
```

`health` is a normal C++ member. The metadata references it via a compiler-checked member pointer; its semantic type includes bounds that apply at reflected boundaries. The macro captures the programmer name and the supplied human name is used in readable serialization and editing. Native code is not forced to go through reflection.

```cpp
Actor a;
std::stringstream stream;
lorrs::serialization::write_object(stream, a,
    lorrs::serialization::format<lorrs::serialization::Text>());
Actor b;
lorrs::serialization::read_object(stream, b,
    lorrs::serialization::format<lorrs::serialization::Text>());
```

See the complete built/tested [`examples/demo.cpp`](examples/demo.cpp) for custom value types, inherited properties, historical names, model catalogs, cooperative object references, all three stream formats, resource eviction and optional JavaScript/GUI use. The built/tested [`examples/graph.cpp`](examples/graph.cpp) demonstrates automatic graph reconstruction, reference identity, graph navigation and read-only metadata inspection. The test files are also executable examples. This is a substantial development baseline, not a claim of historical Velocity file compatibility or a finished production library.

The current resource API is demonstrated by [`examples/catalog.cpp`](examples/catalog.cpp): startup discovery, managed resource indices, shared object collections, demand loading, dependency-ordered explicit purge, and localized display strings. Optional `<lorrs/filesystem_catalog.hpp>` provides deterministic directory discovery with application-supplied naming and lazy decoders; see [catalogs.md](docs/catalogs.md). The earlier `ResourceManager` examples remain for compatibility and do not implement the newer retention semantics.

## Documentation

- [Architecture, registration, types and lists](docs/architecture.md)
- [Serialization, compatibility and custom formats](docs/serialization.md)
- [Current resource catalogs and retention](docs/catalogs.md)
- [Legacy resource-manager API](docs/resources.md)
- [Localization and extraction](docs/localization.md)
- [Agreed design specification](docs/design-decisions-2026-11-25.md)
- [Object editing and JavaScript](docs/editor-scripting.md)
- [TDD, build contracts and verification](docs/testing.md)
- [Implemented scope and outstanding work](docs/status.md)

## Development

Start a capability with a failing test, make it pass with the smallest useful change, then refactor while the suite stays green. Negative compilation/link tests are successful tests only when the intended build failure is observed. No intentionally failing development checkpoint is committed. Keep core toolkit-independent; format configuration is a compile-time program contract, not a GUI switch.

The project uses the MIT License (see [LICENSE](LICENSE)). Third-party dependencies remain subject to their own terms; no license for third-party proprietary code or assets is implied.
