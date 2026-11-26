# ALife — LO6RS integration demonstration

A small deterministic terminal-based artificial-life simulation. Its purpose is
to exercise the library with persistent data, named resource dependencies,
interactive editing and a changing population, not to model real ecosystems or
supply a finished game engine. No external graphics, assets, SDKs, Python, or
clang-format are required to build or run it.

## Build and run

From the repository root:

```sh
make alife
# Or, without GNU Make:
cmake -S . -B build
cmake --build build --target alife

# Inspect the original terrain, with no living creatures:
./build/lo6rs_alife level example/alife/samples/levels maze.level
# Inspect and play a generation-400 checkpoint, without its source level file:
./build/lo6rs_alife inspect example/alife/samples/saves/maze-400.save
./build/lo6rs_alife play example/alife/samples/saves/maze-400.save

# Continue a checkpoint or extract its original level:
mkdir -p build/alife-data
./build/lo6rs_alife resume example/alife/samples/saves/maze-400.save build/alife-data/maze-500.save 100
./build/lo6rs_alife extract-level build/alife-data/maze-500.save build/alife-data/original.level

# Generate new environments and run a new game:
./build/lo6rs_alife generate build/alife-data/levels 12345
./build/lo6rs_alife new build/alife-data/levels meadow.level build/alife-data/meadow-400.save 400
./build/lo6rs_alife play-new build/alife-data/levels maze.level

# Edit a reflected setting and start a new game on the resulting level:
./build/lo6rs_alife tune build/alife-data/levels/maze.level build/alife-data/levels/maze-tuned.level mutation_rate 25
./build/lo6rs_alife new build/alife-data/levels maze-tuned.level build/alife-data/tuned.save 400
```

Multi-configuration CMake generators may place the executable under a config
subdirectory (e.g. `build/Debug/lo6rs_alife.exe`). The executable links the
standard C++ threading support using CMake `Threads::Threads`. Examples can be
disabled with `-DLO6RS_BUILD_EXAMPLES=OFF`; ALife is not installed with the core.

| Command | Arguments |
|---|---|
| `generate` | `LEVEL_DIRECTORY [SEED]` (default 20261126; seed 1–2147483645) |
| `level` | `LEVEL_DIRECTORY LEVEL_NAME` |
| `new` | `LEVEL_DIRECTORY LEVEL_NAME OUTPUT GENERATIONS` |
| `inspect` | `SAVE` |
| `resume` | `INPUT_SAVE OUTPUT GENERATIONS` |
| `play` | `SAVE` |
| `play-new` | `LEVEL_DIRECTORY LEVEL_NAME` |
| `extract-level` | `SAVE OUTPUT_LEVEL` (original, not current, terrain) |
| `canonical` | `SAVE` (sequential-ID Text comparison export to stdout; not a playable save) |
| `tune` | `INPUT_LEVEL OUTPUT_LEVEL SETTING VALUE` |
| `self-test` | `LEVEL_DIRECTORY` (expects the three default names and representative viable settings) |

Output paths must not already exist, and their parent directories must exist
(except `generate`, which creates its level directory). These are single-process,
non-overwriting writes, not transactional or concurrency-safe file replacement.
A failed write may leave an incomplete output; discard it and retry with a new
path. Generation counts are bounded to 1,000,000 total. A zero-generation resume
is useful for lossless format conversion. `.bin` and `.wire` use the illustrative
Binary and Wire codecs; `.save` and `.level` use Text. Level discovery only reads
`.level` files. Use `.level` for tuned baselines to be discovered.

The previous ALife revision used a graph-encoded baseline and a save that named
an external level. This revision intentionally changes both schemas and the
`inspect`/`resume` argument lists. The six included fixtures were regenerated;
there is no automatic migration of old example files. The core formats and
public library interfaces have not changed.

## Interactive play and object inspection

`play` and `play-new` start paused, displaying the field with zero-based X/Y
coordinates (X rightward, Y downward). Enter a command and press Return.

