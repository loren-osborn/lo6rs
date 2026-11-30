# The List Oriented Rich Resource Reflection Retention Revision and Reconstruction System for C++

![The List Oriented Rich Resource Reflection Retention Revision and Reconstruction System for C++ — six circular arrows surrounding three stacked squares](docs/images/lo6rs-hero.png)

Six R’s, hence **LO6RS** (formal acronym: LORRRRRRS).

An independent C++20 library for native-object reflection, semantic types, serialization, list-oriented resource management and graph editing. Ordinary native members remain ordinary C++; resource identities are named, with retention independent of payload loading. The dependency-free core is accompanied by optional UI and scripting adapters.

**Development status:** advanced alpha toward the initial 0.1.0 release, with provisional APIs and file formats. The supplied formats are illustrative, not verified Velocity formats. No original Velocity source or assets are included. See [current status](docs/status.md) for verified functionality and limitations.

## Build and try it

Requires a C++20 compiler and CMake 3.20+. GNU Make is the optional repository launcher.

```sh
make test
./build/lo6rs_catalog_demo
./build/lo6rs_graph_demo
./build/lo6rs_demo
```

These commands automatically discover available scripting SDKs on a fresh standalone build, with all generated build files under `build/`. Missing SDKs skip their tests; explicit OFF selects an engine-free build. Skipped tests include enabling instructions (see [scripting SDK setup](docs/build.md#enable-scripting-adapters-on-macos-homebrew)). The core is header-only and optional adapters compile directly into their consuming target; LO6RS does not require a separate library binary. Every consuming program supplies one allocation provider: expand `LO6RS_DEFINE_DEFAULT_ALLOCATOR()` in one `.cpp` file or define the custom allocation functions. The same provider supports `memory::String`, standard allocator adapters and a borrowed `std::pmr::memory_resource` via `memory::resource()`. Programs using reflection also supply one [consumer metadata contract](docs/metadata-contract.md), e.g. `LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()` in one `.cpp` file. See [memory management](docs/memory.md) for the link-time contract and allocation boundaries. See [build and consumption](docs/build.md) for direct CMake commands, source embedding, application-owned memory management, SDK options, installing `lo6rs::core`, and matched GCC/Clang verification.

## Start here

- [Quick start](docs/quickstart.md): two tested complete programs showing reflection, X-macro virtual extension points, automatic native bridges, strict stream reconstruction, validated editing, lazy resource loading and explicit purge.
- [Documentation index](docs/index.md): current guides, source map and header/API map.
- [`examples/catalog.cpp`](examples/catalog.cpp): integrated example using the current resource catalog API.
- [`examples/graph.cpp`](examples/graph.cpp): object identity and graph navigation.
- [`examples/demo.cpp`](examples/demo.cpp): custom codecs, historical schemas, optional adapters and retaining resource indices.
- [ALife](examples/alife/README.md): seeded artificial-life environments, inline baselines, self-contained graph saves, named prototypes and paused object editing (`make alife`).

## Development

[Agreed design decisions](docs/design-decisions-2026-11-25.md) specify the intended library, including not-yet-implemented requirements. [Current status](docs/status.md) and the [roadmap](docs/roadmap.md) distinguish implemented capabilities, partial features, external blockers, deferred work and unresolved decisions. [Testing and contributing](docs/testing.md) explains the TDD workflow and durable test conventions; [verification history](docs/verification-history.md) retains earlier checkpoint evidence.

The core remains toolkit-independent; optional adapters are injected at startup. New behavior is driven by a failing regression test, followed by a green implementation and refactoring. Characterization tests of existing behavior are welcome without artificial failures.

For contributor orientation, read the [source layout guide](docs/development/source-layout.md).
The optional [generated API reference](docs/reference.md) uses `make doxygen`
for local HTML/XML and `make doxygen-markdown` for GitHub-readable Markdown
when Doxygen and Python are installed.

The project uses the [MIT License](LICENSE). Third-party dependencies remain subject to their own licenses. No license for proprietary code/assets or guarantee of acceptance into ScummVM is implied.
