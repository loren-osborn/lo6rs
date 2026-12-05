# Experimental LO6RS ALife legacy migration fixtures

These two unmodified files are copied from `examples/alife/samples/levels/maze.level`
and `examples/alife/samples/saves/maze-400.save` at synchronized revision
`9d0a51a` (paths shown at their current location after the directory move). They use the former counted Text sequence grammar, `TerrainSpec`
records (`Kind`, `CParameter`), and, in the save, parallel `Classes`, `Identities`
and `Objects` tables with decimal address32 tokens. They are not historical
Velocity files. `SHA256SUMS` records their original byte identity.

These are read-only test inputs for the explicit legacy migration path,
not files for normal ALife loading or new-format writing after migration.
The migration test should compare level extraction, semantic terrain and
creature state, named resources, sharing and weak aliases, and continuation
from generation 400 to 500 against the original accepted simulation. Test
old-to-new conversion with the legacy schema/codec, not the current native
numeric values by coincidence. The `migrate-legacy-level` and `migrate-legacy-save` commands and `lo6rs_alife_tree_acceptance` now test conversion and comparison against current assets. See the [migration plan](../../../docs/text-format-revision.md).