| Command | Effect |
|---|---|
| `run` | Advance automatically at approximately ten generations per second; display every tenth generation. |
| `pause` | Stop advancing and display the current field. |
| `step N` | While paused, advance exactly N generations. |
| `show` | Display the current field. |
| `edit X Y [terrain\|creature]` | While paused, inspect an object at that cell. If no layer is named, prefer the creature over the terrain. |
| `save PATH` | While paused, write the complete game to a new path. |
| `quit` | Exit without implicitly saving. |

The object inspector enumerates native instance properties using
`editor::Session`. Use the programmatic field name printed by the inspector:

```text
edit 0 0 terrain
set hp 4
set wall_type "brittle"
undo
redo
list
back
save build/alife-data/edited.save
run
pause
```

This example changes a stone wall's instance HP and then selects a named wall
prototype. The original level remains untouched. A prototype reference is edited
using the Text codec's quoted resource name; the inspector lists the available
names and displays the shared prototype's reflected properties separately and
read-only. Creature energy, position, age, thrift and `living_type` can similarly
be edited. Creature reference fields display quoted editor-session labels such
as `"creature-42"` and `"terrain-5-7"`; use `set creature_target "creature-42"`
or `set food_target "terrain-5-7"` to assign an existing object, and `""` to
clear a reference. These labels are local to the paused inspection session,
not persistent object IDs. The next turn may replace a role-inappropriate
intention. Self-targets and references of incompatible class are rejected. Terrain parameters are reflected, too. `undo` and `redo` are scoped to
one inspection session; `back` exits the inspector and discards that history.
The application rejects invalid coordinates, overlapping terrain or creatures,
blocked positions, unknown prototype names, HP outside the selected prototype's
range, invalid identities, or exceeding the hunter cap. Cross-field validation
uses the LO6RS editor's undo to revert the attempted mutation. To change a wall
to a prototype with a lower maximum HP, lower the instance HP first.

A worker advances the game only while running. All simulation, editing,
serialization, and resource catalog access is serialized by an application mutex;
this is not a claim of general LO6RS thread safety. Editing, saving and manual
stepping are rejected while running. EOF or `quit` terminates the worker safely.
This is a coordinate-driven, line-based interface, not a mouse/cursor-driven
editor or a full-screen graphical level editor.

## Environment and rules

All three generated levels are 32 × 20 grids, with stone perimeter walls. The
seeded xorshift32 generator selects placements and per-feature parameters. Maze
has alternating wall gaps and interior brittle walls and gates, Meadow has more
food patches, and Volcanic springs has more hazards and springs and less ambient
food. Predator limits, starting populations and mutation rates differ. Arbitrary
seeds and settings are not guaranteed to sustain a population; extinction is valid.

| Glyph | Type | Behavior |
|---|---|---|
| `.` | Empty | Walkable terrain |
| `#` | Stone wall | Impassable and indestructible |
| `%` | Brittle wall | Hunters can damage and eventually remove it |
| `=` | Gate | Only scouts can pass through it |
| `+` | Food patch | Adds energy to grazers/scouts, protects them from predation |
| `!` | Hazard | Subtracts configurable energy from either role |
| `~` | Spring | Adds configurable energy to either role |
| `g` | Grazer | Gains ambient food and patch energy |
| `s` | Scout | Grazer-like, with distinct reproduction/lifespan and gate access |
| `H` | Hunter | Gains energy from consuming adjacent unprotected prey |

