# Source layout and subsystem boundaries

This guide explains where a contributor should start when changing LO6RS. Read
it before browsing implementation details; it describes the dependency
direction and the responsibility of each public header.

## Contents

- [Dependency direction](#dependency-direction)
- [Public headers](#public-headers)
- [Optional adapters](#optional-adapters)
- [Tests and examples](#tests-and-examples)
- [Choosing a change location](#choosing-a-change-location)

## Dependency direction

The core is header-only. The usual direction is from foundational value and
allocation contracts toward reflection, codecs, and finally graph/tree,
catalog, editor, and scripting facilities:

```text
memory / metadata contract
          ↓
unknown definitions → formats → reflection → serialization
                                      ↓
                         graph / tree / catalogs / editor
                                      ↓
                                  scripting
```

This is a conceptual map, not a promise that every declaration follows one
linear include chain. In particular, unknown-data types are shared by format
and reflection code so recovery can preserve evidence without depending on a
specific application.

## Public headers

The authoritative header-to-responsibility map is maintained in
[`docs/index.md`](../index.md#public-header-map). Start there, then use the
narrow header rather than `lo6rs/lo6rs.hpp` when adding an independent consumer.
The umbrella header is intentionally a convenience include, not a subsystem
boundary.

Public headers contain both contracts and inline implementations because the
core must remain header-only. A long header is therefore not automatically a
single runtime responsibility: templates and mutually dependent inline
operations may need to remain together. Before splitting one, preserve
independent inclusion, include order, compile-time diagnostics, and the
installed-package consumer test.

## Optional adapters

`src/` contains translation units for adapters that need an external SDK:
Duktape, Lua, Node/V8, Qt, ncurses, and ImGui. Their declarations live under
`include/lo6rs/` and are opt-in. Do not introduce an adapter dependency into
the core headers; update the corresponding CMake discovery and optional test
when changing one.

## Tests and examples

`tests/` is organized primarily by behavior: serialization and recovery,
catalogs, graph/tree reconstruction, editor behavior, memory contracts, and
consumer/build contracts. `tests/contracts/` contains compact contract suites;
`tests/documentation/` compiles executable guide examples. `examples/` shows
integrated use, while `examples/alife/` is an acceptance application rather
than a core implementation subsystem.

## Choosing a change location

1. Update the narrow public header that owns the contract.
2. Add a focused behavior or compile-contract test next to related tests.
3. Update the guide that explains the workflow, and add a Doxygen comment when
   the declaration has a non-obvious contract.
4. Run the affected test, `make format`, and then the complete suite before
   committing.

The current large headers are documented architectural exceptions: their
inline template dependencies make purely mechanical fragmentation harder to
understand. A future split should be proposed around a tested dependency
boundary, not a line-count boundary.
