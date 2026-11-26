# ALife — LO6RS integration demonstration

A small deterministic, terminal-based artificial-life simulation. Its purpose is
to exercise the library in an application with persistent data and a changing
population, not to model real ecosystems or supply a finished game engine.
No external graphics, assets, SDKs, Python, or clang-format are required to build
or run it.

## Build and run

From the repository root:

```sh
make alife
# Or, without GNU Make:
cmake -S . -B build
cmake --build build --target alife

# Inspect the original terrain, with no living creatures:
./build/lo6rs_alife level example/alife/samples/levels maze.level
# Inspect a committed, independently generated generation-400 checkpoint:
./build/lo6rs_alife inspect example/alife/samples/levels example/alife/samples/saves/maze-400.save

# Continue the checkpoint, preserving both inputs:
mkdir -p build/alife-data
./build/lo6rs_alife resume example/alife/samples/levels example/alife/samples/saves/maze-400.save build/alife-data/maze-500.save 100

# Generate new environments and run a new game:
./build/lo6rs_alife generate build/alife-data/levels 12345
./build/lo6rs_alife new build/alife-data/levels meadow.level build/alife-data/meadow-400.save 400

# Edit a reflected setting and save a separate level; start a new game on it:
./build/lo6rs_alife tune build/alife-data/levels/maze.level build/alife-data/levels/maze-tuned.level mutation_rate 25
./build/lo6rs_alife new build/alife-data/levels maze-tuned.level build/alife-data/tuned.save 400
```

Multi-configuration CMake generators may place the executable under a config
subdirectory (e.g. `build/Debug/lo6rs_alife.exe`). Examples can be disabled with
`-DLO6RS_BUILD_EXAMPLES=OFF`; the application is not installed with the core.

| Command | Arguments |
|---|---|
| `generate` | `LEVEL_DIRECTORY [SEED]` (default 20261126; seed 1–2147483645) |
| `level` | `LEVEL_DIRECTORY LEVEL_NAME` |
| `new` | `LEVEL_DIRECTORY LEVEL_NAME OUTPUT GENERATIONS` |
| `inspect` | `LEVEL_DIRECTORY SAVE` |
| `resume` | `LEVEL_DIRECTORY INPUT_SAVE OUTPUT GENERATIONS` |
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

## Environment and rules

All three levels are 32 × 20 grids, with solid perimeter walls. The generator
uses a seeded xorshift32 sequence to select feature placements and per-feature
parameters. Maze has alternating wall gaps, Meadow has more food patches, and
Volcanic springs has more hazards and springs and less ambient food. Predator
limits, starting populations, and mutation rates differ. Arbitrary seeds and
settings are not guaranteed to sustain a population; extinction is valid.

| Glyph | Type | Behavior |
|---|---|---|
| `.` | Empty | Walkable terrain |
| `#` | Wall | Impassable |
| `+` | Food patch | Adds energy to grazers, protects them from predation |
| `!` | Hazard | Subtracts configurable energy from either species |
| `~` | Spring | Adds configurable energy to either species |
| `g` | Grazer | Gains ambient food and patch energy |
| `H` | Hunter | Gains energy from consuming an adjacent unprotected grazer |

At each generation, creatures act in stored order. Each considers staying or
moving orthogonally, scores local energy effects and prey, and uses seeded random
exploration. Metabolism, age, energy, reproduction thresholds and a heritable
thrift trait affect survival. Birth splits parental energy; mutation may change
thrift. Newborns act next generation. Death removes the creature from the
population; the weak tracked reference follows a surviving creature when its
previous target expires. There is a global 140-creature cap and a configurable
hunter cap. Springs and protected food cells are deliberately simplified refuges,
not finite or realistically replenished resources.

Editable integer settings: `grazer_start`, `hunter_start`, `hunter_limit`,
`grazer_cost`, `hunter_cost`, `grazer_birth`, `hunter_birth`, `ambient_food`,
`prey_reward`, `mutation_rate`. LO6RS descriptors validate ranges; the application
validates cross-field constraints. The Text baseline includes every feature's
individual position and parameter, which can also be edited by hand before
starting a game. Existing saves require the exact referenced baseline.

## Persistence and architecture

- **Baseline** (`samples/levels/*.level`): reflected `Level` with settings, seed,
  and an ordered collection of shared polymorphic `Terrain` objects. No life
  forms, evolved state, or runtime grid is serialized here.
- **Checkpoint** (`samples/saves/*-400.save`): reflected `Game` with a retaining
  `ResourceIndex` naming the baseline, its FNV-1a fingerprint, generation,
  next creature ID, RNG state, and ordered shared polymorphic `Creature` objects
  (`Grazer` and `Hunter`). A weak tracked reference demonstrates object identity.
  The baseline terrain is not duplicated in the checkpoint.
- **Transient**: terrain and occupancy grids are rebuilt from the reflected data.
  Movement/energy updates are ordinary C++; no reflection lookup occurs in the
  simulation's per-creature hot loop.

The level catalog uses `StaticResourceList` and `discover_directory`. Names are
registered without loading; a retaining index does not load its level until
first dereference. The catalog loader reconstructs and validates the baseline
and computes its fingerprint over canonical Binary graph data. The game holds
its resource while active. Releasing it permits explicit purge. `LevelAsset`
exposes a `shared_ptr<const Level>`; deep immutability of its referenced terrain
is an application convention, not a LO6RS guarantee. No gameplay code mutates it.
The fingerprint detects accidental baseline changes, not malicious modification.

The two document families use separate graph class allowlists. They deliberately
reject unknown classes/fields: a simulator cannot safely infer the behavior of
an unknown creature or obstacle. The scene-tool example covers preservation
instead. `read_graph` temporarily owns every reconstructed node; ALife keeps
only the shared root because it uses no borrowed raw pointers. Keeping the
entire `ObjectGraph` alive during gameplay would unnecessarily retain dead life
forms. This is an important ownership consideration for live applications.

The simulation uses a fully explicit integer PRNG state and stored creature
order. No clock, pointer ordering, unordered-container iteration or platform
random distribution determines gameplay. The same version and baseline are
intended to replay deterministically. The sample formats and fingerprint are
not a stable cross-version game protocol; compatibility across future rule/schema
changes would need an explicit version/migration policy. Application checks are
not a security audit of the library's parsers or untrusted inputs.

## Verification

```sh
ctest --test-dir build -R '^lo6rs_alife_acceptance$' --output-on-failure
```

`acceptance.cmake` runs the actual CLI in fresh processes. It regenerates and
byte-compares all six committed fixtures, tests baseline and save round trips
through all three codecs, compares uninterrupted generation 500 with generation
400 + reload + 100, changes catalog index assignments, checks baseline
immutability, and rejects missing, altered, truncated, trailing or wrong-type
inputs and invalid edits/step counts/overwrites. The `self-test` also isolates
wall, feeding, healing, predation/refuge, birth, death and weak lifetime rules;
checks retention versus residency, purging, and reflected edit/undo/redo; and
verifies that both species survive the representative seeds.

The intentionally small demo validates composition of existing facilities, not
performance of large simulations, general-purpose AI, resource cycle collection,
script-driven behavior, GUI editing, or all remaining LO6RS roadmap items.
