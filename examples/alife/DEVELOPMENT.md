# Developing ALife

ALife exercises the public LO6RS interfaces in a deterministic application.
The [user guide](README.md) describes its commands, scenarios, formats and
ownership model. This guide locates the implementation and describes its build
and testing boundaries. These are private application components, not additional
installed LO6RS APIs.

## Contents

- [Source map](#source-map)
- [Reflection and persistence](#reflection-and-persistence)
- [Simulation boundaries and ordering](#simulation-boundaries-and-ordering)
- [Build and test](#build-and-test)
- [Remaining reorganization](#remaining-reorganization)

## Source map

| Component | Responsibility |
|---|---|
| `model/prototypes.hpp`, `model/prototypes.cpp` | Lazy living/wall/level catalogs, resource index types and startup prototype definitions. |
| `model/terrain.hpp`, `model/level.hpp` | Polymorphic terrain, level settings, owning baseline and migration schema. |
| `model/creature.hpp`, `model/creature.cpp` | Native creature hierarchy, inherited runtime bridge contract, semantic packed defaults. |
| `model/genome.hpp` | Embedded genetic values and inherited creature specialization. |
| `model/world.hpp`, `model/world.cpp` | Saved game and experiment ownership; validation of borrowed world membership. |
| `model/bookmark.hpp` | Bookmark and preview documents, custom bookmark codec. |
| `model/reflection.cpp` | Native class/property/method registration and compatibility profiles in their historical order. |
| `asset_format.cpp`, `format_config.hpp` | Example format inventory and contextual asset-header/body hooks. |
| `level.hpp`, `level.cpp` | Coordinate helpers, transient grids, validation and legacy schema conversion. |
| `persistence.hpp`, `persistence.cpp` | File selection, strict decoding, non-overwriting saves and lazy file-backed catalog discovery. |
| `simulation.hpp` | Checked application entry points: `advance`, world validation and role queries. |
| `simulation/rules.hpp` | Private rule interfaces, shared by the kernel and direct acceptance tests. |
| `simulation/random.hpp`, `simulation/random.cpp` | Explicit deterministic random state; no reflection dependency. |
| `simulation/creatures.cpp` | Creature construction via native or logical class factory, and role query. |
| `simulation/validate.cpp` | Saved-world invariants, membership, population, raster and genetic checks. |
| `simulation/steering.cpp` | Persistent target selection and local steering. |
| `simulation/fields.cpp` | Diffusion, sensory bias, trail costs, trait mutation and field deposition. |
| `simulation/clonal_birth.cpp` | Ordinary offspring creation, inheritance and placement. |
| `simulation/reproduction.cpp`, `simulation/founder_brood.cpp` | Mating eligibility, scheduled reproductive births and staged founder broods. |
| `simulation/cleanup.cpp` | Remove dead members and clear borrowed/weak links, even when externally retained. |
| `simulation/generation.cpp` | Sequential turn scheduling, generation phases and bounded advancement. |
| `scenarios/level_generation.hpp`, `scenarios/level_generation.cpp` | Seeded terrain construction and file-generation command. |
| `presentation.hpp`, `display.cpp` | Terminal rendering, argument validation and metadata inspection. |
| `localization.cpp` | Language selection, translation extraction and sample language pack. |
| `inspector.cpp`, `play.cpp` | Reflected editing, validation, paused/running commands and worker lifetime. |
| `support.hpp` | Application limits and requirement checks. |
| `main.cpp` | Remaining runtime class hosts, save context policy, game and scenario construction, acceptance tests and command dispatch. |
| `tests/model_contract.cpp` | Independent model/level/format linkage and behavioral contract. |
| `tests/simulation_contract.cpp` | Independent native kernel linkage, deterministic birth, invalid-world rejection and dead-member cleanup. |

## Reflection and persistence

The `model/` headers define native storage and class declarations. Keep
`LO6RS_BEGIN_CLASS` / `LO6RS_END_CLASS` definitions in `model/reflection.cpp`;
these are out-of-line definitions with startup registration. The inherited
`Creature` virtual-method contract is header-visible, so generated bridge
instantiations in different translation units see the same specialization.
`CellPosition`'s codec specialization is likewise header-visible in
`model/bookmark.hpp`. Do not put non-inline class registration definitions
into headers. Retaining resource accessors are defined once in
`model/prototypes.cpp`, so the native resource-index type and catalog identity
remain consistent across application components.

Maintain existing programmatic and human class/property names and ordering
when reorganizing source. Changes to native implementation files need not
change the serialized schema. The registration definitions remain in one TU
to preserve the observed startup ordering in metadata output. All targets
use the same `LO6RS_FORMAT_CONFIG="format_config.hpp"` inventory.

Document decoding keeps the graph population alive while checking that raw
companion links and weak parent links target valid world members. Only then
is root ownership returned. The terminal inspector owns editor history;
validation is an application concern. The simulation is not driven by
reflection on every generation, and transient grid/occupancy state does not
become part of the saved world.

## Simulation boundaries and ordering

Use `advance(Game&, int)` from `simulation.hpp` when running the application.
It validates the input world before stepping, rejects an invalid generation
count, rebuilds the terrain grid for each generation, removes destroyed walls
and validates the resulting world. The low-level `step(Game&, const Level&,
const Grid&)` is an internal rule-test seam: it assumes a valid live population
and a current grid. It does not perform the surrounding validation or remove
terrain. Invalid starting state and counts are rejected before advancement;
`advance` is not a general transaction that rolls back a partially executed turn.

The scheduler intentionally preserves this order:

1. Compute fertility, diffuse trail and mating fields, decrement cooldowns.
2. Build the transient occupancy grid and capture the initial population size.
3. Visit existing creatures in order, expressing genomes, selecting targets,
   moving, feeding, aging, learning and donating energy. Ordinary clonal
   births happen within the parent's turn; newborns do not act this generation.
4. Run the separate reproductive phase after all existing creatures have acted.
5. Remove dead members and clear their borrowed and weak observations, then
   deposit fields from survivors and increment the generation.
6. `advance` removes destroyed walls and clears their landmark aliases.

Do not reorder random draws, population traversal, donation map traversal or
birth placement when reorganizing the kernel. `Game::rng` is the complete
random state; `simulation/random.cpp` deliberately avoids implementation-defined
standard distributions. Ordinary newborns use the parent's logical class
factory; virtual movement permission is a native call to `permits_movement`.
The simulation does not know which optional engine supplies that method. It
also does not open files, select codecs, register script definitions or own
editor history. Temporary occupancy, fertility and population counters are
not part of the persistent schema.

## Build and test

For an engine-free build:

```sh
cmake -S . -B build-native -DLO6RS_WITH_DUKTAPE=OFF -DLO6RS_WITH_NODE=OFF -DLO6RS_WITH_LUA=OFF
cmake --build build-native --target lo6rs_alife lo6rs_alife_model_contract lo6rs_alife_simulation_contract
ctest --test-dir build-native --output-on-failure -R '^lo6rs_alife(.*acceptance|_(model|simulation)_contract)$'
```

The independent model contract deliberately does not link `main.cpp`,
persistence/application context, simulation, UI or engine hosts. It exercises
actual model factories, inherited unknown behavior, semantic defaults, lazy
catalog retention, legacy conversion, validation, asset headers and the custom
bookmark codec. The contract uses ALife's allocation and metadata providers
rather than the default library test providers. Its executable is registered
only when LO6RS tests and examples are enabled.

The independent simulation contract links that same model and the kernel,
without `main.cpp`, application persistence, UI or scripting hosts. It checks
birth ordering, deterministic replay, pre-advance validation and cleanup of
non-owning observations to a dead creature that an external owner still retains.
Both test targets use the application providers.

All engine hosts consume the same `lo6rs_alife_sources` inventory in the root
CMake file. Node builds additionally use `node_main.cpp`; the scripting hosts
use `javascript_behavior.cpp`. Follow the [user guide](README.md#runtime-defined-creature-behavior-optional)
for optional SDK configuration and invocation. Native builds must continue to
work without any scripting SDK; unavailable optional suites skip with diagnostics.

The CLI acceptance scripts cover deterministic generation/replay, native
identity, migration, localization, runtime classes and interactive editing.
For byte comparisons between processes, use `canonical` to normalize graph
identities. Normal address-derived save identities are deliberately not stable.

## Remaining reorganization

The persistent model, level operations, document I/O, presentation and native
simulation are separate. Runtime host/context policy, most scenario builders,
large acceptance tests and CLI dispatch still share `main.cpp`. They are
outstanding cognitive-optimization work, not accepted file-size exceptions.
Continue by extracting runtime host/context policy and cohesive scenario interfaces rather than
copying state or splitting arbitrary ranges. Preserve the existing deterministic
behavior, formats and acceptance tests.