Every generation, creatures act in stored order. Each considers staying or
moving orthogonally, scores local energy effects and prey, and uses seeded random
exploration. Hunters remember a prey creature; grazers/scouts remember a threat
and a food patch. These are actual reflected weak object references, not copied
coordinates or custom integer IDs. An existing target persists across turns and
save/reload until invalid; local Manhattan-distance steering biases movement
towards prey/food or away from threats. This is deliberately not a maze-solving
pathfinder. Multiple creatures can pursue or flee the same being, or share a food
patch. Dead creature targets are cleared, and newborns acquire intentions when
they first act. A hunter can damage one obstructing destructible wall per turn;
a wall at zero HP is removed at the end of that generation. Metabolism, age,
energy, reproduction thresholds and a heritable thrift trait affect survival.
Birth splits parental energy, inherits its prototype and may mutate thrift.
Newborns act next generation. Death removes the creature from the population;
the weak tracked reference follows a surviving creature if its previous target
expires. A strong terrain landmark is cleared if that terrain is destroyed.
There is a global 140-creature cap and a configurable hunter cap.

Editable baseline integer settings: `grazer_start`, `hunter_start`, `hunter_limit`,
`ambient_food`, `prey_reward`, `mutation_rate`. Initial grazers include scouts.
Metabolism, reproduction and lifespan moved from level settings to living-type
prototypes. The simulator is a toy ecology; food and springs are not finite or
realistically replenished resources.

## Named prototypes versus instance values

Two typed, static, lazily loaded LO6RS resource catalogs hold reflected
prototype objects. Names are identical in their human and programmatic domains
for ease of typing. The wall-type catalog declares a dependency on the living-type
catalog, and its `passable` property is a reflected vector of non-nullable
retaining indices with the owner tag enforcing that dependency.

| Wall prototype | Maximum HP | Destructible | Passable living types |
|---|---:|---|---|
| `stone` | 100 | No | None |
| `brittle` | 4 | Yes | None |
| `gate` | 20 | No | `scout` |

| Living prototype | Predator | Metabolism | Reproduction threshold | Lifespan |
|---|---|---:|---:|---:|
| `grazer` | No | 1 | 32 | 65 |
| `scout` | No | 1 | 35 | 75 |
| `hunter` | Yes | 1 | 45 | 85 |

`Wall` owns a `WallRef` (`ResourceIndex`) plus position and current HP. Every wall
of the same type resolves to the same prototype; damage changes the instance,
not the prototype or another wall. A `Creature` similarly owns a `LivingRef` and
its independent ID, position, energy, age and thrift. Living behaviors use the
prototype's parameters instead of duplicated per-instance settings or C++
Grazer/Hunter subclasses. Polymorphic `Terrain` subclasses remain in the runtime
graph. Nullable instance reference descriptors allow default construction before
graph reconstruction; application validation requires a real named prototype.

The prototype definitions are fixed, built-in assets of this demo executable.
They are not serialized by value in the level or saved game. Both files store
retaining resource references as names; this intentionally exercises the
separate catalog architecture. The same compatible prototype definitions must
be available in the reader. A different insertion order is safe, but altering
prototype behavior between versions could change replay; this is not a
version-independent protocol. Global prototype editing and external prototype
files are outside the scope of this small demo.

## Persistence and architecture

- **Baseline** (`samples/levels/*.level`): a `Baseline` derived from reflected
  `LevelSettings`, with an inline `vector<TerrainSpec>`. `write_object` /
  `read_object` and `object_type<TerrainSpec>()` produce an actual nested value
  tree, without graph identity tables. Each terrain record has kind (0 wall,
  1 food, 2 hazard, 3 spring), X/Y and a parameter (current HP, nutrition,
  damage or healing); the wall-only field is a typed named resource reference.
  There are no living creatures or shared object references in the baseline.
- **Checkpoint** (`samples/saves/*-400.save`): a reflected `Game` owns an inline
  copy of the original baseline, a shared mutable `Level` materialized from
  it, ordered shared `Creature` objects, generation, next ID and RNG state.
  The current `Level` contains polymorphic terrain instances, including their
  current HP and edits; removed walls disappear from the live world but remain
  in the original tree. The original level file can be moved, deleted or
  modified without affecting the save. `extract-level` exports the original
  tree (for the same codec, the generated fixture is byte-identical).
