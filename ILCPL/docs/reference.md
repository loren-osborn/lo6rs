# Formatting and API reference generation

ILCPL owns its own `.clang-format`, `Doxyfile` and maintenance scripts.
They are usable without the parent repository. CMake enables maintenance
commands in standalone builds; an embedding application may explicitly
request `ILCPL_DEVELOPER_TARGETS=ON` to expose the prefixed targets
`ilcpl-format`, `ilcpl-format-check`, `ilcpl-doxygen` and
`ilcpl-doxygen-markdown`. Ordinary consumers do not inherit these targets.

From the ILCPL directory, configure with `cmake -S . -B build`, then run
`cmake --build build --target <name>` with the unprefixed target names:

- `format`: format C++ sources, iterating up to five rewrite passes.
- `format-check`: check the working tree without modifying files.
- `doxygen`: generate HTML and XML under `build/doxygen` (or the selected
  CMake binary directory).
- `doxygen-markdown`: regenerate `docs/api` from the XML. Commit all generated
  changes, additions and deletions along with source changes.

Formatting requires clang-format 18 or newer and Python 3. Use
`ILCPL_CLANG_FORMAT` to specify the executable and
`ILCPL_CLANG_FORMAT_VERSION` to pin an exact major.minor.patch release.
The corresponding `LO6RS_` environment settings are inherited if the ILCPL
settings are absent, so the parent CI uses the same pinned formatter.
Doxygen and Python 3 are required for Markdown generation; use the Doxygen
version pinned in the parent CI workflow to regenerate checked-in reference
pages. Missing tools fail the explicit maintenance target, not the core build.

From LO6RS, `make format`, `make format-check`, `make doxygen` and
`make doxygen-markdown` run both projects' respective targets. Parent CI
checks both generated reference directories. Its installed pre-commit hook
also checks staged ILCPL source files against ILCPL's own staged style file.
The hook never rewrites source or index content. Standalone formatting and
reference generation do not require a Git checkout.
