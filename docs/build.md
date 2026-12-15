# Building, configuring and consuming LO6RS

Use this guide to build the repository, select optional adapters, or include the
header-only core in an independent application. It distinguishes the supported
SDK path from local verification experiments and explains per-program
configuration, allocation and metadata contracts.

## Contents

- [Requirements and build commands](#requirements)
  - [Type-erased value backend](#type-erased-value-backend)
- [Build-system source map](#build-system-source-map)
- [Options and optional adapters](#options-and-optional-adapters)
  - [PhysicsFS](#optional-physicsfs-archive-support)
  - [Scripting SDKs](#enable-scripting-adapters-on-macos-homebrew)
  - [Local runtime-only Lua verification](#local-runtime-only-lua-verification)
  - [Skipped tests](#understand-skipped-tests)
- [Matched Linux verification configurations](#matched-linux-verification-configurations)
- [Consume the library](#consume-the-library)
- [Program-wide configuration](#program-wide-configuration)
- [Troubleshooting](#troubleshooting)
- [Migration from LORRS](#migrating-from-the-pre-release-lorrs-name)

## Requirements

The core is a header-only C++20 library with no third-party dependencies when using the standard `any` backend. MSVC builds temporarily require Boost.Any headers by default. Optional adapters are source-built or header-only interfaces to separately installed SDKs. No static or shared LO6RS library artifact is required or produced for normal consumption. CMake 3.20+ is required for this repository's build/package/test machinery; GNU Make is an optional launcher. The full core still requires compiler exceptions. Full-header compilation with RTTI disabled passes locally, but full behavioral qualification is outstanding. Restoring both independent configurations (with optional throwing wrappers off by default) is a mandatory release gate, not an optional feature; see [portability restoration](development/portability-restoration.md). The narrow [native cast test](native-object-casts.md) already builds without RTTI using the standard any backend. The project version is 0.1.0, not a promise of stable API or file-format compatibility.

### Compiler capabilities during portability restoration

`<lo6rs/config.hpp>` reports `LO6RS_HAS_RTTI` and `LO6RS_HAS_EXCEPTIONS`
independently of the opt-in `LO6RS_ENABLE_EXCEPTIONS` (default 0). Enabling the
latter without compiler exception support is diagnosed at compile time. This
is the configuration contract for the forthcoming convenience wrappers, not
an assertion that the legacy throwing core APIs have been removed. The core
continues to require compiler exceptions today.

The narrow CTest `lo6rs_compiler_features_*` targets (GCC/Clang-style
compilers) compile the configuration header with all six valid combinations
of these settings; their suffix is RTTI / compiler exceptions / wrappers.
The native cast tests separately compile with RTTI disabled (standard any)
and with opt-in RTTI verification. The settings are private to test targets;
no compiler-feature switches are exported to application code. For an
RTTI-enabled debug program, define `LO6RS_VERIFY_NATIVE_CASTS=1` consistently
across translation units; see [native object casts](native-object-casts.md).
The full compiler matrix including MSVC remains a release gate.

### Embedded ILCPL checks in CI

The parent compiler matrix builds and runs ILCPL's tests, including its
RTTI-disabled and exception-disabled variants, its independent CMake build
contract, and its relocated installed-core consumer contract. The production
`lo6rs::core` target links the in-tree header-only `ilcpl::core` interface even
with tests disabled. LO6RS installation installs both core packages into the
same prefix, and its package config resolves the sibling ILCPL config. Source
embedding without `LO6RS_INSTALL` installs neither library. The full and macOS
SDK profiles also require the Node tests; core
profiles must not register them. `tools/scripts/check-ilcpl-tests.py` checks the
CTest inventory before execution and verifies that every registered ILCPL test
has exactly one passing JUnit result afterward. Update its required-test list
when adding new mandatory ILCPL test families. The formatting and generated
reference jobs also check both source trees. A separate instrumented GCC Debug
job runs the full SDK test profile and reports code coverage for both projects;
see [coverage and serialization fuzzing](testing.md#coverage-and-serialization-fuzzing).

### Strict compiler warning policy

`LO6RS_WARNINGS_AS_ERRORS` and `ILCPL_WARNINGS_AS_ERRORS` default to `OFF`.
Enable the parent option with `-DLO6RS_WARNINGS_AS_ERRORS=ON` (or
`make test CMAKE_ARGS="-DLO6RS_WARNINGS_AS_ERRORS=ON"`) to reproduce the CI
compiler severity and supplemental control-flow warning policy for both
libraries. For an independent ILCPL build, use its own option. The flags are
private to concrete development targets,
not transitive requirements of either header-only core. See the
[CI warning policy](ci.md#compiler-warnings-are-errors) for the nested build
and negative-contract behavior.

### Type-erased value backend

The Boost backend is a temporary workaround for an MSVC defect exposed by
`std::any`, tracked in [issue #6590](https://github.com/microsoft/STL/issues/6590).
Upstream investigation points to the compiler. Do not remove the workaround
merely because a corrected compiler has been released: the corrected toolset
must be available in the GitHub Actions runner environment used by CI, and the
standard backend must pass the native diagnostic and regression suite there.
The affected runtime-value tests pass in both MSVC CI configurations. The
intended core dependency policy remains third-party-library-free; see the [dependency overview](../README.md#dependencies).

`LO6RS_ANY_BACKEND` is a CMake cache setting: `AUTO` (default) selects `BOOST`
for MSVC-compatible builds and `STD` elsewhere. `STD` uses `std::any` and
never searches for Boost. `BOOST` requires Boost 1.83 or newer, with Boost.Any
headers and CMake package metadata, and can also be selected on GCC/Clang for
qualification. MSVC CI installs just `boost-any` and `boost-cmake` plus their
transitive prerequisites through vcpkg. No compiled Boost library is linked.

On Windows with vcpkg installed, for example in a PowerShell developer prompt:

```powershell
& "$env:VCPKG_ROOT/vcpkg.exe" install boost-any:x64-windows boost-cmake:x64-windows
cmake -S . -B build/msvc -A x64 "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build/msvc --config Debug
ctest --test-dir build/msvc -C Debug --output-on-failure
```

Use `-DLO6RS_ANY_BACKEND=BOOST` to test the fallback on another compiler, or
`-DLO6RS_ANY_BACKEND=STD` to opt back into the standard backend. Use separate
build directories when comparing backends. The `lo6rs::core` CMake target
propagates the backend definition and its include dependencies, including for
installed packages. All translation units in a program must agree; these
backends are not ABI interchangeable. Direct header-only consumers that do not
use CMake must consistently define `LO6RS_USE_BOOST_ANY=1` and supply the Boost
headers to opt in; otherwise the header defaults to the standard backend.

### Shared CMake presets (recommended)

CMake 3.20/schema 2 is sufficient for configure, build and test presets. All
ordinary preset binary directories are `build/<configure-preset>`; no platform
conditions or newer schema fields are used. `cmake --list-presets` shows the
available profiles, including profiles for toolchains not installed locally.
Choose a supported compiler/generator. The VS 2022 generator requires CMake
3.21 or later; the VS 2019 generator remains available on the 3.20 baseline.

```sh
cmake --preset ninja-gcc-debug-err_as_val_only-rtti
cmake --build --preset ninja-gcc-debug-err_as_val_only-rtti --parallel 2
ctest --preset ninja-gcc-debug-err_as_val_only-rtti
cmake --preset ninja-gcc-debug-noexcept-nortti
cmake --build --preset ninja-gcc-debug-noexcept-nortti --target lo6rs_development_features lo6rs_compiler_features_000
ctest --preset ninja-gcc-debug-noexcept-nortti -R 'lo6rs_development_features|lo6rs_compiler_features_000'
```

Use `ninja-appleclang-debug-err_as_val_only-rtti` on macOS, or
`ninja-msvc-debug-err_as_val_only-rtti`/`ninja-clangcl-debug-err_as_val_only-rtti` from a matching
Windows Developer PowerShell with Ninja and the selected compiler installed.
For native IDE generators:

```sh
cmake --preset vs2022-msvc-x64-err_as_val_only-rtti
cmake --build --preset vs2022-msvc-x64-err_as_val_only-rtti-debug
ctest --preset vs2022-msvc-x64-err_as_val_only-rtti-debug
cmake --preset xcode-appleclang-err_as_val_only-rtti
cmake --build --preset xcode-appleclang-err_as_val_only-rtti-release
ctest --preset xcode-appleclang-err_as_val_only-rtti-release
```

These are separate platform examples, not commands to run on every host. Ninja
Multi-Config likewise separates Debug and Release artifacts within one build
tree. Single-config Debug/Release require separate configure presets.
See the [IDE guide](ide-setup.md) for generated projects and editor setup.

| Mode name | Compiler exceptions | Optional LO6RS propagation | RTTI |
|---|---|---|---|
| `noexcept-nortti` | OFF | OFF | OFF |
| `noexcept-rtti` | OFF | OFF | ON |
| `err_as_val_only-nortti` | ON | OFF | OFF |
| `err_as_val_only-rtti` | ON | OFF | ON |
| `exceptions-nortti` | ON | ON | OFF |
| `exceptions-rtti` | ON | ON | ON |

The `err_as_val_only` name means LO6RS reports errors as values rather than
optionally propagating native exceptions; compiler exceptions remain enabled.
It replaces the original `results` preset suffix. Existing `results-*` build
trees are not deleted or moved. To reuse an existing tree, configure with the
new preset and explicitly pass its original directory via `-B`, then build
and test using that directory rather than the new build/test preset names.
For example:

```sh
cmake --preset ninja-gcc-debug-err_as_val_only-rtti -B build/ninja-gcc-debug-results-rtti
cmake --build build/ninja-gcc-debug-results-rtti
ctest --test-dir build/ninja-gcc-debug-results-rtti
```

The standalone cache variables `LO6RS_COMPILER_EXCEPTIONS`,
`LO6RS_NATIVE_EXCEPTION_PROPAGATION` and `LO6RS_COMPILER_RTTI` must all be
`ON`/`OFF` when explicitly selecting a mode. All three default to `INHERIT`
for historical direct-CMake/CI builds. Explicit modes are private to standalone
LO6RS targets; ILCPL retains its own independent configuration and consumers
retain control of their compiler settings. Compiler mode flags are normalized
from global flags then applied per target; do not specify competing mode flags
in raw CXX flags. MSVC disabled mode selects no C++ unwinding and defines
`_HAS_EXCEPTIONS=0` for its standard library; unlike GCC/Clang, MSVC can still
accept some exception syntax. clang-cl selects the MSVC-style frontend and
also disables static RTTI when required. Intentional test overrides retain
their own modes, and provider/PCH compile contexts remain matched.

`lo6rs_development_features` checks actual feature macros and standard library
headers; the six `lo6rs_compiler_features_*` cases independently check all valid
combinations. `lo6rs_development_core_probe` is an opt-in object target that
compiles the complete umbrella in the selected mode. The full exception-off
core **still fails**: it is a migration target, not a supported release build.
Do not confuse passing narrow mode tests with completed core portability.

#### Local variants and directory protection

For a custom compiler version, toolchain, architecture, instrumentation,
PCH setting or build type, create a uniquely named, ignored
`CMakeUserPresets.json`. Inherit the relevant hidden bases, or a concrete
preset when retaining its compiler/generator/mode/type:

```json
{
  "version": 2,
  "configurePresets": [
    {
      "name": "local-gcc-debug-coverage",
      "inherits": "ninja-gcc-debug-err_as_val_only-rtti",
      "cacheVariables": {"LO6RS_ENABLE_COVERAGE": "ON"}
    }
  ],
  "buildPresets": [{"name": "local-gcc-debug-coverage", "configurePreset": "local-gcc-debug-coverage"}],
  "testPresets": [{"name": "local-gcc-debug-coverage", "configurePreset": "local-gcc-debug-coverage", "output": {"outputOnFailure": true}}]
}
```

The inherited directory expression uses the new preset name. For a different
build type, inherit hidden `ninja`, `gcc`, a mode base such as `err_as_val_only-rtti`,
and `dev-base`, then specify `CMAKE_BUILD_TYPE` (e.g. `RelWithDebInfo`). Set
`CMAKE_TOOLCHAIN_FILE` or architecture in a distinct local preset. Do not
materially change a shared preset through `-D` overrides. Alternatively use an
explicit `cmake -S . -B build/my-custom -G Ninja ...` with a unique path and
all three mode options. The `LO6RS_PRESET_*` cache values are internal preset
expectations, not user configuration knobs.

Standalone managed trees record `lo6rs-build-identity.txt` with compiler,
generator/platform/toolset, target architecture, modes, single-config type,
coverage, raw CXX/link flags (including sanitizers), and other ABI-affecting
settings. Incompatible reconfiguration is rejected; restore original settings
or choose a new preset/directory. CMake may update its cache before reporting
the error; re-run the original configure command before using that tree. No
artifacts are deleted or redirected. CMake itself rejects compiler/generator
cache conflicts. The guard is not a full dependency hash (e.g. it cannot
fingerprint every file included by a toolchain or every externally changed
SDK). Use a new directory for material external changes. It is enabled by
default for standalone builds; `LO6RS_MANAGED_BUILD=OFF` is available for a
new intentionally unmanaged tree, not to bypass an already recorded identity.
Embedded and installed consumption are not affected.

For coverage, use a uniquely named GCC preset/tree with
`LO6RS_ENABLE_COVERAGE=ON`, build and run CTest there, then run the coverage
script against that exact directory (see [testing](testing.md#coverage-and-serialization-fuzzing)).
For clean/install/maintenance, use `cmake --build --preset NAME --target clean`,
`cmake --install build/NAME` (add `--config Debug` for multi-config), and
`cmake --build --preset NAME --target format-check` or `doxygen`. Ordinary
clean retains caches and never cleans a different build tree.

### GNU Make launcher (optional)

Run from the repository root:

```sh
make             # configure and build using CMake
make test        # configure, build, and run CTest
make clean       # clean generated build outputs, retain CMake cache
make distclean-preview # list all ignored untracked artifacts to remove
make distclean   # remove ignored untracked files, including every build cache
```

The launcher does not compile C++ or implement a second dependency graph. CMake remains the build-system authority. By default the launcher selects `ninja-gcc-debug-err_as_val_only-rtti` on Linux or `ninja-appleclang-debug-err_as_val_only-rtti` on macOS. `PRESET=name` selects a shared or local named preset using the standard `build/<name>` directory. Explicit `BUILD_DIR` or `CONFIG` without `PRESET` selects the legacy direct-CMake workflow; a CONFIG-only invocation uses `build/legacy-<CONFIG>`. The launcher rejects paths outside the relative `build/` tree and `..` components; this is a convenience check, not a sandbox for arbitrary command-line arguments or filesystem symlinks.

```sh
make test BUILD_DIR=build/gcc CONFIG=Debug JOBS=2 \
  CMAKE_ARGS='-DCMAKE_CXX_COMPILER=g++'
make test BUILD_DIR=build/release CONFIG=Release JOBS=2
make test BUILD_DIR=build/gcc CTEST_ARGS='-R ^contract.catalog.'
make list-tests BUILD_DIR=build/gcc
make install BUILD_DIR=build/core PREFIX="$HOME/.local" \
  CMAKE_ARGS='-DBUILD_TESTING=OFF -DLO6RS_BUILD_EXAMPLES=OFF'
```

| Launcher variable | Default / purpose |
|---|---|
| `PRESET` | Shared named preset; defaults as above unless using explicit legacy arguments |
| `BUILD_DIR` | `build/<preset>` or explicit `build/<profile>` for legacy direct CMake |
| `CONFIG` | `Debug`; CMake build type and multi-config selection |
| `JOBS` | `2`; CMake build parallelism, including nested builds launched by CTest |
| `TEST_JOBS` | `1`; CTest parallelism for independent tests |
| `CMAKE_ARGS` | Additional configure flags such as `-D` or `-G` |
| `CTEST_ARGS` | Additional test filters or parallelism (empty means full suite) |
| `CMAKE`, `CTEST` | `cmake`, `ctest`; overridable command paths |
| `GIT` | `git`; executable for the repository-wide cleanup targets |
| `PREFIX` | `$HOME/.local`; explicit install destination for headers and CMake metadata |

Use `make test PRESET=ninja-gcc-debug-err_as_val_only-rtti` or `make test PRESET=ninja-gcc-debug-exceptions-rtti` to switch trees. `make clean PRESET=...` cleans only that tree. CMake cache settings persist across invocations. Use a new profile for compiler/generator changes; supply the same feature options for reproducible configurations. `make help` lists launcher targets. `make clean` is a no-op if the selected cache does not exist. For a fresh configuration of only one profile, remove its generated build directory yourself. For a repository-wide reset, use `make distclean` from the Git checkout root. It runs `git clean -fdX`: all ignored untracked files and directories, including every ignored build profile, local excludes and global Git ignore rules, are eligible for deletion. Tracked files (including local modifications), ordinary untracked files outside ignored directories, and nested Git repositories are preserved. `BUILD_DIR` does not restrict this target. It requires Git and refuses to run outside a checkout root; it does not require CMake.

**Warning:** ignored `*.bundle` and `*.gitbundle` files inside the checkout are also deleted. Keep backups outside the checkout and inspect `make distclean-preview` (`git clean -ndX`) before running it. A source archive without Git metadata must use ordinary CMake cleanup or manually remove its generated build directories. GNU Make is not required for a native CMake consumer. Optional API reference
commands (`make doxygen`, `make doxygen-markdown`) are documented in the
[reference generation guide](reference.md).

### Direct CMake (equivalent)

```sh
cmake -S . -B build/direct-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/direct-debug --parallel 2
ctest --test-dir build/direct-debug --output-on-failure
```

These commands build the core, tests, examples and discovered optional adapters. On a multi-config generator (e.g. Visual Studio), use `cmake --build build/direct-debug --config Debug` and `ctest --test-dir build/direct-debug -C Debug --output-on-failure`; executable paths may include a configuration directory. These are intended portable build instructions, not evidence of native Windows or macOS testing.

## Build-system source map

The repository's `Makefile` is a thin GNU Make launcher; CMake owns the actual
build graph, dependency tracking, package installation and CTest registration.
Start at `CMakeLists.txt` for standalone/embedded defaults and the ordered
module inventory. The files in `cmake/` are **included in the same directory
scope**, not separate CMake subprojects. Their relative source/build paths
therefore still refer to the parent repository. Only ILCPL uses an independent
`add_subdirectory()` project scope, rooted at `embedded/ilcpl/`.
After upgrading from the former root-level ILCPL directory, use a fresh build
directory (including for standalone ILCPL and coverage builds) to avoid stale
CMake paths and coverage records. From the repository root, a standalone
ILCPL configuration starts with `cmake -S embedded/ilcpl -B build/ilcpl`.

| Module (under `cmake/`) | Responsibility |
| --- | --- |
| `lo6rs-core.cmake` | Header-only core, public usage requirements, backend, instrumentation, installation |
| `lo6rs-test-helpers.cmake` | Test registration, compiler warnings, generated independent-header probes |
| `lo6rs-core-tests.cmake` | Core regression suites and optional fuzzer |
| `lo6rs-engine-options.cmake` | Optional SDK request normalization, Homebrew discovery, skip diagnostics |
| `lo6rs-scripting.cmake` | Duktape, Node/V8, Lua targets and tests; embedded ILCPL |
| `lo6rs-physfs.cmake`, `lo6rs-scripting-status.cmake` | PhysicsFS discovery and launcher availability summaries |
| `lo6rs-build-contracts.cmake` | Installed consumer, configured-format and expected-failure contracts |
| `lo6rs-editors.cmake` | ncurses, Qt, Dear ImGui targets and tests |
| `lo6rs-examples.cmake` | ALife, demonstrations, acceptance tests and benchmarks |
| `lo6rs-consumer-contracts.cmake`, `lo6rs-consumer-launcher.cmake` | Independent source-consumer, compiler-launcher and GNU Make checks |
| `lo6rs-provider-contracts.cmake` | Attach default providers, then register explicit allocation/metadata tests |
| `lo6rs-formatting.cmake`, `lo6rs-doxygen.cmake` | Explicit developer maintenance targets |
| `lo6rs-config.cmake.in` | Relocatable installed package entry point |

The inclusion order is significant. Directory-wide coverage flags must be set
before compiling local targets or entering ILCPL; SDK discovery must precede
SDK-dependent tests and examples. The final provider module enumerates only
already-defined local executables so tests that intentionally select a custom
provider are not accidentally given a default one. Installed consumers inherit
only the exported interface requirements, not private warning or coverage flags.

CTest scripts in `tests/` and `examples/alife/` execute isolated configuration,
build, CLI and expected-failure contracts with `cmake -P`. They use dedicated
build-tree scratch directories, and do not modify source fixtures. ILCPL's
own `CMakeLists.txt` declares the independently installable core and includes
`embedded/ilcpl/cmake/tests.cmake`, `node.cmake` and `developer.cmake` for its optional
native tests, Node binding and maintenance commands.

When changing build wiring, compare `compile_commands.json` (Make/Ninja) and
`ctest --show-only=json-v1` before and after the change; check both standalone
and embedded configurations, including explicit unavailable-SDK cases. See
[testing](testing.md) for the executable contracts and coverage workload.

## Options and optional adapters

| CMake option (default) | Effect / dependency |
|---|---|
| `BUILD_TESTING` (ON in standalone) | Standard top-level CTest switch; not imposed on a consuming parent project. |
| `LO6RS_BUILD_TESTS` (ON standalone, OFF embedded) | Enable LO6RS's test targets; standalone also respects `BUILD_TESTING`. Embedded testing requires the parent to enable CTest and installation support. |
| `LO6RS_INSTALL` (ON standalone or when LO6RS tests requested, OFF otherwise) | Generate header/core package installation rules; required for the installed-consumer test. |
| `LO6RS_BUILD_EXAMPLES` (ON standalone, OFF embedded) | Build the demonstrations, file-backed scene tool and ALife; also register acceptance tests when testing is enabled. |
| `LO6RS_BUILD_BENCHMARKS` (OFF) | Build both resource purge benchmarks; when testing is enabled, register small correctness-only smoke runs. See [performance.md](performance.md). |
| `LO6RS_BUILD_FUZZER` (OFF) | Build the optional Clang/libFuzzer target with ASan and fail-fast UBSan. |
| `LO6RS_ENABLE_COVERAGE` (OFF) | Instrument a standalone GCC build for gcov. |
| `LO6RS_REUSE_TEST_ALLOCATOR` (ON) | Reuse a compiled default allocator in development targets with matching compile settings; OFF restores per-target compilation. Does not affect application allocator requirements. |
| `LO6RS_REUSE_BINARY_TEST_FIXTURE` (ON) | Reuse the identical configured-binary reflection fixture among three test executables when their compile settings match. OFF restores separate fixture compilation. |
| `LO6RS_TEST_PCH` (OFF) | Shared Clang/AppleClang test-only umbrella precompiled headers; requires test builds without gcov instrumentation. Enabled in two CI Release lanes. |
| `LO6RS_OVERLAP_NEGATIVE_COMPILES` (ON) | Allow single-source compile-only rejection tests to overlap independent tests in a standalone, single-config Ninja build. All such builds share one lock; link and nested-build contracts remain exclusive. OFF restores exclusive scheduling. |
| `LO6RS_ISOLATED_CONTRACTS` (OFF) | Register individual behavioral contract cases rather than batched suites. |
| `LO6RS_COLLECT_LOCALIZATION` (OFF) | Enable source-string extraction in consumers of `lo6rs::core`. |
| `LO6RS_WITH_DUKTAPE` (AUTO standalone, OFF embedded) | Expose `lo6rs_duktape` source target; Duktape 2.x development headers and library. Experimental bridge, verified with available Linux runtime. |
| `LO6RS_WITH_NODE` (AUTO standalone, OFF embedded) | Expose `lo6rs_node` source target for Node-hosted V8 addons and shared conformance; Node executable and matching `node_api.h` required. Linux tested, macOS configuration unverified. |
| `LO6RS_WITH_LUA` (AUTO standalone, OFF embedded) | Expose experimental `lo6rs_lua` source target and `lo6rs_alife_lua` example; matching Lua 5.4 development SDK required. Local runtime evidence uses temporary ABI declarations, not yet a normal SDK-qualified build. |
| `LO6RS_REQUIRE_SCRIPT_ENGINES` (OFF standalone, ON embedded) | Fail configuration when an explicitly ON scripting engine or its SDK is unavailable; AUTO and OFF remain optional. |
| `LO6RS_WITH_PHYSFS` (AUTO standalone, OFF embedded) | Optional PhysicsFS 3+ virtual filesystem adapter; `lo6rs_physfs` / `lo6rs::physfs` source-tree interface target. AUTO skips unavailable SDKs; ON requires one. |
| `LO6RS_WITH_NCURSES` (OFF) | Expose `lo6rs_ncurses` source target; curses headers and library. Unix tests require Python 3 and PTY support. |
| `LO6RS_WITH_QT` (OFF) | Expose `lo6rs_qt` source target; Qt 5 or 6 Widgets development SDK. Unverified in delivery environment; CTest uses offscreen Qt. |
| `LO6RS_WITH_IMGUI` (OFF) | Expose `lo6rs_imgui` source target; ImGui CMake target, pkg-config package, or headers/library. Unverified in delivery environment. Host supplies render loop. |
| `LO6RS_DUKTAPE_DEBIAN_ABI` (OFF) | Explicit Linux fallback for missing headers with the tested Duktape 2.7 runtime ABI. |
| `LO6RS_NCURSES_DEBIAN_ABI` (OFF) | Explicit Linux fallback for missing headers with the tested ncursesw 6 runtime ABI. |

Prefer normal SDK builds. ABI fallbacks are not portable substitutes for headers, and do not install dependencies. For Duktape, Node-hosted V8 and Lua, standalone builds report missing dependencies at configure time and register dependent tests as Skipped. The three scripting flags accept `AUTO` (discover and enable when available), `ON` (explicit request) and `OFF` (do not probe or build). Standalone builds and embedded builds explicitly enabling LO6RS tests default to AUTO; ordinary embedded consumers default to OFF. Missing AUTO dependencies skip even in strict mode; to require adapters for qualification, explicitly set their flags to ON and pass `-DLO6RS_REQUIRE_SCRIPT_ENGINES=ON` (the latter defaults to ON for source consumers). Unavailable or disabled adapters have no build targets. Other explicitly requested SDKs, such as GUI adapters, retain their existing fail-fast behavior. The core does not choose a UI at build time; applications link desired adapters and inject a backend when creating a session. The optional targets are CMake interface targets with source files and SDK usage requirements; they are not exported in the installed package. Their names are `lo6rs_duktape`, `lo6rs_node`, `lo6rs_lua`, `lo6rs_ncurses`, `lo6rs_qt` and `lo6rs_imgui`.

For a fresh standalone build, simply run `make test` (or configure, build and
run CTest directly). The available scripting adapters will be included.
For an intentionally engine-free build, set all three scripting flags to OFF.

### Lean local development builds

The core remains header-only. Development executables with matching compile
settings share a compiled default allocator provider; custom format/SDK/ABI
settings retain their own compilation. Header-isolation probes, explicit
provider/linker contracts and runtime-disabled compiler tests remain separate.
Three configured-binary test executables also share their identically compiled
schema fixture, without sharing process state. LO6RS and embedded ILCPL share
one optional Python interpreter discovery.

Use targeted native builds while iterating, then run the entire inventory for
qualification. For example, after configuring a Ninja build:

```sh
cmake --build build --parallel 2 --target lo6rs_asset_catalogs_tests
ctest --test-dir build -R '^lo6rs_asset_catalogs_tests$' --output-on-failure
```

For a local compiler with sufficient memory, `ctest --test-dir build --parallel 2`
(or `make test TEST_JOBS=2`) permits independent runtime tests to overlap. Nested
consumer builds, negative link tests and ILCPL's independent native build
contracts remain exclusive, as do optional SDK configuration
contracts and time-sensitive GUI/terminal tests. Ordinary CI jobs use two CTest
slots; sanitizer and coverage jobs remain serial. `make test JOBS=N` also
bounds the compiler work performed by nested test builds. When calling CTest
directly, set `CMAKE_BUILD_PARALLEL_LEVEL=N` for that same bound. In standalone
single-config Ninja builds, a compile-only rejection test with exactly one
source may run alongside an independent runtime or tooling test. It reserves
one CTest slot, limits its native build to one job, and shares the same
exclusive native-tree resource lock with every other eligible rejection test.
Link rejection tests, nested native builds and other generators retain
exclusive scheduling. Set `-DLO6RS_OVERLAP_NEGATIVE_COMPILES=OFF` to restore
exclusive scheduling for all negative tests. Do not edit/reconfigure a build
tree or run an external build concurrently with its CTest invocation.

An optional installed compiler cache can be selected with
`-DCMAKE_CXX_COMPILER_LAUNCHER=ccache` for Ninja/Make builds. The independent
source and installed consumers forward that launcher (including argument lists)
into their fresh configurations. This is not a dependency of the library or
of ordinary builds. For example, with ccache already installed:

```sh
CCACHE_NODIRECT=1 CCACHE_COMPILERCHECK=content make test \
  BUILD_DIR=build/cached JOBS=2 TEST_JOBS=2 \
  CMAKE_ARGS='-G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_CXX_COMPILER_LAUNCHER=ccache'
```

Set `-DCMAKE_CXX_COMPILER_LAUNCHER=` to remove the launcher from an existing
build profile. Use `ccache --show-stats` to distinguish hits from misses; a
fresh build directory is not necessarily a cold compiler cache. Use
`CCACHE_DISABLE=1` for a cold compiler comparison without discarding the
cache. Do not relax compiler, header, path or warning checks to force hits.
Compile/link rejection tests bypass ccache. CI initially uses a bounded
persistent compiler cache on ordinary Linux GCC lanes, and on Linux Clang
Release only if its PCH rollout is disabled; set the repository Actions variable `LO6RS_DISABLE_COMPILER_CACHE` to `1` to turn it
off. No installed package, CMake build tree or CTest result is restored from
that cache. Cache setup and service failures are nonblocking; compilation and
all tests are still required. Compare cache restore/save overhead and measured
hit rates before extending this experiment to other compilers or instrumentation.

For an experimental Clang or AppleClang test build, configure with
`-DLO6RS_TEST_PCH=ON`. Only explicitly selected behavioral test targets with
matching compilation context and an existing first include of
`<lo6rs/lo6rs.hpp>` are eligible. Header probes, negative contracts, application
consumers, and incompatible format/SDK configurations do not use the PCH.
Explicitly registered generated header probes are always compiled without PCH,
even in an executable whose ordinary behavioral sources are eligible.
Separate anchors serve the ordinary core and frozen merge-text format; no PCH
crosses that boundary. The corresponding test allocator objects may also be
shared only within an identical compile context. Source edits to the selected
tests trigger reconfiguration to recheck their first-include contract. This
can offset incremental gains for small edits. The local option remains off by
default. CI enables it in Linux Clang Release/core and Apple Clang ARM64
Release/core, with no compiler-cache launcher in those lanes. The repository
Actions variable `LO6RS_DISABLE_TEST_PCH=1` restores their non-PCH builds
(and the ordinary Linux Clang cache rollout if not separately disabled).
Retain non-PCH Debug/sanitizer/coverage builds and measure the compiler cache
and PCH experiments separately; do not enable ccache PCH sloppiness to increase
hits. See [build efficiency](development/build-efficiency.md) for measurements.

### Optional PhysicsFS archive support

```sh
brew install physfs             # macOS; or apt install libphysfs-dev on Debian/Ubuntu
make test                       # standalone AUTO discovers the installed SDK
```

No PhysicsFS installation is required for the core. `LO6RS_WITH_PHYSFS=AUTO`
(default for standalone or explicit LO6RS testing) enables the adapter only
if its header and library pass a PhysicsFS 3+ compile/link probe. `OFF`
completely disables detection; `ON` fails configuration if unavailable.
This setting is independent of `LO6RS_REQUIRE_SCRIPT_ENGINES`. Homebrew keg
prefixes are considered automatically. Set `PHYSFS_INCLUDE_DIR` and
`PHYSFS_LIBRARY` or `CMAKE_PREFIX_PATH` for unusual installations. A source
consumer can link `lo6rs::physfs` after selecting ON or AUTO; the installed
core package exports no SDK-dependent target (use your own SDK linkage with
`<lo6rs/physfs.hpp>`). The availability message is printed during configuration
and repeated by `make test`; the dedicated integration test is explicitly
skipped when unavailable. Run `ctest --test-dir build -V -R '^lo6rs_physfs_tests$'`
for the individual test and its diagnostics. See [catalogs.md](catalogs.md#virtual-files-and-optional-physicsfs-archives)
for lifetime and overlay contracts.

### Enable scripting adapters on macOS (Homebrew)

```sh
brew install lua@5.4 duktape node
make test
```

Install only missing packages. Node supplies V8 through Node-API 8 or later;
no separate V8 SDK is needed. Lua 5.4 (any 5.4 patch release) is required,
not Lua 5.5. A keg-only Homebrew package is not linked into the common prefix;
it can be installed from source or a precompiled bottle. CMake queries the
local Homebrew prefix on native macOS and searches the versioned Lua 5.4 keg
without replacing the linked Lua version. It does not install packages.

Existing build trees created before automatic detection may retain OFF in the
CMake cache; `make clean` does not change those settings. Reset them once (or use `make distclean` after checking its preview, then `make test`):

```sh
make test CMAKE_ARGS="-DLO6RS_WITH_DUKTAPE=AUTO -DLO6RS_WITH_NODE=AUTO -DLO6RS_WITH_LUA=AUTO"
```

For qualification requiring all three engines, use:

```sh
make test CMAKE_ARGS="-DLO6RS_WITH_DUKTAPE=ON -DLO6RS_WITH_NODE=ON -DLO6RS_WITH_LUA=ON -DLO6RS_REQUIRE_SCRIPT_ENGINES=ON"
```

The flags persist in the selected build cache. If previously
cached discovery paths point to a different SDK, use a fresh profile (e.g.
`BUILD_DIR=build/scripting`) or explicitly correct the paths. For nonstandard
installations, CMake accepts `DUKTAPE_INCLUDE_DIR`, `DUKTAPE_LIBRARY`,
`LO6RS_NODE_EXECUTABLE`, `LO6RS_NODE_INCLUDE_DIR`, `LUA_INCLUDE_DIR` and
`LUA_LIBRARY` as `-D` overrides. Match headers and runtime/library versions.
On Debian/Ubuntu, the corresponding development packages are `duktape-dev`,
`nodejs` plus `libnode-dev`, and `liblua5.4-dev` (where available).

### Local runtime-only Lua verification

The supported configuration uses matching official Lua 5.4 development
headers and a library. If a development host has a compatible Lua runtime but
no SDK, a **local ABI experiment** may explicitly point the existing FindLua
configuration at a temporary, ABI-matched declaration directory and the real
runtime. This is not an installation recommendation or a portable SDK
substitute. Do not commit the temporary declarations, add them to a system
include directory, or make AUTO discovery use them.

For example, the Debian amd64 Lua 5.4.7 runtime-only probe used a separately
prepared `/tmp/lo6rs-c17-lua54-abi` directory and the installed versioned
library. The following assumes those local declarations have already been
validated for that exact ABI; it does not create them:

```sh
cmake -S . -B build/lua-probe \
  -DLO6RS_WITH_LUA=ON -DLO6RS_REQUIRE_SCRIPT_ENGINES=ON \
  -DLUA_INCLUDE_DIR=/tmp/lo6rs-c17-lua54-abi \
  -DLUA_LIBRARY=/lib/x86_64-linux-gnu/liblua5.4.so.0
cmake --build build/lua-probe --target lo6rs_lua_tests lo6rs_alife_lua
ctest --test-dir build/lua-probe --output-on-failure -R '^(lo6rs_lua_tests|lo6rs_alife_lua_.*)$'
```

Cross-language replay additionally requires the Duktape and Node/V8 hosts
and their corresponding enabled builds. This probe exercises actual Lua
execution and integration; it does not qualify builds with the official SDK,
other Lua compile-time numeric/stack configurations, or other platforms. The
normal AUTO, OFF and required-SDK checks are not changed by these explicit
per-build overrides. Use a different build directory for normal qualification.

### Understand skipped tests

CMake prints an actionable summary for unavailable or disabled scripting
adapters at configuration time. `make test` repeats that configuration
summary after a successful CTest invocation, without making the entire test
run verbose. It describes configured availability, not the subset selected
by a CTest filter. Each skipped test also emits its own reason, AUTO/ON flags
and SDK discovery hints; cross-engine tests report only the missing engines.
To see those messages directly with native CTest:

```sh
ctest --test-dir build -V -L optional-scripting
```

The `optional-scripting` label identifies skip placeholders in the current
configuration, not all real scripting tests. Ordinary CTest
`--output-on-failure` hides stdout from skipped tests. Missing SDKs are not test
passes; real compile, link and runtime failures of available adapters remain
failures. The ALife engine-free rejection and native runtime tests still
execute. Strict mode rejects missing **requested** SDKs, not explicitly
disabled adapters.

## Matched Linux verification configurations

With normal Duktape/curses development SDKs installed, use the following options without the two Debian ABI flags. The recorded Linux environment had the corresponding runtimes, so the fallback flags were enabled there.

```sh
cmake -S . -B build/gcc -DCMAKE_CXX_COMPILER=g++ \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DLO6RS_BUILD_EXAMPLES=ON \
  -DLO6RS_WITH_DUKTAPE=ON -DLO6RS_DUKTAPE_DEBIAN_ABI=ON \
  -DLO6RS_WITH_NCURSES=ON -DLO6RS_NCURSES_DEBIAN_ABI=ON
cmake -S . -B build/clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DLO6RS_BUILD_EXAMPLES=ON \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DLO6RS_WITH_DUKTAPE=ON -DLO6RS_DUKTAPE_DEBIAN_ABI=ON \
  -DLO6RS_WITH_NCURSES=ON -DLO6RS_NCURSES_DEBIAN_ABI=ON
cmake --build build/gcc --parallel 2
cmake --build build/clang --parallel 2
ctest --test-dir build/gcc --output-on-failure
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build/clang --output-on-failure
```

See [testing.md](testing.md) for exact inventory comparison and [status.md](status.md) for recorded results. For Release verification, use new build directories with `-DCMAKE_BUILD_TYPE=Release` and the same feature options. Do not compare only aggregate counts; review tests missing from either build. GUI-enabled builds need separate verification with the actual SDKs.

## Consume the library

### From source

For your first application, copy the complete [Door program](quickstart.md#start-with-a-native-object)
into `main.cpp`. It already defines both required providers; do not add a
second provider TU. With a source checkout at `vendor/lo6rs`, use this complete
core-only `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.20)
project(my_game LANGUAGES CXX)

add_subdirectory(vendor/lo6rs)
add_executable(my_game main.cpp)
target_link_libraries(my_game PRIVATE lo6rs::core)
```

Configure and build from the application directory:

```sh
cmake -S . -B build
cmake --build build --config Debug
```

Run `my_game` from the build directory (or `build/Debug` with a multi-config
generator such as Visual Studio). No optional adapter is required. If you want
the ncurses adapter later, set `LO6RS_WITH_NCURSES` to `ON` before
`add_subdirectory` and privately link `lo6rs_ncurses` to `my_game`, with the SDK
installed. See [optional adapters](#options-and-optional-adapters).

The CMake `target_link_libraries` spelling here attaches **usage requirements**, not a LO6RS binary. `lo6rs::core` supplies headers and C++20 requirements. An optional adapter adds its `.cpp` to the consuming target, plus the SDK's include directories, compile definitions and link dependencies. The adapter is compiled with that target's compiler options, includes, preprocessor configuration, instrumentation and optimization. Dependencies such as the external ncurses or Duktape library may still be separately linked. Link each source-contributing adapter privately into the final application target (or a single application-owned component); do not propagate its sources through several intermediate targets that would compile the same definitions repeatedly. Test-only static archive fixtures verify the class-registration contract; they are not a way to build or distribute LO6RS itself.

The embedded defaults leave the parent's tests, examples and install rules alone. To run LO6RS's tests from an embedding build, explicitly enable `LO6RS_BUILD_TESTS` and `LO6RS_INSTALL` and enable CTest at the parent root. A standalone build remains the recommended way to run the full suite. For a simple core-only program, include the headers, supply exactly one allocation provider and (for reflection) metadata contract, and compile with `-std=c++20 -I/path/to/lo6rs/include -I/path/to/lo6rs/embedded/ilcpl/include`. See [quickstart.md](quickstart.md) for complete examples.

### Application-owned memory management

Every final application must supply exactly one allocation provider. The simplest
`memory.cpp` contains:

```cpp
#include <lo6rs/memory.hpp>
LO6RS_DEFINE_DEFAULT_ALLOCATOR()
```

Alternatively define the externally linked `lo6rs::memory::allocate` and
`deallocate` functions in your application's memory manager. Both options use
identical caller signatures and need no runtime registration or special LO6RS
build setting. The provider can initialize on first use before `main()` and
must remain valid through static destruction. Use [memory.md](memory.md) for
the complete provider contract, custom example, standard allocator adapters,
source-location diagnostics, lifetime and recursion requirements, and explicit
allocation boundaries. The interface targets never inject a default provider.
The library's source-embedding preference is independent of provider selection;
there is no requirement that its implementation remain header-only.

### Application-owned metadata contract

Reflection consumers must also define exactly one linked `application_metadata_schema()`;
for applications without requirements, include `<lo6rs/metadata_contract.hpp>`
and expand `LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()` once. See the
[metadata guide](metadata-contract.md) for required/optional typed attributes and
static initialization details. This provider is not injected by the core target.

### Installed package

From the LO6RS checkout, configure and install the core-only package. The
following commands use a POSIX shell; on Windows use an absolute writable
prefix and the equivalent shell syntax.

```sh
cmake -S . -B build/core -DBUILD_TESTING=OFF -DLO6RS_BUILD_EXAMPLES=OFF \
  -DLO6RS_WITH_DUKTAPE=OFF -DLO6RS_WITH_NODE=OFF -DLO6RS_WITH_LUA=OFF \
  -DLO6RS_WITH_PHYSFS=OFF -DLO6RS_WITH_QT=OFF -DLO6RS_WITH_IMGUI=OFF \
  -DLO6RS_WITH_NCURSES=OFF
cmake --install build/core --prefix "$HOME/.local"
```

Create a separate application directory containing `main.cpp` (copy the complete
[Door example](quickstart.md#start-with-a-native-object)) and this `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.20)
project(my_application LANGUAGES CXX)
find_package(lo6rs 0.1 CONFIG REQUIRED)
add_executable(my_application main.cpp)
target_link_libraries(my_application PRIVATE lo6rs::core)
```

From that separate directory:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/.local"
cmake --build build --config Debug
```

Run `my_application` from the build output directory. The program prints a
readable tree and exits successfully after round-trip, editing, validation and
undo checks. The target supplies C++20 and both LO6RS and bundled ILCPL include
requirements. On MSVC it also carries the selected `any` backend contract;
see [backend requirements](#type-erased-value-backend).

The example defines both providers. When splitting it into multiple source
files, keep each provider definition exactly once in the final program. The
installation exports headers, the core CMake target/config and license;
optional adapter sources/targets are not installed/exported. The independent
`lo6rs_installed_consumer` test builds and runs a separate consumer.

## Program-wide configuration

All participating translation units **within the same final program** (including adapter sources) must use the same `LO6RS_FORMAT_CONFIG` and localization extraction setting to avoid inconsistent inline/template definitions. Independent executables can select different configurations in the same CMake build. Format configuration selects a closed compile-time set, not a runtime plug-in. See [serialization.md](serialization.md#adding-a-format). The editor can select a readable format from that set at runtime. `LO6RS_COLLECT_LOCALIZATION` is distinct from choosing an active language pack. See [localization.md](localization.md).

## Troubleshooting

- Unresolved or duplicate `application_metadata_schema()`: supply one metadata provider (the empty macro is sufficient for the quick start). Do not duplicate the macro in headers.
- Unresolved or duplicate allocation provider functions: define exactly one provider, using the convenience macro or the application functions. See [memory.md](memory.md).

- A reflected class missing from startup enumeration when linked from a static archive: retain its defining TU with `LO6RS_LINK_CLASS` or equivalent; see [architecture.md](architecture.md).
- Compile/link failures for a custom value: ensure paired codecs for **every** configured format, and visible declarations/out-of-line definitions. For bases explicitly named in permissive reconstruction, ensure the typed unknown factory is defined and registered. Strict-only reflection does not require it.
- A missing SDK or Python error: install the requested dependency or explicitly select a reduced configuration for that run; do not count absent tests as passing.
- A resource reference default constructor fails: register index 0 before constructing non-nullable references, or choose a nullable descriptor. Catalogs must outlive their references.

## Migrating from the pre-release LORRS name

The project was renamed to **LO6RS** after the pre-rename PMR checkpoint.
Update `#include <lorrs/...>` to `<lo6rs/...>` (including
`<lo6rs/lo6rs.hpp>` for the umbrella header), `lorrs::` to `lo6rs::`,
`LORRS_` macro/option names to `LO6RS_`, and CMake package/target names
to `lo6rs`/`lo6rs::core` (adapter targets use the `lo6rs_` prefix).
Provide the allocator in exactly one translation unit as before, using
`LO6RS_DEFINE_DEFAULT_ALLOCATOR()` or definitions in `lo6rs::memory`.
Use a fresh build directory and reinstall headers/package metadata rather
than reusing a cache configured with the old option names. No compatibility
namespace, header aliases or duplicate provider symbols are supplied.

Ordinary serialization grammar, application-defined names and numeric
encodings are unchanged by the mechanical rename. Pre-release files that
refer to built-in programmatic class/list names such as `lorrs::CObject` or
`lorrs.classes` may need migration to their `lo6rs` equivalents; the rename
does not establish backward compatibility for experimental historical files.
Historical verification records intentionally retain the old spelling.
