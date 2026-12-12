# Continuous integration (GitHub Actions)

The [CI workflow](../.github/workflows/ci.yml) builds the exact submitted source
on ordinary GitHub-hosted runners. It runs on pushes to `main`, pull requests
targeting `main`, and manual dispatch. It does not push commits, publish
releases, or require repository secrets. Fork PRs run with read-only repository
permissions; checkout does not retain credentials. New commits cancel obsolete
runs on the same ref, while compiler failures do not cancel other matrix jobs.

## Compiler and configuration matrix

| Runner | Compiler | Configuration | SDK profile |
|---|---|---|---|
| Ubuntu 24.04 x64 | GCC 14 | Debug, Release | Full |
| Ubuntu 24.04 x64 | Clang 18 | Debug | Core, ASan/UBSan and bounded libFuzzer |
| Ubuntu 24.04 x64 | Clang 18 | Release | Core |
| macOS 26 ARM64 | Apple Clang (runner Xcode) | Debug | Scripting and PhysicsFS |
| macOS 26 ARM64 | Apple Clang (runner Xcode) | Release | Core |
| macOS 26 Intel | Apple Clang (runner Xcode) | Debug | Core |
| Windows Server 2025 x64 | MSVC (Visual Studio 2026) | Debug, Release | Core |

The full Linux profile requires real Duktape, Node/V8 (matching runtime and
Node-API headers), Lua 5.4, PhysicsFS, ncurses, Qt Widgets and Dear ImGui SDKs.
The Apple ARM64 Debug profile installs and requires the four scripting/archive
SDKs through Homebrew; the GUI backends are exercised on Linux. Explicit `ON`
flags and `LO6RS_REQUIRE_SCRIPT_ENGINES=ON` make unavailable required dependencies
fail configuration. These profiles additionally reject any skipped CTest case.
Core profiles explicitly disable all optional SDKs and retain the intended
optional-test skip diagnostics. Node is not yet supported on Windows by this
repository; Windows SDK-enabled and GUI tests on other OSes remain additional
qualification tasks. Compiler and SDK patch versions can change with runner
image and package updates; formatting and Doxygen have separate exact pins.
The Windows lanes explicitly select `windows-2025-vs2026` and the
`Visual Studio 18 2026` generator (CMake 4.2 or newer) to investigate whether
a newer MSVC toolset resolves the runtime-value failures observed with VS 2022.
Update the runner label and generator together when migrating Visual Studio
versions; this does not raise the project's minimum CMake version. The Windows
jobs explicitly select the temporary Boost.Any backend and install its headers
and CMake metadata via vcpkg. GCC/Clang jobs retain the standard backend and
need no Boost dependency. See [backend selection](build.md#type-erased-value-backend).
The independent native standard-library probe stays in the test inventory but
is disabled when Boost is selected; LO6RS runtime-value tests remain required.

Every build includes tests, examples, installation support and benchmark smoke
tests. CTest runs its entire registered inventory, including negative compile
and link contracts, ALife and source/installed consumer tests. No test-name
filter is used. `--no-tests=error` prevents a missing test inventory from passing.
Build parallelism is limited to two jobs (including nested consumer builds).
Ordinary CI lanes allow two independent CTest processes; compile/link rejection
and nested native/configuration contracts and time-sensitive terminal/GUI tests
remain exclusive. Sanitized and gcov-instrumented lanes retain serial CTest
execution. No tests are filtered or relaxed by scheduling; full-matrix
qualification of the new scheduling remains outstanding. This is not an
assertion that the test-runtime aspiration has been met. CI uses a
300-second default per-test timeout for nested builds and a 60-second limit
for the runtime dispatch, runtime values, native probe and primary memory
contracts. Test-specific timeouts take precedence. MSVC test executables in
those groups direct CRT diagnostics to stderr instead of displaying dialogs;
assertions remain enabled; the four allocation sweeps have the iterator
bookkeeping exception described below. Direct runtime diagnostic
reruns also time out after 60 seconds, retaining their output, and the
supplemental CI diagnostic step is bounded to 15 minutes. Sanitized Clang
Debug uses AddressSanitizer (including leak detection) and non-recovering UBSan;
its additional reproducibly seeded libFuzzer run is bounded to 10,000 inputs.
Full compiler output (`build.log`), CTest JUnit XML, inventory, configuration
and test logs are retained as per-job artifacts for seven days, including on
failures when available. The build pipeline preserves the build's exit status
while capturing both standard output and standard error. On a failed MSVC
runtime dispatch or runtime value test, CI also runs the failed executable
again to record its full Windows exit status, then builds those targets in a
separate AddressSanitizer-enabled tree using the same configuration. The
script reads the primary build's `CMakeCache.txt` to reuse its Visual Studio
generator, platform, explicitly selected toolset and installation instance.
It reports a missing cache or unsupported generator rather than silently
selecting a different toolchain. The
`msvc-runtime-diagnostics.log` artifact retains the result; this is supplemental
diagnostics, never a replacement for or override of the original CTest result. The instrumented build retains `/EHsc` and RTTI; exception unwinding is essential for the lifetime and rollback contracts. The runtime-values executable also runs an isolated `--native-probe` CTest case to distinguish exceptions during aligned allocation, `std::any` construction/copy, and placement construction from LO6RS-owned storage failures. The independent standard-library probe is not a required test under the Boost backend.
The targeted step requires the Visual Studio ASan component already installed
on the runner; if unavailable, its setup failure is retained in the log.

### Debug test progress

The cooperative ALife acceptance test and the catalog, editor, owned-value and
editor-publication memory contracts report their major test phases on stderr.
CTest retains this output for failed tests in its console log, JUnit report and
`Testing/Temporary/LastTest.log`. A last reported phase is a starting point for
investigation, not proof of the cause of a failure. The editor-publication
contract also uses the existing noninteractive CRT reporting setup. These
changes do not relax any assertions or alter the expected test outcomes.
On failure, the diagnostic script also reruns these five named contracts to
capture their native Windows exit statuses. In MSVC Debug, the test-only
termination handler also reports whether an active C++ exception is present.
If the Windows SDK console debugger
is already installed, it attempts to capture the abort or exception call stack;
otherwise the native exit status is still recorded. No debugger is downloaded,
and the original CTest failure remains authoritative. ALife's MSVC executable
reserves an 8 MiB main-thread stack for its deliberately deep application graph
fixtures, without changing the library's limits, checks or consumer link options.
The subsequent MSVC Debug CI run passed the cooperative acceptance test.
Its four remaining allocation-failure tests terminated with an active
`std::bad_alloc`; debugger stacks identified the MSVC STL container proxy
allocation in each case. The Debug STL can allocate its iterator bookkeeping
inside non-throwing operations, so intentionally failing such an allocation
can terminate the process before LO6RS can handle the exception.

The four affected allocation-failure sweeps now use separate MSVC test
executables configured with `_ITERATOR_DEBUG_LEVEL=0` in Debug. They still use
the normal Debug CRT and the same LO6RS failure-injecting allocator, assert
rollback and check for leaks. All other tests retain the compiler's ordinary
iterator-debugging configuration, including the non-sweep cases in
`lo6rs_memory_contracts`. The separate executable compiles its own metadata
provider to avoid mixing incompatible STL configurations. No iterator flag is
exported to consumers, and no sweep is skipped or converted into a passing
termination. See [Microsoft's iterator debug level documentation](https://learn.microsoft.com/en-us/cpp/standard-library/iterator-debug-level).

This is a test-configuration workaround, not a repair of the Microsoft STL or
proof of recovery from every allocation failure in its ordinary Debug mode.
Applications using a failing allocation provider with Debug iterator proxies
can still encounter the STL limitation. Windows CI qualification of this
change is pending.

## Compiler warnings are errors

All nine compiler/SDK lanes and the instrumented coverage lane enable
`LO6RS_WARNINGS_AS_ERRORS=ON` and `ILCPL_WARNINGS_AS_ERRORS=ON`. They apply
`/WX` on MSVC and `-Werror` on GCC and Clang to project-owned executables,
object libraries, archives and modules, including the independent consumer
contracts. Strict GCC builds additionally enable `-Wswitch-unreachable`,
`-Wduplicated-cond`, `-Wduplicated-branches` and `-Wlogical-op`; strict Clang
and Apple Clang builds enable `-Wunreachable-code-aggressive`. These are
supplemental diagnostics, not equivalents of every MSVC C4702 case. None of
the private strict warning flags are exported through `lo6rs::core`,
`ilcpl::core` or the source-built SDK interfaces; ordinary consumer builds
default to `OFF`. The parent strict option also enables the
embedded ILCPL policy, while ILCPL can be built strictly on its own.

The supplemental build-log check rejects compiler warnings that may bypass
compiler severity switches, especially MSVC driver D9025. Nested consumer
contracts check their captured output too. Negative compile/link contracts
require the intended diagnostic and reject unrelated warning-as-error failures.
The compiler-policy fixture deliberately verifies both warning success and
fatal-warning failure, and verifies the compiler-specific control-flow
diagnostics with deliberately invalid probes. The MSVC deprecation probes
both explicitly enable `/W4` so that C4996 is active independently of the
generator defaults; only the strict probe enables `/WX`. The contract
requires the actual deprecation diagnostic and its expected severity, not
merely a matching source-code string or an unsuccessful build. The expected
diagnostics are isolated from the ordinary build. The no-runtime variants remove inherited
MSVC `/EH` and `/GR` options in their own directory scope before selecting
the disabled policy;
normal targets retain the original settings and the enclosing cache is unchanged.

To reproduce strict compilation locally, use the ordinary configure command
with `-DLO6RS_WARNINGS_AS_ERRORS=ON -DILCPL_WARNINGS_AS_ERRORS=ON`, then build
and test normally. For a captured successful build, use
`cmake -DLOG=path/to/build.log -P tools/scripts/check-compiler-warnings.cmake`.
Package-manager deprecations, GCC informational ABI notes and Doxygen parser
warnings are not promoted by this compiler gate. The reference freshness gate
remains separate.

## Formatting and reference gates

The separate formatting and reference jobs use clang-format **23.1.1** and
Doxygen **1.18.0**, the versions recorded in the understandability baseline.
The formatter is installed from PyPI with an exact version; the Doxygen Linux
binary comes from the upstream release download and is checked against its
published SHA-256. Both tool contracts are tested, then the real tools run.
Do not change the pins independently of their resulting source/reference changes.

- `make format-check` checks the working tree without modifying C++ files.
- `make doxygen-markdown` removes each project's previous build-tree Doxygen
  output, generates fresh XML and HTML, and regenerates Markdown while removing
  obsolete generated pages; then
  `python3 -B -S tools/scripts/check-reference.py` fails if the generated tree
  differs from the Git snapshot, including new, deleted, staged or ignored
  pages. It also rejects a missing committed reference. This checker expects
  to run from a checkout containing the reference; it does not generate it.
- Reference failures show Git status and a diff summary, and retain the
  regenerated pages and tracked diff as an artifact. Doxygen parser warnings
  are still reported but not made globally fatal (see [reference.md](reference.md)).

To reproduce these gates from a clean checkout with the same versions installed:

```sh
export LO6RS_CLANG_FORMAT_VERSION=23.1.1
make format-check
# If it fails, run make format, review, and commit the resulting changes.
doxygen --version  # must be 1.18.0 to reproduce CI output
make doxygen-markdown
python3 -B -S tools/scripts/check-reference.py
# If it fails, review git status --short -- docs/api and git diff -- docs/api.
# Commit all intended additions, changes and deletions, then rerun from clean HEAD.
```

Run tooling regressions independently, without installing either generator:

```sh
python3 -B -S tests/formatting/test_tools.py -v
python3 -B -S tests/documentation/test_doxygen_markdown.py -v
python3 -B -S tests/ci/test_reference_check.py -v
python3 -B -S tests/ci/test_msvc_runtime_diagnostics.py -v
```

The first command uses POSIX shell/Git fixtures, and is intended for Unix-like
hosts. The reference freshness tests are also registered with standalone CTest
when Python and Git are available. See [build.md](build.md) for manual CMake
profiles, and the workflow for the precise CI flags and package lists.

## Enable the workflow on GitHub

1. Import the Git bundle as a fast-forward, and push `main` to the existing
   repository. The workflow is discovered from `.github/workflows/ci.yml`; no
   separate CI service or runner registration is needed.
2. In repository **Settings > Actions > General**, enable GitHub Actions and
   allow GitHub-authored actions. Read-only default workflow permissions are
   sufficient. Use the ordinary hosted runners; no paid larger runner is needed
   for this public repository. See [Actions settings](https://docs.github.com/en/repositories/managing-your-repositorys-settings-and-features/enabling-features-for-your-repository/managing-github-actions-settings-for-a-repository).
3. Open **Actions > CI**. The push normally starts the workflow automatically.
   Use **Run workflow** on `main` to run it manually. Open each job's configure,
   build and CTest logs, and inspect its artifacts if it fails.
4. After a successful real run, optionally require the eleven individual job
   status checks (nine build jobs, C++ formatting and Generated API reference)
   in a `main` branch rule/ruleset. Enable pull requests if you want changes
   validated before merge. Do not require these checks until their first run has
   established their names and the initial portability/reference differences
   have been resolved. See [branch protection](https://docs.github.com/en/repositories/configuring-branches-and-merges-in-your-repository/managing-protected-branches/managing-a-branch-protection-rule).

A failed initial hosted run is actionable evidence, not a reason to remove
compiler lanes or disable tests. Reproduce and correct the relevant failure,
then rerun CI. No hosted execution is claimed merely because this workflow is
present in Git.