- **DAG sharing**: `Game::landmark` and `Level::terrain` own the same terrain
  instance through two distinct shared-pointer paths. `Game::tracked` is a weak
  reference to a creature from `Game::creatures`. Graph reconstruction restores
  actual object identity and common shared ownership, not independent copies.
  Each creature also has reflected `creature_target` and `food_target` references
  used by the movement kernel. Multiple creatures may reference the same creature
  or food object. Ownership remains a DAG; nonowning edges may form cycles (for
  example, a hunter pursuing a grazer that is fleeing it). Weak references avoid
  keeping removed creatures alive. A target is restored to the exact instance in
  the population or terrain collection, not a duplicate or a newly selected target.
- **Transient**: terrain and occupancy grids are rebuilt from reflected data.
  Movement and energy updates are ordinary C++; reflection is not used for
  every operation in the simulation kernel.

The human-readable `Text` codec is exercised in two distinct document grammars:
plain inline object-tree documents (`write_object`/`read_object`) and addressed
object-graph documents (`write_graph`/`read_graph`, with `Classes`, `Identities`
and `Objects` tables). These are two modes of the existing codec rather than two
separately registered `Format` types. The tree does not contain object references;
named prototype resource references are a separate mechanism. No graph identity
context is needed for the baseline.

Saves use LO6RS `ObjectIdentityEncoding::address32`: 32-bit session-local opaque
identities derived from native addresses, with collision resolution. They are
not memory addresses to dereference after loading. Different processes can
produce different identity tokens even for equivalent game state. Accordingly,
`canonical` exports a sequential-ID graph for deterministic comparison, and
regression tests also assert pointer equality of reconstructed aliases. Normal
save files continue to use address32 in Text, Binary and Wire.

The original level catalog remains a useful lazy source for new games and level
inspection. Creating a game materializes a separate world and copies the tree;
it does not hold a retaining index to the level file. Unused source levels can
be purged even though the game is still playable. The prototype catalogs are
retained by instances and by the original tree's wall records. Purging a wall
prototype releases its living-type dependencies. The runtime graph reader uses
a known-class allowlist and rejects unknown classes and fields; arbitrary
unknown behaviors cannot safely be simulated. `read_graph` temporarily owns
all reconstructed nodes; ALife retains the root rather than that additional
ownership table, so dead creatures can expire normally.

The explicit integer PRNG and ordered populations make replay deterministic
within the same game rules and compatible prototype definitions. This is not a
security audit or a stable cross-version game protocol.

## Verification

```sh
ctest --test-dir build -R '^lo6rs_alife_acceptance$' --output-on-failure
```

`acceptance.cmake` runs the actual CLI in fresh processes, verifies plain-tree
baselines and address32 saves, extracts and byte-compares embedded original
levels, canonicalizes the golden saves and checks generation 500 against
400 + reload + 100 across all three codecs without access to the original
level files. The script also shifts both prototype catalogs' runtime indices
using the test-only `ALIFE_SHIFT_PROTOTYPES` environment flag, tests reflected
baseline tuning, drives the actual live pause/edit/save workflow, and rejects
invalid edits, input files and generation counts. `self-test` supplements the
CLI tests with pointer-identity checks, prototype sharing and independent
instance state, lazy dependency retention and purge, gate traversal, wall
destruction, weak lifetime, feeding, healing, predation, birth and deterministic
replay. Golden checkpoint comparisons normalize graph identities, not data. A controlled
three-creature/two-food graph tests shared targets, reciprocal weak references,
mutation visible through aliases, reference editing/undo/redo, self-reference
rejection and target lifetime in each codec. Every generated generation-400
checkpoint is additionally checked for non-null creature and food references,
shared targets, and exact pointer identity against the reconstructed owning
collections.

The small example validates composition of existing library facilities, not
large-scale simulation performance, resource-cycle collection, general-purpose
AI, script-driven behavior, GUI editing or all remaining roadmap items.
