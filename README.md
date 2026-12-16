# The List Oriented Rich Resource Reflection Retention Revision and Reconstruction System for C++

![The List Oriented Rich Resource Reflection Retention Revision and Reconstruction System for C++ — six circular arrows surrounding three stacked squares](docs/images/lo6rs-hero-halo-adaptive.svg)

| CI status | Core requirements | Optional integrations |
| :---: | :---: | :---: |
| [![CI][badge-ci]][link-ci] [![clang-format][badge-format]][link-ci] [![Doxygen][badge-doxygen]][link-doxygen] | [![C++][badge-cpp]][link-cpp] [![CMake][badge-cmake]][link-cmake] | [![Qt][badge-qt]][link-qt] [![Dear ImGui][badge-imgui]][link-imgui] [![ncurses][badge-ncurses]][link-ncurses] [![PhysicsFS][badge-physfs]][link-physfs] [![Duktape][badge-duktape]][link-duktape] [![Node][badge-node]][link-node] [![Lua][badge-lua]][link-lua] |

[![LO6RS line coverage][badge-lo6rs-coverage]][link-lo6rs-coverage] [![ILCPL line coverage][badge-ilcpl-coverage]][link-ilcpl-coverage]

The badges display line coverage only. Aggregate GCC branch-record percentages are overwhelmed by false indications of untested behavior, making them effectively meaningless as test-quality metrics for these libraries. Click either badge for the detailed diagnostics and highlighted source download. See the [coverage measurement explanation](https://github.com/loren-osborn/lo6rs/blob/main/docs/testing.md#coverage-and-serialization-fuzzing).

[badge-lo6rs-coverage]: https://raw.githubusercontent.com/loren-osborn/lo6rs/coverage-publication/lo6rs.svg
[link-lo6rs-coverage]: https://github.com/loren-osborn/lo6rs/blob/coverage-publication/lo6rs.md
[badge-ilcpl-coverage]: https://raw.githubusercontent.com/loren-osborn/lo6rs/coverage-publication/ilcpl.svg
[link-ilcpl-coverage]: https://github.com/loren-osborn/lo6rs/blob/coverage-publication/ilcpl.md

[badge-ci]: https://img.shields.io/github/actions/workflow/status/loren-osborn/lo6rs/ci.yml?branch=main&label=CI
[badge-format]: https://img.shields.io/github/check-runs/loren-osborn/lo6rs/main?nameFilter=C%2B%2B%20formatting&label=clang-format
[badge-doxygen]: https://img.shields.io/github/check-runs/loren-osborn/lo6rs/main?nameFilter=Generated%20API%20reference&label=Doxygen

[badge-cpp]: https://img.shields.io/badge/C%2B%2B-20-blue?logo=cplusplus
[badge-cmake]: https://img.shields.io/badge/CMake-3.20%2B-blue?logo=cmake

[badge-qt]: https://img.shields.io/badge/Qt-5%20%7C%206-8a2be2?logo=qt
[badge-imgui]: https://img.shields.io/badge/Dear%20ImGui-optional-8a2be2
[badge-ncurses]: https://img.shields.io/badge/ncurses-6.x-8a2be2
[badge-physfs]: https://img.shields.io/badge/PhysicsFS-3.0%2B-8a2be2
[badge-duktape]: https://img.shields.io/badge/Duktape-2.x-8a2be2
[badge-node]: https://img.shields.io/badge/Node--API-8%2B-8a2be2?logo=nodedotjs
[badge-lua]: https://img.shields.io/badge/Lua-5.4.x-8a2be2?logo=lua

[link-ci]: https://github.com/loren-osborn/lo6rs/actions/workflows/ci.yml
[link-doxygen]: https://github.com/loren-osborn/lo6rs/blob/main/docs/api/README.md
[link-cpp]: https://isocpp.org/
[link-cmake]: https://cmake.org/
[link-qt]: https://www.qt.io/
[link-imgui]: https://github.com/ocornut/imgui
[link-ncurses]: https://invisible-island.net/ncurses/
[link-physfs]: https://icculus.org/physfs/
[link-duktape]: https://duktape.org/
[link-node]: https://nodejs.org/
[link-lua]: https://www.lua.org/

Six R’s, hence **LO6RS** (formal acronym: LORRRRRRS).

An independent C++20 library for native-object reflection, semantic types, serialization, list-oriented resource management and graph editing. Ordinary native members remain ordinary C++; resource identities are named, with retention independent of payload loading. The core is accompanied by optional UI and scripting adapters.

**Object-reflection contract:** Every class participating in LO6RS object reflection must derive directly or indirectly from `lo6rs::CObject`. Native values described by `CType`, resource payloads and explicitly encoded structural records need not inherit from `CObject`; describing or serializing such a value does not register it as a reflected object class. Independent ILCPL native bindings have no common-base requirement.

LO6RS draws inspiration from Reflexive Entertainment’s Velocity Engine.

**Development status:** pre-alpha development toward the initial 0.1.0 release, with provisional APIs and file formats. See the [pre-alpha evolution policy](https://github.com/loren-osborn/lo6rs/blob/main/docs/development/pre-alpha-policy.md) and [source migration note](https://github.com/loren-osborn/lo6rs/blob/main/docs/pre-alpha-migration.md). The supplied formats are LO6RS conventions, not claims of compatibility with external file formats. See [current status](https://github.com/loren-osborn/lo6rs/blob/main/docs/status.md) for verified functionality and limitations.

## Portability and error handling

C++ exceptions and RTTI are legitimate, useful language features. LO6RS does
not seek to replace them because it considers them inferior. Its goal is to
support resource-constrained, embedded and console environments and other
build configurations in which either feature is unavailable, disabled or
undesirable. LO6RS already needs richer reflection metadata than standard
RTTI supplies. Its structured result architecture aims to preserve meaningful
diagnostics, propagation and recovery without mandatory compiler exceptions.
When native exception propagation is enabled and selected, migrated operations
throw at the original failure site, preserving the debugger's opportunity to
inspect the native stack and local state before unwinding. See
[error handling](https://github.com/loren-osborn/lo6rs/blob/main/docs/error-handling.md) and
[portability guidance](https://github.com/loren-osborn/lo6rs/blob/main/docs/development/portability-restoration.md) for the
architecture and current migration limits.

## Build and try it

The full core currently requires a C++20 compiler with exceptions enabled;
RTTI-independent compilation has been demonstrated locally, but full
configuration qualification is ongoing. CMake 3.20+ is required
for the repository/package build. GNU Make is an optional launcher. If you
want to use LO6RS in your own program rather than build all repository tests,
start with the [small Door example](https://github.com/loren-osborn/lo6rs/blob/main/docs/quickstart.md#start-with-a-native-object)
and the [core-only CMake integration](https://github.com/loren-osborn/lo6rs/blob/main/docs/build.md#consume-the-library).
MSVC currently defaults to the Boost.Any workaround described below.

```sh
cmake --preset ninja-gcc-debug-err_as_val_only-rtti
cmake --build --preset ninja-gcc-debug-err_as_val_only-rtti
ctest --preset ninja-gcc-debug-err_as_val_only-rtti
./build/ninja-gcc-debug-err_as_val_only-rtti/lo6rs_catalog_demo
```

On macOS choose `ninja-appleclang-debug-err_as_val_only-rtti`; on Windows choose
`ninja-msvc-debug-err_as_val_only-rtti` in Developer PowerShell, or the native Visual
Studio generator preset. The shared CMake presets isolate different compilers,
build types, exception and RTTI modes. `make test PRESET=...` is an optional
Unix launcher. See the [IDE setup guide](https://github.com/loren-osborn/lo6rs/blob/main/docs/ide-setup.md) for VS, VS Code,
Xcode, Qt Creator, CLion, KDevelop, Eclipse and other editors.

On a fresh standalone build, CMake automatically discovers optional scripting
SDKs. Missing SDKs skip their tests with enabling instructions; explicit `OFF`
selects an engine-free build. Build artifacts stay under `build/`. See
[build and consumption](https://github.com/loren-osborn/lo6rs/blob/main/docs/build.md) for setup, CMake embedding, and installed
headers.

## Dependencies

LO6RS aims to have **no required third-party library dependencies** for its
header-only core beyond the C++20 standard library. The build tools listed
above are separate from library dependencies.

### Bundled component: ILCPL

[ILCPL (Interlanguage Call Portability Layer)](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/README.md) is a bundled,
independently buildable library for native type resolution and bidirectional
function calls. It is developed in this repository under
[the same MIT license](embedded/ilcpl/LICENSE) and has no dependency on LO6RS. The dependency is one-way: LO6RS uses ILCPL, not the reverse. It needs
no separate download or installation and adds no required third-party library
for its core. Its headers are used by the production reflection and callable
conversion paths and are installed alongside LO6RS. Its tests run as part of
the LO6RS test suite. Native invocation, overload ranking, guarded object and
callable identities, and exact native signatures are integrated with ILCPL.
LO6RS retains semantic validation, persistence and engine-specific transport
as application adapters. The initial integration passed the full compiler/SDK
matrix at `57383e4`; the subsequent strict-warning gate is a maintenance
requirement. See the [ILCPL roadmap](https://github.com/loren-osborn/lo6rs/blob/main/embedded/ilcpl/docs/roadmap.md).

### Temporary MSVC exception

An MSVC defect exposed by the standard library's `std::any` implementation
([Microsoft STL issue #6590](https://github.com/microsoft/STL/issues/6590))
causes failures in our MSVC tests. Upstream investigation points to the compiler. As a temporary workaround, CMake selects
Boost.Any (`boost::any`, Boost 1.83 or later) by default for MSVC builds, behind
LO6RS's `lo6rs::memory::any` compatibility interface. Only headers and their
transitive prerequisites are needed; no compiled Boost library is linked.
Other compiler builds continue to use `std::any` by default, without Boost.
The workaround passes the affected LO6RS runtime-value tests in MSVC Debug
and Release CI and is not intended to become a permanent dependency. Retain
it until a fixed compiler is released, available in the GitHub Actions runner
environment used by CI, and verified by the native diagnostic and regression
suite with the standard backend. See the
[type-erased value backend](https://github.com/loren-osborn/lo6rs/blob/main/docs/build.md#type-erased-value-backend) for
installation and backend selection.

### Optional library dependencies

The core does not require any of the following adapters. Applications can
select only the integrations they need, or use the core without them. These
adapters are also reference implementations of the extension interfaces:
application developers can integrate their own third-party or proprietary
in-house libraries instead of adopting the supplied dependencies.

| Purpose | Optional dependencies |
|---|---|
| Native object editing | ncurses (terminal), Qt 5/6 Widgets, Dear ImGui |
| Scripting | Duktape 2.x and Node/V8 (JavaScript), Lua 5.4; the Node adapter currently supports Linux and macOS |
| Virtual filesystem and archive access | PhysicsFS 3 or later |
| Reversible DEFLATE byte transformations | zlib (explicit optional header and consumer linkage; [guide](https://github.com/loren-osborn/lo6rs/blob/main/docs/byte-transforms.md)) |

Editing and scripting remain toolkit- and engine-independent in the core.
The built-in stream editor does not require an external UI library. Some
adapters are experimental; see the [current status](https://github.com/loren-osborn/lo6rs/blob/main/docs/status.md) for
qualification and limitations.

For SDK installation, CMake options, platform restrictions and optional
adapter discovery, see [build and consumption](https://github.com/loren-osborn/lo6rs/blob/main/docs/build.md#options-and-optional-adapters).
Contributor tools such as clang-format, Doxygen and Python are described in
[testing and contributing](https://github.com/loren-osborn/lo6rs/blob/main/docs/testing.md), the [CI guide](https://github.com/loren-osborn/lo6rs/blob/main/docs/ci.md) and
[API reference generation](https://github.com/loren-osborn/lo6rs/blob/main/docs/reference.md); they are not core library
dependencies.

## Use LO6RS in your own code

Start with ordinary C++ members and describe them using reflection macros.
Those descriptions drive serialization, validated edits and scripting without
requiring native values to live in a special container. The core is header-only;
optional adapters are separately compiled. An application defines an allocation
provider and, if registering classes, a metadata provider in exactly one source
file. The [first Quick Start program](https://github.com/loren-osborn/lo6rs/blob/main/docs/quickstart.md#start-with-a-native-object)
shows all of this in one small example.

## Start here

- [Quick start](https://github.com/loren-osborn/lo6rs/blob/main/docs/quickstart.md): three complete programs, beginning with ordinary native reflection, then virtual extension and lazy resource retention.
- [Documentation index](https://github.com/loren-osborn/lo6rs/blob/main/docs/index.md): choose a reading path based on what you are trying to build.
- [Architecture](https://github.com/loren-osborn/lo6rs/blob/main/docs/architecture.md): how reflection, retention, persistence and editing fit together.
- [Choose a persistence strategy](https://github.com/loren-osborn/lo6rs/blob/main/docs/persistence-guide.md): direct objects, trees, graphs, application modes, custom bodies and compatibility contexts.
- [`examples/catalog.cpp`](examples/catalog.cpp): integrated example using the current resource catalog API.
- [`examples/graph.cpp`](examples/graph.cpp): object identity and graph navigation.
- [`examples/demo.cpp`](examples/demo.cpp): custom codecs, historical schemas, optional adapters and retaining resource indices.
- [ALife](https://github.com/loren-osborn/lo6rs/blob/main/examples/alife/README.md): seeded artificial-life environments, inline baselines, self-contained graph saves, named prototypes and paused object editing (`make alife`).

## Development

[Agreed design decisions](https://github.com/loren-osborn/lo6rs/blob/main/docs/design-decisions-2026-11-25.md) specify the intended library, including not-yet-implemented requirements. [Current status](https://github.com/loren-osborn/lo6rs/blob/main/docs/status.md) and the [roadmap](https://github.com/loren-osborn/lo6rs/blob/main/docs/roadmap.md) distinguish implemented capabilities, partial features, external blockers, deferred work and unresolved decisions. [Testing and contributing](https://github.com/loren-osborn/lo6rs/blob/main/docs/testing.md) explains the TDD workflow and durable test conventions; [verification history](https://github.com/loren-osborn/lo6rs/blob/main/docs/verification-history.md) retains earlier checkpoint evidence.

The core remains toolkit-independent; optional adapters are injected at startup. New behavior is driven by a failing regression test, followed by a green implementation and refactoring. Characterization tests of existing behavior are welcome without artificial failures.

For contributor orientation, read the [source layout guide](https://github.com/loren-osborn/lo6rs/blob/main/docs/development/source-layout.md).
The [continuous integration guide](https://github.com/loren-osborn/lo6rs/blob/main/docs/ci.md) describes the GitHub Actions compiler matrix, formatting and generated-reference gates.
The [generated API reference](https://github.com/loren-osborn/lo6rs/blob/main/docs/api/README.md) is browsable on GitHub; the
[reference guide](https://github.com/loren-osborn/lo6rs/blob/main/docs/reference.md) links directly to authoritative source contracts. Optional generation uses `make doxygen`
for local HTML/XML and `make doxygen-markdown` for GitHub-readable Markdown
when Doxygen and Python are installed.

The project uses the [MIT License](LICENSE). Third-party dependencies remain subject to their own licenses. No license for third-party proprietary code or assets is implied.
