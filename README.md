# The List Oriented Rich Resource Reflection Retention Revision and Reconstruction System for C++

![The List Oriented Rich Resource Reflection Retention Revision and Reconstruction System for C++ — six circular arrows surrounding three stacked squares](docs/images/lo6rs-hero.png)

Six R’s, hence **LO6RS** (formal acronym: LORRRRRRS).

An independent C++20 library for native-object reflection, semantic types, serialization, list-oriented resource management and graph editing. Ordinary native members remain ordinary C++; resource identities are named, with retention independent of payload loading. The core is accompanied by optional UI and scripting adapters. MSVC builds temporarily use Boost.Any; other builds retain the dependency-free standard backend.

**Development status:** advanced alpha toward the initial 0.1.0 release, with provisional APIs and file formats. The supplied formats are illustrative, not verified Velocity formats. No original Velocity source or assets are included. See [current status](docs/status.md) for verified functionality and limitations.

## Build and try it

Requires a C++20 compiler and CMake 3.20+. GNU Make is the optional repository launcher.

```sh
make test
./build/lo6rs_catalog_demo
./build/lo6rs_graph_demo
./build/lo6rs_demo
```

On a fresh standalone build, CMake automatically discovers optional scripting
SDKs. Missing SDKs skip their tests with enabling instructions; explicit `OFF`
selects an engine-free build. Build artifacts stay under `build/`. See
[build and consumption](docs/build.md) for setup, CMake embedding, and installed
headers.

## Use LO6RS in your own code

Start with ordinary C++ members and describe them using reflection macros.
Those descriptions drive serialization, validated edits and scripting without
requiring native values to live in a special container. The core is header-only;
optional adapters are separately compiled. An application defines an allocation
provider and, if registering classes, a metadata provider in exactly one source
file. The [first Quick Start program](docs/quickstart.md#start-with-a-native-object)
shows all of this in one small example.

## Start here

- [Quick start](docs/quickstart.md): three complete programs, beginning with ordinary native reflection, then virtual extension and lazy resource retention.
- [Documentation index](docs/index.md): choose a reading path based on what you are trying to build.
- [Architecture](docs/architecture.md): how reflection, retention, persistence and editing fit together.
- [`examples/catalog.cpp`](examples/catalog.cpp): integrated example using the current resource catalog API.
- [`examples/graph.cpp`](examples/graph.cpp): object identity and graph navigation.
- [`examples/demo.cpp`](examples/demo.cpp): custom codecs, historical schemas, optional adapters and retaining resource indices.
- [ALife](examples/alife/README.md): seeded artificial-life environments, inline baselines, self-contained graph saves, named prototypes and paused object editing (`make alife`).

## Development

[Agreed design decisions](docs/design-decisions-2026-11-25.md) specify the intended library, including not-yet-implemented requirements. [Current status](docs/status.md) and the [roadmap](docs/roadmap.md) distinguish implemented capabilities, partial features, external blockers, deferred work and unresolved decisions. [Testing and contributing](docs/testing.md) explains the TDD workflow and durable test conventions; [verification history](docs/verification-history.md) retains earlier checkpoint evidence.

The core remains toolkit-independent; optional adapters are injected at startup. New behavior is driven by a failing regression test, followed by a green implementation and refactoring. Characterization tests of existing behavior are welcome without artificial failures.

For contributor orientation, read the [source layout guide](docs/development/source-layout.md).
The [continuous integration guide](docs/ci.md) describes the GitHub Actions compiler matrix, formatting and generated-reference gates.
The [generated API reference](docs/api/README.md) is browsable on GitHub; the
[reference guide](docs/reference.md) links directly to authoritative source contracts. Optional generation uses `make doxygen`
for local HTML/XML and `make doxygen-markdown` for GitHub-readable Markdown
when Doxygen and Python are installed.

The project uses the [MIT License](LICENSE). Third-party dependencies remain subject to their own licenses. No license for proprietary code/assets or guarantee of acceptance into ScummVM is implied.
