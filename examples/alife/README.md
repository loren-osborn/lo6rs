# ALife — LO6RS integration demonstration

The example owns its packed `alife::CImage` value and historical codec in
[`model/image.hpp`](model/image.hpp). LO6RS provides generic byte-buffer
storage and explicit Binary layout declarations; the example's `image-v1`
representation and validation remain unchanged. No core image header is required.

A small deterministic terminal-based artificial-life simulation. Its purpose is
to exercise the library with persistent data, named resource dependencies,
interactive editing and a changing population, not to model real ecosystems or
supply a finished game engine. No external graphics, assets, SDKs, Python, or
clang-format are required to build or run it.

## Contents

- [Quick start](#quick-start) and [command reference](#command-reference)
- [Runtime-defined behavior](#runtime-defined-creature-behavior-optional)
- [Cooperative colonies](#cooperative-colonies-opt-in-stress-scenario), [genomes and experiments](#genetic-creatures-and-branching-evolution-experiments-opt-in), [ecology](#habitat-polygons-and-color-sensitive-creatures-opt-in), [evolving trails](#evolving-pheromone-ecology-opt-in), [reproduction](#reproductive-ecology-opt-in), and [learned trails](#mutable-pheromone-fields-and-acquired-preferences-opt-in)
- [Reproduce an experiment](#reproduce-an-experiment)
- [Interactive play and object inspection](#interactive-play-and-object-inspection)
- [Environment and rules](#environment-and-rules), [prototypes](#named-prototypes-versus-instance-values), and [persistence](#persistence-and-architecture)
- [Additional library demonstrations](#additional-library-demonstrations) and [feature coverage](#feature-coverage-map)
- [Verification](#verification), [native object copy conventions](#native-object-copy-conventions), and [allocation measurements](#measure-provider-allocations)
- [Composite editing and localization](#composite-editing-and-localization-extraction)
- [Developer source map and build boundaries](DEVELOPMENT.md)

## Quick start

From the repository root:

```sh
make alife
# Or, without GNU Make:
cmake -S . -B build
cmake --build build --target alife

# Inspect the original terrain, with no living creatures:
./build/lo6rs_alife level examples/alife/samples/levels maze.level
# Inspect and play a generation-400 checkpoint, without its source level file:
./build/lo6rs_alife inspect examples/alife/samples/saves/maze-400.save
./build/lo6rs_alife play examples/alife/samples/saves/maze-400.save

# Continue a checkpoint or extract its original level:
mkdir -p build/alife-data
./build/lo6rs_alife resume examples/alife/samples/saves/maze-400.save build/alife-data/maze-500.save 100
./build/lo6rs_alife extract-level build/alife-data/maze-500.save build/alife-data/original.level

```

Multi-configuration CMake generators may place the executable under a config
subdirectory (e.g. `build/Debug/lo6rs_alife.exe`). The executable links the
standard C++ threading support using CMake `Threads::Threads`. Examples can be
disabled with `-DLO6RS_BUILD_EXAMPLES=OFF`; ALife is not installed with the core.
Missing or disabled scripting adapters leave native ALife available and mark
their acceptance suites as skipped. Use `-DLO6RS_REQUIRE_SCRIPT_ENGINES=ON`
when a requested adapter is required, as in the dedicated builds below.

## Runtime-defined creature behavior (optional)

Ordinary commands, sample files and native gameplay remain unchanged. With
`LO6RS_WITH_DUKTAPE=OFF`, the native executable and engine-neutral runtime
class demonstration build without a JavaScript engine. Standalone builds use
`AUTO` by default to discover optional SDKs; missing SDKs do not prevent native
ALife from building. Prefix a command with
`--runtime` to opt into the engine-neutral declaration and native callable
provider. A new game uses a mixture of ordinary creatures and two logical
runtime classes, **Cautious grazer** and **Patient hunter**, alternating within
each role. Both use the same internally generated native `CCreature` runtime bridge; neither
threshold nor patient flag is a compiled member. Their reflected, bounded
`threshold` property is the minimum energy for movement (defaults 24 and 30).
The hunter also has a `patient` Boolean (default true); false disallows
movement. Native movement enable/rest controls still take precedence. Aging,
metabolism and reproduction continue while stationary. Newborns preserve the
parent's logical class but initialize additional slots at their semantic
defaults (not a genetic inheritance policy). The native thrift mutation rule
is unchanged.

```sh
mkdir -p build/alife-data
./build/lo6rs_alife --runtime new examples/alife/samples/levels maze.level build/alife-data/mixed.save 0 42
./build/lo6rs_alife --runtime play build/alife-data/mixed.save
# In the inspector, a runtime creature exposes threshold and, for hunters, patient.
./build/lo6rs_alife --runtime behavior-edit build/alife-data/mixed.save build/alife-data/edited-mixed.save 2 100
./build/lo6rs_alife --runtime resume build/alife-data/edited-mixed.save build/alife-data/mixed-12.bin 12
# Withhold the provider: recovery is inspection/re-export only, never simulation.
./build/lo6rs_alife recover build/alife-data/mixed.save build/alife-data/recovered.save
cmp build/alife-data/mixed.save build/alife-data/recovered.save
./build/lo6rs_alife --runtime resume build/alife-data/recovered.save build/alife-data/restored.save 12
./build/lo6rs_alife --runtime behavior-test
```

`--runtime` can also prefix `inspect`, `canonical`, `extract-level`, `resume`
and `play-new`. Class definitions are registered on demand from an explicit
application whitelist; names in input files are not executable. ALife's own
linked metadata provider declares optional `behavior_family` class metadata
and `units` property metadata. The declarations exercise typed metadata,
semantic defaults, ordinary reflection, editor undo/reset and native virtual
dispatch via the engine-neutral `CClassDeclarations` interface.

For actual JavaScript behavior, configure a separate build with
`-DLO6RS_WITH_DUKTAPE=ON` (Duktape headers/library or the existing explicit
Debian ABI option are required) and use `--js` in place of `--runtime`.
The optional application adapter resolves two trusted built-in JavaScript
functions, using exactly the same declarations and save layout. The C++
provider and JS provider produce the same decisions and deterministic replay;
no core or simulation algorithm depends on Duktape. `--js` fails clearly in
an engine-free build. The two built-in `--js` declaration records originate
from the host; the separate `--species` mode below instead accepts a
JavaScript-originated schema. No engine is required for native play or runtime
classes. Long-lived callable/session scaling remains future work.

Without a provider, normal `resume`/`play` rejects a save with unresolved
classes. `recover INPUT.save OUTPUT.save` is an explicit recovery-only command:
only the two known demo behavior names may be unresolved, and their inferred
native base must be `CCreature`. It prints shared-class sample counts and
provisional promoted property diagnostics. It retains the original graph
identity context, validates the native world, and writes the original Text
representations unchanged for these generated checkpoints. It rejects unknown
properties on otherwise native classes and never executes recovered behavior.
Default Binary/Wire are positional and cannot recover missing definitions;
use the authoritative provider to load those formats. Recovery is not general
file repair or a guarantee of byte-exact replay of arbitrary external files.

### Independently authored JavaScript species

With a JavaScript-enabled build, explicitly select a trusted script before
creating or loading a world. The sample declares both `RoamingGrazer`, derived
from native `alife::GeneticCreature`, and `AlertScout`, derived from the first
script-defined class. Their logical names, reflected properties, defaults,
metadata and movement methods are authored in JavaScript; neither class
requires a handwritten native bridge or recompilation when its script changes.
The script uses the engine-neutral declaration vocabulary described in
[`runtime-classes.md`](../../docs/runtime-classes.md).

```sh
mkdir -p build/alife-data
./build/lo6rs_alife --species examples/alife/samples/scripts/genetic-species.js species-demo AlertScout build/alife-data/scout.save
./build/lo6rs_alife --species examples/alife/samples/scripts/genetic-species.js resume build/alife-data/scout.save build/alife-data/scout-24.bin 24
./build/lo6rs_alife --species examples/alife/samples/scripts/genetic-species.js play build/alife-data/scout-24.bin
./build/lo6rs_alife --species examples/alife/samples/scripts/genetic-species.js species-self-test
```

The host exposes only the genetic creature native base and three property
factory keys: `energy` (integer 0–100, optional scalar default), `flag`
(Boolean, optional scalar default), and `alleles` (two integers −1…1, semantic
default `[0,0]`, no supplied default override). `lo6rsHost.call('defineSpecies',
record)` registers an authoritative class during script evaluation. Registration
then closes; saves can instantiate only the exact classes registered by the
selected script, not execute a script selected by a serialized class name.
This is trusted code, not a sandbox or a plugin hot-reload system.

The sample's additional runtime properties influence actual native movement
via the inherited X-macro virtual override. Ordinary editor changes and
undo/redo use the same semantic validation as compiled properties. Reproduction
inherits the native genome, while newly created runtime slots use their declared
defaults; no new automatic genetic inheritance policy for script fields is
implied. Text, Binary and Wire persist the logical class and its property values,
not the JavaScript source or closure state. Supply the compatible trusted script
again in a fresh process. The old `recover` command remains restricted to its
built-in demo names; arbitrary script-species recovery is not yet exposed by
ALife. `--species` and `--runtime`/`--js` are alternative command prefixes.
The cross-process acceptance test also authors a second script with new names
and defaults without compiling C++, and verifies rejection of missing definitions,
invalid types/defaults and unexposed bases.


### Running the same species under Node-hosted V8

With `-DLO6RS_WITH_NODE=ON`, the `lo6rs_alife_node` native addon uses the same
ALife simulation and declaration host through the optional Node-API adapter.
Each invocation runs one command in one fresh Node process. It is not an
embedded standalone V8 engine, a multi-command addon service, or a security
sandbox. The engine-free/native CLI remains available.

```sh
cmake -S . -B build-node -DLO6RS_WITH_NODE=ON -DLO6RS_REQUIRE_SCRIPT_ENGINES=ON
cmake --build build-node --target lo6rs_alife_node
mkdir -p build-node/alife-data
node examples/alife/node_cli.js ./build-node/lo6rs_alife_node.node --species examples/alife/samples/scripts/genetic-species.js species-demo AlertScout build-node/alife-data/scout.save
node examples/alife/node_cli.js ./build-node/lo6rs_alife_node.node --species examples/alife/samples/scripts/genetic-species.js resume build-node/alife-data/scout.save build-node/alife-data/scout.bin 24
```

The addon path may be absolute or relative to the working directory. The same
trusted script is supplied when reconstructing a world with either adapter.
The cross-engine acceptance test runs separate processes in both directions,
switching Text, Binary and Wire, and compares canonical state against a
continuous Duktape run. JavaScript closure state and engine-specific objects are
not serialized. See [scripting](../../docs/scripting.md#v8-through-node-api).

### Running species under Lua

With a matching Lua 5.4 development SDK installed, configure and build the
experimental embedded Lua executable independently of Duktape or Node:

```sh
cmake -S . -B build-lua -DLO6RS_WITH_LUA=ON -DLO6RS_REQUIRE_SCRIPT_ENGINES=ON
cmake --build build-lua --target lo6rs_alife_lua
mkdir -p build-lua/alife-data
build-lua/lo6rs_alife_lua --species examples/alife/samples/scripts/genetic-species.lua species-demo AlertScout build-lua/alife-data/scout.save
build-lua/lo6rs_alife_lua --species examples/alife/samples/scripts/genetic-species.lua resume build-lua/alife-data/scout.save build-lua/alife-data/scout.bin 24
```

The Lua and JavaScript sample files define the same reflected class names,
metadata, defaults and behavior. Saves can move between the engines when the
compatible definition file is explicitly supplied. Lua uses `traits[1]`
where JavaScript uses `traits[0]`. No separate native bridge or persisted
layout is needed. The older `--js` built-in behavior option is an internal
legacy spelling in this Lua-specific executable; external definitions use
`--species`. This experiment still uses eager trusted definition loading.
Lua closure state is not persisted. See [Lua scripting](../../docs/scripting.md#lua-54-experimental)
for limitations, including the outstanding official SDK qualification.

## Cooperative colonies (opt-in stress scenario)

A native `CCooperativeCreature` subtype introduces social relationships rather
than ownership: an ordered map keyed by the ally's stable in-world creature ID
contains reflected weak object references. Those keys are application data, not
serialized graph identities. Adjacent living same-role allies below the donor's
energy reserve can receive up to four units per turn per ally, limited by the
donor's surplus and the recipient's shortfall. The simulation still owns the
population exclusively through the ordinary shared-pointer collection. Dead
allies are removed even if an inspector retains a separate strong reference.
Offspring retain the native or runtime class but begin with default policy
values and no inherited live alliances. No old sample file or existing native
class's serialized layout changes.

```sh
mkdir -p build/alife-data
./build/lo6rs_alife cooperative-demo build/alife-data/colony.save
./build/lo6rs_alife play build/alife-data/colony.save
./build/lo6rs_alife resume build/alife-data/colony.save build/alife-data/colony-5.bin 5
./build/lo6rs_alife cooperative-self-test
```

The small demo starts two stationary cooperating grazers (`C`) with different
energy levels. The ordinary inspector exposes `reserve` and `allies` on the
new subtype. The acceptance command also creates fully connected 48- and
140-creature worlds (2,256 and 19,460 directed weak references), validates
all restored pointers, checks exact resource retention, and compares
deterministic continuation. The smaller network exercises Text, Binary and
Wire; the maximum network exercises Binary/Wire and tests atomic Text
rejection at ALife's 8 MiB save limit. A deeply nested inline graph needs an
explicit ALife depth budget (`8 * MAX_POPULATION + 32`); the library defaults
remain unchanged. The acceptance also checks rejection with the default depth
budget, without committing a partial output. It exercises the existing headless map-edit/undo API,
not a new GUI relationship editor. The model deliberately has no alliance
formation AI or genealogy inheritance yet.

Creating a compiled descendant of `CCreature` required moving its extensible
method signatures to the header-visible `LO6RS_DECLARE_INHERITABLE_METHODS`
contract, even in the same translation unit. The generated bridges still use
the single signature list; no native bridge implementations are hand-written.

## Genetic creatures and branching evolution experiments (opt-in)

A `CGeneticCreature` contains an ordinary embedded reflected `CGenome`. Each
named locus is a pair of bounded integer alleles (-1, 0, 1). The sign of the
sum of the `thrift` locus determines expressed thrift (and thus metabolism,
subject to the existing minimum metabolic cost). Reproduction copies the
whole genome by value; the level's mutation probability changes one allele
to a different valid value. Existing native and runtime creatures retain
their original thrift mutation and runtime-default behavior. The genome
also carries a map of vectors of retaining prototype references as archived
affinity data; the current simulation does not interpret these affinities.

An `CEvolutionExperiment` owns a map of independent complete `CGame` worlds,
an archive of embedded genomes, and a weak reference to the selected world.
The demo forks one founder checkpoint into control (0% mutation), mutation
(100% mutation), and selected (negative thrift alleles, 0% mutation) worlds.
The negative thrift branch has a higher metabolic cost; positive thrift alone
would hit the grazer's existing minimum cost. Each branch has its own terrain,
population, RNG and generation count; shared
landmark and tracking identities stay within their world. Resource catalogs
are application-global: world isolation does not mean separate prototype
catalogs. The genome archive contains independent value copies and retains
its named resources even through editor history. All three formats use normal
LO6RS graph persistence, not a bespoke experiment codec.

```sh
mkdir -p build/alife-data
./build/lo6rs_alife genome-demo build/alife-data/genome.save
./build/lo6rs_alife resume build/alife-data/genome.save build/alife-data/genome-4.bin 4
./build/lo6rs_alife experiment-demo build/alife-data/experiment.save
./build/lo6rs_alife experiment-resume build/alife-data/experiment.save build/alife-data/experiment-10.wire 10
./build/lo6rs_alife experiment-resume build/alife-data/experiment-10.wire build/alife-data/experiment-12.bin 2
./build/lo6rs_alife genome-self-test
./build/lo6rs_alife experiment-self-test
```

Experiment continuation validates every world's generation bounds before
stepping and displays the independent worlds. It is not a general transactional
multi-world simulation API. Use `experiment-resume` with experiment files;
ordinary `resume` expects a single `CGame`. The experiment tests verify
cross-format reconstruction and replay, invalid allele rejection, nested
map editing and undo, retained archived resources, mutation at both extreme
rates, offspring independence, graph alias safety and clean release. In
particular, attempting to persist a raw pointer into an embedded archived
Genome must reject before writing a graph; it must not silently create a
separate node. This test exposed and drove a correction to table-based graph
writers. A legitimate live inspector can hold an ordinary nonpersistent
borrowed view, or a persistent logical key/path to select an archive value.
The test-only invalid-alias schema is not part of the normal experiment save.
No existing saved-class layouts changed.

## Habitat polygons and color-sensitive creatures (opt-in)

`ecology-demo` creates a world with a concave `CFertilityZone` and red and blue
`CEcologicalCreature` grazers plus a color-sensitive hunter. The ordinary
reflected properties have actual simulation effects:

| Property | Descriptor | Behavior |
|---|---|---|
| `vertices` | `object_type<CPolygon<int>>()` (legacy field and interaction bindings) | Cells inside the region, including its boundary, receive additional food. |
| `bonus` | Bounded integer | Grazers gain the bonus in the region; hunters do not. Overlapping regions add up to a cap of 24. |
| `color`, `preferred_color` | `object_type<CColor>()` (legacy field and interaction bindings) | An enabled predator ranks new prey targets by Manhattan distance plus RGB mismatch (alpha is not used). An existing live intention is retained. |
| `waypoint` | `optional_type(object_type<CPoint<int>>())` (legacy field and interaction bindings) | A present point attracts the creature when its waypoint sense is enabled. |
| `companion` | `object_pointer_type<Creature>()` | A borrowed alias attracts the creature when enabled. The population owns the companion, not the pointer. |
| `senses` | Three named Boolean bitfield members | Independently enable color-sensitive target selection, waypoint steering and companion steering. |

Coordinates use integer cell positions. Polygons close implicitly, with an
even-odd containment rule and inclusive boundary. The world accepts at most
32 distinct zones with 3–64 vertices each, rejects out-of-level vertices,
zero-length edges and zero signed area, and allows overlapping zones without
occupying additional single-cell terrain slots. This is not a general polygon
geometry validator. Existing native terrain and creature positions remain the
historical two hidden integer properties with a composite point-like editor;
the waypoint and polygon vertices use reflected `CPoint<int>` and
`CPolygon<int>` storage. Transitional descriptors preserve historical indexed
editing and saved bytes; explicit `legacy_geometry` profiles are also available. Their historical
adapters live in [example-owned support](../support/lo6rs_example/legacy_geometry.hpp),
not installed LO6RS headers; the profiles qualify useful unreleased formats
without creating a permanent library compatibility commitment.
See the [historical geometry guide](../../docs/legacy-geometry.md#actual-consumer-migration-alife).

The raw companion alias is deliberately different from existing weak gameplay
targets. It is valid only inside its owning world. Before releasing the temporary
`CObjectGraph` ownership on load, ALife checks that every companion is a different
member of the same world. It clears aliases before removing dead creatures,
even if an external owner retains the deceased object. Native code must not keep
or dereference this borrowed pointer outside the world's lifetime. Offspring
inherit color, preference, waypoint and packed senses by value, not the live
companion relationship. The demo and tests use ordinary LO6RS serialization,
not a new physical format or changes to old saved class layouts.

```sh
mkdir -p build/alife-data
./build/lo6rs_alife ecology-demo build/alife-data/ecology.save
./build/lo6rs_alife resume build/alife-data/ecology.save build/alife-data/ecology-20.bin 20
./build/lo6rs_alife play build/alife-data/ecology.save
./build/lo6rs_alife ecology-self-test
```

The display uses `:` for fertile cells and `r`/`b` for predominantly red/blue
grazers. The zone list shows terrain-array indices. In paused play, `edit-zone 0`
opens the first zone in the demo; `edit 2 2 creature` opens its initial red grazer.
The ordinary inspector exposes the new properties and named bitfield controls.
The `creature-N` labels select actual members for the borrowed companion field.
The acceptance test also exercises component-level edits and undo via the
headless editor, native copy/reproduction, validation and cross-format replay.
The legacy counted terrain migration deliberately cannot represent area zones.

## Evolving pheromone ecology (opt-in)

`evolving-trail-demo OUTPUT [SEED [abundant|lean]]` creates a 24×18
world with 30 grazers, five hunters, scattered sheltering food cells and
fertile polygons. It uses the existing `CTrailGame` root and a new
`CEvolvingTrailCreature` subtype of `CEcologicalCreature`. The two reflected
integer traits are inherited trail response (−3 to +3, negative avoids) and
scent emission (0–3; grazers deposit a proportional amount). Extreme sensory
response and maximal grazer emission each cost an additional energy unit
per turn. The existing thrift trait, movement rules and lifespan remain.
Acquired dynamic preferences, if enabled, take precedence over inherited
response. The mutation percentage controls a bounded one-step mutation of
one scent trait per offspring; hunters mutate only their response. No
survival floor, artificial immigration or population resurrection is added.
The world retains the existing overall population cap and a ten-hunter cap.

```sh
./build/lo6rs_alife evolving-trail-demo abundant.save 1 abundant
./build/lo6rs_alife evolving-trail-demo lean.save 2 lean
./build/lo6rs_alife resume lean.save lean-600.wire 600
./build/lo6rs_alife inspect lean-600.wire
./build/lo6rs_alife evolving-trail-self-test
```

The display includes response and emission histograms for living evolving
creatures. The two habitat modes differ only in the fertility-zone bonus
(2 versus 1). Both are deliberately simple ecological experiments, not a
validated biological model. Abundant worlds frequently hit the population
cap; lean worlds can either sustain descendants or go extinct, depending
on the seed. Existing fixed-response trail scenarios and saved schemas are
unchanged. The acceptance test covers trait bounds, actual raster deposition,
inheritance and forced mutation, editor rollback, deterministic checkpoint
replay through Text/Binary/Wire, and the observed contrasting lean outcomes.

## Reproductive ecology (opt-in)

`reproduction-demo OUTPUT [SEED [clonal|facultative|sexual [TRANSITIONS_PER_MILLION]]]`
starts the abundant evolving-trail habitat with 30 grazers and five asexual
hunters. The three grazer strategies are clonal (one parent), facultative
(prefer compatible mates, otherwise reproduce clonally), and obligately sexual
(two parents required). All grazers in this experiment have a minimum age of
four turns and a four-turn cooldown after reproduction. They must meet their
prototype energy threshold, find a free adjacent cell, and, for a sexual birth,
be adjacent to an equally ready mate of the opposite mating type with the same
logical class and prototype. Mating types are symmetric. Both parents contribute
a quarter of their energy; a clonal parent contributes half. Offspring act next
turn. All other ALife scenarios retain their earlier reproduction behavior.

Two additional mutable indexed `CImage` values, stored as a reflected fixed array,
represent mating-type signals. Ready sexual/facultative grazers emit one signal
and follow the other according to two diploid loci (emission and response, each
allele 0–3); expression is the rounded-up mean. Hunters can follow either channel.
Maximal emission costs one energy unit on an eligible turn. Diffusion and decay
reuse the existing kernel. A sexual offspring receives one allele at each locus
from each parent; clonal offspring copy both. Other inherited traits are sampled
from the parents and bounded mutation uses the level's existing mutation rate.
Mating type may also mutate, so a facultative lineage can acquire compatible mates.

Strategy mutation is independent, configurable from zero to one million per
million eligible births (default 10, nominally one in 100,000). The model
permits clonal → facultative → obligately sexual, not the reverse. The intermediate
strategy avoids making a first mutant necessarily sterile. It is an intentionally
simplified evolutionary model, not a biological claim or a guarantee of survival.
The inspector displays counts of surviving strategies and cumulative clonal and
sexual grazer births and strategy mutations. Historic parent IDs persist while
weak references to living parents are cleared upon death, including when a
separate owner still retains a deceased parent. No ancestor is owned by its child.

```sh
./build/lo6rs_alife reproduction-demo facultative.save 2 facultative
./build/lo6rs_alife reproduction-demo rare.save 2 clonal 10
./build/lo6rs_alife reproduction-demo sexual.save 2 sexual 0
./build/lo6rs_alife resume facultative.save next.wire 120
./build/lo6rs_alife inspect next.wire
./build/lo6rs_alife reproduction-self-test
```

An additional opt-in `founder-brood-demo OUTPUT [SEED [TRANSITIONS_PER_MILLION]]`
starts with only clonal grazers. Its default transition probability is 1000
per million eligible reproduction attempts (nominally 0.1%). Instead of the
stepwise single-offspring transition, a successful event produces a brood of
2–6 obligately sexual offspring directly. Each diploid mating allele is drawn
independently from 0–3; the inherited trail response, emission and thrift are
also independently redrawn in their valid ranges. Colors and packed senses
remain unchanged. The first two offspring have complementary mating types;
the remaining types are chosen randomly. The parent remains clonal and the
brood shares its normal half-energy contribution, conserving total energy.
A brood must fit in unoccupied passable cells reachable within two steps and
within the population limit; otherwise the attempted transition falls back to
ordinary clonal reproduction, if feasible. No additional resource or energy
subsidy is provided. The `CFounderBroodGame` reflected subtype persists the
policy without modifying earlier save layouts. `strategy mutations` counts
successful brood events, while `clonal births` counts all one-parent newborns
(including sexual founders); `sexual births` counts actual two-parent births.
The higher rate and randomized genomes are deliberately artificial stress-test
parameters, not estimates of biological evolutionary rates.

```sh
./build/lo6rs_alife founder-brood-demo brood.save 2 1000
./build/lo6rs_alife resume brood.save next.wire 600
```

The new acceptance exercises nested arrays of semantic images and weak object
references, recombination, enum strategy and allele validation, editor undo,
mate compatibility, forced strategy transitions at probability one, living
parent identity, expiration, and deterministic Text/Binary/Wire replay.
Existing save layouts and core headers are unchanged.

For an extended rare-mutation experiment, use the default 10-per-million rate
with clonal founders and seed 2, advancing four successive 10,000-generation
checkpoints. For shorter, accelerated experiments, choose 10,000 per million
(1%) instead. Compare strategies using fresh saves with identical seeds and
explicit rates; use `canonical` for direct/resumed comparisons rather than
comparing address-token-bearing Text saves byte for byte. See the verification
history for observed outcomes. No survival floor or artificial resurrection is
provided; extinction remains possible.

## Mutable pheromone fields and acquired preferences (opt-in)

`trail-demo` starts the ecological world with a derived `CTrailGame` save root.
The indexed8 `CImage` contains one concentration byte per cell and an inline
256-entry RGBA palette. It is persistent simulation state, not a renderer
cache. Each turn diffuses the old field through a bounded, reflected 3×3
integer kernel (renormalized at the edges), subtracts decay, then lets surviving
grazers and newborns deposit a saturating concentration. A floating-point
sensitivity is quantized to sixteenths for movement scoring; the actual diffusion
uses integer arithmetic. Hunters follow trails, while grazers have a named
follow/avoid/ignore policy. The `CByteBuffer` history records the last 256
peak concentrations. A nullable `CString` label distinguishes absent and empty.
Existing `CGame` save layouts and ordinary simulation behavior are unchanged.

```sh
./build/lo6rs_alife trail-demo build/alife-data/trails.save
./build/lo6rs_alife resume build/alife-data/trails.save build/alife-data/trails-50.wire 50
./build/lo6rs_alife play build/alife-data/trails-50.wire
./build/lo6rs_alife trail-self-test
./build/lo6rs_alife learned-trail-self-test
```

The second self-test enables a title-wide dynamic vocabulary in its own process.
An intentional per-creature integer property `Trail response` overrides the
normal gradient policy, in the range −2 to +2. Positive or negative terrain
food effects modify an existing preference during a turn. Newborns do not
inherit this acquired property. The test reconstructs the scenario using the
same vocabulary in all three default formats, demonstrates actual learning,
and edits, resets and undoes the preference through ordinary reflection. This
mode is an isolated acceptance scenario; the ordinary CLI does not enable the
dynamic vocabulary for reading or writing a learned-trail save.

The tests verify exact diffusion, decay and steering, nested kernel edits,
null/empty labels, image and enum edits/undo, invalid image rejection,
independent branching and canonical replay, and the rolling history bound.
A zero-weight kernel or a raster whose dimensions do not match the world is
rejected by application validation. This is a deliberately simple field model,
not a physical diffusion simulator or a specialized graphical image editor.

## Command reference

| Command | Arguments |
|---|---|
| `generate` | `LEVEL_DIRECTORY [SEED]` (default 20261126; seed 1–2147483645) |
| `level` | `LEVEL_DIRECTORY LEVEL_NAME` |
| `new` | `LEVEL_DIRECTORY LEVEL_NAME OUTPUT GENERATIONS [GAMEPLAY_SEED]` |
| `inspect` | `SAVE [LANGUAGE_PACK]` |
| `resume` | `INPUT_SAVE OUTPUT GENERATIONS` |
| `behavior-edit` | `INPUT_SAVE OUTPUT_SAVE CREATURE_ID THRESHOLD` (requires `--runtime` or `--js`) |
| `behavior-test` | (requires `--runtime` or `--js`) |
| `cooperative-demo` | `OUTPUT_SAVE` (two cooperating grazers) |
| `cooperative-self-test` | (small and maximum-population network acceptance) |
| `ecology-demo` | `OUTPUT_SAVE` (habitat polygon and color-sensitive creatures) |
| `ecology-self-test` | (geometry, color, packed flags, borrowed alias and replay acceptance) |
| `trail-demo` | `OUTPUT_SAVE` (mutable pheromone field) |
| `evolving-trail-demo` | `OUTPUT_SAVE [SEED [abundant\|lean]]` (heritable scent traits) |
| `evolving-trail-self-test` | (mutation, inheritance, replay and coexistence/extinction) |
| `reproduction-demo` | `OUTPUT [SEED [clonal\|facultative\|sexual [TRANSITIONS_PER_MILLION]]]` |
| `founder-brood-demo` | `OUTPUT [SEED [TRANSITIONS_PER_MILLION]]` (clonal founders, direct sexual broods) |
| `reproduction-self-test` | (mating, recombination, lineage, brood mutation, editing and replay) |
| `trail-self-test` | (diffusion, image history, editing and replay acceptance) |
| `learned-trail-self-test` | (intentional dynamic preference, reset/undo, learning and replay) |
| `genome-demo` | `OUTPUT_SAVE` (one native genetic creature) |
| `genome-self-test` | (heritable nested values and independent reconstruction) |
| `experiment-demo` | `OUTPUT_SAVE` (three independently evolving worlds) |
| `experiment-resume` | `INPUT_SAVE OUTPUT_SAVE GENERATIONS` (advance and display all worlds) |
| `experiment-self-test` | (multi-world graph, archive and identity acceptance) |
| `recover` | `INPUT_TEXT_SAVE OUTPUT_TEXT_SAVE` (no provider) |
| `play` | `SAVE [LANGUAGE_PACK]` |
| `play-new` | `LEVEL_DIRECTORY LEVEL_NAME [GAMEPLAY_SEED]` |
| `extract-level` | `SAVE OUTPUT_LEVEL` (original, not current, terrain) |
| `canonical` | `SAVE` (sequential-ID Text comparison export to stdout; not a playable save) |
| `tune` | `INPUT_LEVEL OUTPUT_LEVEL SETTING VALUE` |
| `metadata` | `LEVEL_DIRECTORY [LEVEL_NAME]` (read-only snapshot; optionally retain and load one level) |
| `export-legacy-level` | `INPUT_LEVEL OUTPUT_LEGACY` |
| `import-legacy-level` | `INPUT_LEGACY OUTPUT_LEVEL` |
| `migrate-legacy-level` | `OLD_COUNTED_LEVEL OUTPUT_LEVEL` |
| `migrate-legacy-save` | `OLD_TABLE_SAVE OUTPUT_SAVE` |
| `extract-localization` | `LEVEL_DIRECTORY OUTPUT_DIRECTORY` (new directory, separate executable and level source files) |
| `language-pack` | `OUTPUT_PACK` (generate example Spanish translations) |
| `self-test` | `LEVEL_DIRECTORY [CHECKPOINT_DIRECTORY]` (expects the three default names and representative viable settings) |

Output paths must not already exist, and their parent directories must exist
(except `generate`, which creates its level directory). These are single-process,
non-overwriting writes, not transactional or concurrency-safe file replacement.
A failed write may leave an incomplete output; discard it and retry with a new
path. Generation counts are bounded to 1,000,000 total. A zero-generation resume
is useful for lossless format conversion. `.bin` and `.wire` use the illustrative
Binary and Wire codecs; `.save` and `.level` use Text. Level discovery only reads
`.level` files. Use `.level` for tuned baselines to be discovered.

The current commands accept all six committed sample files. The level files are
unchanged; checkpoints now include a packed creature status property and have
been regenerated. Earlier experimental ALife schemas (external level reference,
saves predating creature targets or packed status) are not automatically migrated. The illustrative legacy profile below
is a separate compatibility example, not a migration from those early schemas.

## Reproduce an experiment

There are two independent random streams, both using the same explicit unsigned
32-bit xorshift recurrence (shifts 13, 17, 5; bounded values use modulo).

- **Level seed:** `generate DIRECTORY SEED` creates Maze, Meadow and Volcanic
  springs with seeds `SEED`, `SEED+1`, `SEED+2`. The input range leaves room for
  those increments. Each level stores its own seed and complete terrain tree.
- **Gameplay seed:** `new ... GENERATIONS SEED` or `play-new ... SEED` overrides
  the initial creature-placement and evolution stream without changing the
  level. Valid range: 1–4294967295. Omit it to use the stored level seed as before.
  Record the override in test instructions; saves store the **current** RNG state,
  not a second copy of the original override. `resume` never reseeds.

For repeatable tests, use the same level, seed, rules, prototype definitions and
number of generations. Use `step N` rather than real-time `run`/`pause` to avoid
wall-clock scheduling variation. Compare canonical exports, not address tokens.

```sh
# From the repository root; choose unused output paths.
mkdir -p build/alife-data
./build/lo6rs_alife generate build/alife-data/levels 12345
./build/lo6rs_alife new build/alife-data/levels maze.level build/alife-data/direct.save 40 42
./build/lo6rs_alife new build/alife-data/levels maze.level build/alife-data/checkpoint.save 15 42
./build/lo6rs_alife resume build/alife-data/checkpoint.save build/alife-data/resumed.save 25
./build/lo6rs_alife canonical build/alife-data/direct.save > build/alife-data/direct.txt
./build/lo6rs_alife canonical build/alife-data/resumed.save > build/alife-data/resumed.txt
cmp build/alife-data/direct.txt build/alife-data/resumed.txt
```

`cmp` should produce no output and return success. Try seed 43 with the same
level for a different trajectory. A different seed does not guarantee every
observable outcome differs; extinction is a valid outcome. The generator is
not cryptographic and modulo reduction is not an unbiased general-purpose RNG.

To change reflected level parameters without altering the source:

```sh
./build/lo6rs_alife tune build/alife-data/levels/maze.level build/alife-data/levels/maze-tuned.level mutation_rate 25
./build/lo6rs_alife play-new build/alife-data/levels maze-tuned.level 42
```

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
`editor::CSession`. Use the programmatic field name printed by the inspector:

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
read-only. Creature energy, thrift and `living_type` can similarly be edited. Creature ID and age are visible but non-editable. Position is a composite control: X/Y are hidden individual fields but still persisted. Use `set-composite position X Y`; the world validation rejects blocked or overlapping positions and restores both coordinates as one operation. Creature reference fields display quoted editor-session labels such
as `"creature-42"` and `"terrain-5-7"`; use `set creature_target "creature-42"`
or `set food_target "terrain-5-7"` to assign an existing object, and `""` to
clear a reference. These labels are local to the paused inspection session,
not persistent object IDs. The next turn may replace a role-inappropriate
intention. Self-targets and references of incompatible class are rejected. Terrain
parameters are reflected, too. `undo` and `redo` are scoped to one inspection session; `back` exits the inspector and discards that history.
The application rejects invalid coordinates, overlapping terrain or creatures,
blocked positions, unknown prototype names, HP outside the selected prototype's
range, invalid identities, or exceeding the hunter cap. Cross-field validation
uses the LO6RS editor's undo to revert the attempted mutation. To change a wall
to a prototype with a lower maximum HP, lower the instance HP first.

### Packed creature status and semantic defaults

A creature's `status` is a 16-bit `CBitfieldType`, not a collection of four
independently allocated members. The readable save names each field, while the
Binary codec stores the packed integer. Its fields influence native gameplay:

| Field | Semantic type | Preset | Effect |
|---|---|---|---|
| `enabled` | Boolean, 1 bit | true | Disable movement when false |
| `behavior` | Enumeration, 2 bits | Normal | Rest stays in place; Wander ignores target bias |
| `modifier` | Signed integer, 3 bits (−2…2) | 0 | Adjust energy cost of metabolism |
| `drive` | Unsigned integer, 2 bits (0…3) | 2 | Weight prey/threat/food steering |

Rest and disabled movement do not freeze aging or prevent reproduction. The
ordinary preset leaves the previous gameplay rules unchanged. Select a creature
using its coordinates, then try:

```text
set-field status behavior "Rest"
set-field status modifier -2
set-field status drive 3
undo
redo
reset status
reset energy
back
step 1
```

The field-specific command changes only the selected semantic field. `reset`
uses the type preset (energy 20), rather than zero. Invalid values are rejected
and all successful edits enter the same undo/redo history. The `self-test`
also uses the engine-neutral scripting session to invoke reflected `heal` with
an omitted amount: the amount CType defaults to 5, but the parameter defaults
to 10. The game does not require a JavaScript engine, and does not expose
arbitrary method execution in the terminal inspector. See the
[library semantic type guide](../../docs/semantic-types.md).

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
| `C` | Cooperative creature | Shares surplus energy with adjacent allies |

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

`CWall` owns a `WallRef` (`CResourceIndex`) plus position and current HP. Every wall
of the same type resolves to the same prototype; damage changes the instance,
not the prototype or another wall. A `CCreature` similarly owns a `LivingRef` and
its independent ID, position, energy, age and thrift. Living behaviors use the
prototype's parameters instead of duplicated per-instance settings or C++
Grazer/Hunter subclasses. Polymorphic `CTerrain` subclasses remain in the runtime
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

For the actual reflected class declarations, start with `model/` and its
`reflection.cpp`. The [developer source map](DEVELOPMENT.md) explains how
these declarations are shared by the command-line executable and the optional
scripting hosts. Source-file organization does not change the stored schema or
command syntax.

ALife's normal files now use the library's `CText` format and self-describing polymorphic persistence, as described in the [format revision](../../docs/text-format-revision.md). The old Maze level/save pair is isolated under [legacy migration fixtures](../../tests/fixtures/alife-legacy/README.md); normal loading does not auto-detect or import it. The configured `CLegacyText` codec is used explicitly for legacy operations; normal editor and scripting operations select `CText`.

- **Baseline** (`samples/levels/*.level`): a reflected `CLevel` with a heterogeneous `vector<shared_ptr<CTerrain>>`, serialized by `write_tree` / `read_tree`. Each actual terrain class supplies its own meaningful properties. There are no graph IDs, counts, artificial kind discriminators or living creatures. Named prototype references remain separate from object identity.
- **Checkpoint** (`samples/saves/*-400.save`): a reflected `CGame` owns an inline
  copy of the original baseline, a shared mutable `CLevel` materialized from
  it, ordered shared `CCreature` objects, generation, next ID and RNG state.
  The current `CLevel` contains polymorphic terrain instances, including their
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

The human-readable `CText` codec writes class-named, count-free nested trees and inline graph definitions. In graph mode the first encounter of an independently addressable object emits its class, `0x` plus eight hexadecimal digits and its body. Later encounters emit just the class/address pair. The embedded original `CLevel` value has its own class header but no separate graph identity. The three parallel graph tables are no longer present in normal text saves. Binary and Wire retain their compact counted graph envelopes and now write semantic enum names.

Normal saves use `ObjectIdentityEncoding::ADDRESS32`: current native addresses on a 32-bit host (subject to nonzero/collision handling), folded address-derived tokens on wider hosts. IDs are document-local opaque read-time lookup keys, never dereferenced memory addresses. ALife retains no input identity history; even a zero-generation resume may change all tokens. `canonical` uses fresh sequential IDs for deterministic semantic comparisons. Only tree `.level` files are intended for ordinary text merging. The explicit `recover` command preserves the original graph identity context because opaque values can contain references to those IDs.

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

## Additional library demonstrations

### Illustrative parameterized asset header

The integrated self-test uses `CAssetHeaderBinary`, an independent configured
format, with the explicitly selected `asset-header` LevelSettings profile.
A copy of an actual level is enlarged to non-default dimensions; its width
and height are encoded as two checked one-byte parameters
immediately after its Binary class name. The reader constructs the level
with those dimensions before reconstructing its remaining reflected fields.
The profile omits the dimensions from the body, so the test cannot succeed
by reconstructing them later. The fixture also includes an independent
bookmark root, a following raw binary payload, and invalid-header rejection.
This is an illustrative profile, not a supported new normal file extension;
ordinary ALife saves, editor defaults and explicit legacy migration retain
their existing behavior.

### Explicit old-format migration

```bash
./build/lo6rs_alife migrate-legacy-level tests/fixtures/alife-legacy/maze.level build/alife-data/migrated.level
./build/lo6rs_alife migrate-legacy-save tests/fixtures/alife-legacy/maze-400.save build/alife-data/migrated.save
```

The legacy schema conversion is the only place where old terrain discriminators are translated into current classes; ordinary persistence uses reflection. The original fixtures remain unchanged.

### Inspect metadata without loading assets

```sh
./build/lo6rs_alife metadata examples/alife/samples/levels
./build/lo6rs_alife metadata examples/alife/samples/levels maze.level
```

The first command discovers level names without dereferencing them; the second
holds a retaining index to one level and loads it before taking a snapshot.
Compare `maze.level`'s `retain count` and `resident` entries. The output comes
from `metadata::CSnapshot`, not a second hard-coded schema. It includes class
and property names, types and bounds, inheritance and type-to-list references,
registered profiles, catalog entries and formats. Cross-references are printed
by name rather than recursively followed. Snapshot creation is observational;
explicitly requested loading is the only difference between these commands.

### Round-trip an alternative level schema

```sh
mkdir -p build/alife-data
./build/lo6rs_alife export-legacy-level examples/alife/samples/levels/maze.level build/alife-data/maze.legacy
./build/lo6rs_alife import-legacy-level build/alife-data/maze.legacy build/alife-data/maze-current.level
cmp examples/alife/samples/levels/maze.level build/alife-data/maze-current.level
```

The migration-only `CTerrainSpec` has a reflected `legacy` profile that changes field order and
maps `X`/`Y`/`CParameter` to `Column`/`Row`/`Strength`. The native values and
resource names are unchanged. The application selects the profile through
`CSerializationOptions::select`; it does not implement a separate parser. Text, Binary and
Wire are all tested. Use `.legacy` (Text) outside level discovery; positional
Binary/Wire schemas require the correct explicit profile, not autodetection.
This is a synthetic compatibility case, not a historical external format.

### Localize presentation, not data

```sh
mkdir -p build/alife-data
./build/lo6rs_alife language-pack build/alife-data/spanish.l10n
./build/lo6rs_alife inspect examples/alife/samples/saves/maze-400.save build/alife-data/spanish.l10n
./build/lo6rs_alife play examples/alife/samples/saves/maze-400.save build/alife-data/spanish.l10n
```

The generated pack is a separate LO6RS `CLanguagePack` file. It translates the
three level titles and running/paused status, with context-sensitive keys and
source-text fallback. Commands, diagnostic field names, metric labels, resource
names, and serialization remain unchanged. This is partial localization, not a
translated UI. The selected pack lives for the entire inspection/play session;
no pack changes occur while a worker runs. No translations are stored in saves.

## Feature coverage map

| LO6RS facility | ALife demonstration |
|---|---|
| Native reflection, inheritance, bounds | Terrain hierarchy, validated properties and settings |
| Inline native values and sequences | Baseline tree and terrain records |
| Custom native value codecs | Cell bookmarks stored/restored in Text, Binary and Wire |
| Shared, weak and borrowed reference semantics | Landmark aliases, tracked creatures and gameplay targets; cooperative weak-reference maps; world-scoped ecological companion pointer |
| Semantic points, polygons, colors and optional values | Fertility zones and ecological steering, predator prey-color preference; nested editing and undo |
| Images, bulk bytes, fixed arrays, named enums and nullable C-strings | Mutable pheromone concentration, rolling history, diffusion kernel, trail policy and optional label |
| Intentional dynamic properties | Per-creature acquired trail preference, learning, reset/undo and separate title-mode replay |
| Text tree and address32 graph modes; Binary and Wire | Baselines, checkpoints and exact restored aliases |
| Static and dynamic catalogs, dependencies, lazy load, purge | Level/wall assets, dynamic living prototypes, gate restrictions and checked retirement |
| Reflected native edits and reference selection | Paused inspector, hidden/non-editable fields, composite position control and undo/redo |
| Link-selected allocation and provider-backed shared objects | Counting application provider, `memory::make_shared` world nodes and PMR accounting |
| Semantic defaults, named parameters and packed fields | Status controls, default reset, named field editing, engine-neutral method invocation |
| Metadata snapshot | Read-only registry and catalog diagnostics |
| Compatibility profile | Alternate terrain field names and order |
| Localization | Context-aware separate language pack, invariant save state and executable/resource extraction |

The additional tree, runtime, dynamic, cooperative, genome, experiment, ecology, trail and learned-trail acceptance suites cover explicit legacy migration, opaque recovery/editing and engine-neutral/optional JavaScript behavior. Resource cycles and GUI backends are not exercised by ALife; these have separate library tests/examples where implemented;
ALife is not a substitute for them. See [library status](../../docs/status.md)
and [roadmap](../../docs/roadmap.md).

## Verification

```sh
cmake --build build --target lo6rs_alife lo6rs_alife_model_contract lo6rs_alife_simulation_contract
ctest --test-dir build -R '^lo6rs_alife(.*acceptance|_(model|simulation)_contract)$' --output-on-failure
```

`lo6rs_alife_model_contract` links only the model, level operations, asset
format and application providers. It checks native registration, inherited
unknown bridges, semantic defaults, resource retention, legacy conversion,
asset-header validation and the bookmark codec without the simulation or UI.
`lo6rs_alife_simulation_contract` additionally links the native simulation,
without file I/O, terminal UI or an engine host. It checks deterministic
turn and birth ordering, rejection of invalid worlds and generation counts,
and removal of dead creature relationships even when an external owner
keeps the creature alive. These are private example test programs; the ALife
commands and saved schemas remain unchanged. See the
[simulation implementation guide](DEVELOPMENT.md#simulation-boundaries-and-ordering)
for the phase ordering and extension boundaries.
Build optional engine targets separately when their SDKs are enabled.
The existing `self-test`, `behavior-test` and scenario `*-self-test` commands
are unchanged. Their implementations now live under `tests/`, separate from
scenario factories under `scenarios/` and the trusted runtime hosts under
`runtime/`. See the [developer source map](DEVELOPMENT.md#source-map) and
[runtime authorization policy](DEVELOPMENT.md#runtime-hosts-and-document-policy)
when adding a scenario, extending a trusted species or investigating a test
failure. The CLI still uses the same model, simulation, providers and formats
as those checks.

`acceptance.cmake` runs the actual CLI in fresh processes, verifies plain-tree
baselines and address32 saves, generates the 400- and 500-generation checkpoints in one continuous run per level, extracts and byte-compares embedded original
levels, canonicalizes the golden saves and checks generation 500 against
400 + reload + 100 across all three codecs without access to the original
level files. The script also shifts both prototype catalogs' runtime indices
using the test-only `ALIFE_SHIFT_PROTOTYPES` environment flag, tests reflected
baseline tuning, drives the actual live pause/edit/save workflow, and rejects
invalid edits, input files and generation counts. `self-test` supplements the
CLI tests with pointer-identity checks, prototype sharing and independent
instance state, lazy dependency retention and purge, gate traversal, wall
destruction, weak lifetime, feeding, healing, predation, birth and deterministic
replay. The acceptance script asks `self-test` to produce its 400- and 500-generation
checkpoints during the native identity checks, then reuses them for the
independent-process CLI replay tests instead of repeating the simulation. A standalone `self-test LEVEL_DIRECTORY` still generates and replays its
own worlds. Golden checkpoint comparisons normalize graph identities, not data. A controlled
three-creature/two-food graph tests shared targets, reciprocal weak references,
mutation visible through aliases, reference editing/undo/redo, self-reference
rejection and target lifetime in each codec. Every generated generation-400
checkpoint is additionally checked for non-null creature and food references,
shared targets, and exact pointer identity against the reconstructed owning
collections. Additional checks pin the xorshift reference sequence, reject
zero and invalid seed arguments, compare repeat runs with explicit seeds and
split continuation, verify metadata before and after loading, round-trip the
legacy profile in all codecs, reject wrong Text profiles, and verify contextual
translation fallback, invalid packs and unchanged saves after localized play. Packed status checks cover semantic initialization, independent method defaults, gameplay effects, field edits and persisted values.

The small example validates composition of existing library facilities, not
large-scale simulation performance, resource-cycle collection, general-purpose
AI, general script lifetime semantics, GUI editing or all remaining roadmap items.

## Native object copy conventions

ALife's concrete reflected classes are default-constructible, copy-constructible
and copy-assignable. They do not need `operator==`. A compile-time check covers
all 14 concrete application classes; `self-test` also executes native assignment
rather than relying on type traits alone (a vector of nonassignable elements can
appear copy-assignable to a trait even when its assignment body fails).

- `CCreature`, `CWall` and `CTerrainSpec` use their checked resource setter when
  assigning a prototype reference. Copy construction retains references normally.
- `CWallType` copies its vector of retaining passage-type indices into replacement
  storage and swaps it into place, instead of assigning individual indices.
- `CBaseline` copies its inline terrain records independently. `CGame` copies its
  inline baseline but shares the world, creatures and landmark through ordinary
  shared pointers; its tracked target remains weak. Native copying is **not** a
  deep world clone.

Copy construction creates an independent native identity; assignment preserves
existing views and shared/weak references to the destination object. The test
also checks independent scalar and preserved generic state, inherited wall
properties, same-object assignment, assignment from default objects, release of
old prototypes and balanced retention after destruction. Copying a creature also
copies its gameplay ID; the caller must establish a new unique ID before adding a
copy as a separate creature to a running world. Native assignment is not an editor
transaction and does not promise atomic rollback on arbitrary exceptions.

These checks run as part of `self-test` and `lo6rs_alife_acceptance`. No gameplay
rules, persistent fields or sample file schemas are changed by this checkpoint.

## Measure provider allocations

ALife supplies its own counting implementation of the link-selected LO6RS
allocation provider. No allocator is selected globally for the library, and
no global `new`/`delete` replacements are installed. To report the counters
when a command completes, set `LO6RS_ALIFE_ALLOCATIONS=1`, for example:

```sh
LO6RS_ALIFE_ALLOCATIONS=1 ./build/lo6rs_alife new \
    examples/alife/samples/levels maze.level build/profiled.save 400 42
```

The report on standard error contains successful allocation/deallocation
counts, cumulative requested/freed bytes, live requested bytes and their peak.
It includes allocations before `main()` and is sampled before global catalog
and class registry destruction; live bytes at that point are not evidence of
a leak. Ordinary application or standard-library allocations that bypass the
provider, allocator overhead, and process RSS are not included. Counters run
throughout ALife's process; the environment variable enables only reporting.
The self-test checks matching size accounting, zero-size/over-aligned requests,
shared control blocks and PMR storage. The acceptance test checks balance and
that profiling does not alter canonical saved game state.

## Composite editing and localization extraction

While paused, `edit X Y` selects a cell. `position` displays the two native
coordinates as one control; `set-composite position 5 7` proposes both at once.
Choose a valid unoccupied cell for a creature, or a cell without other terrain
for terrain. Invalid positions are rejected. `undo` restores both coordinates;
`redo` reapplies them. Direct `set x ...` and `set y ...` are rejected. Creature
`id` and `age` are visible but cannot be changed by the ordinary editor. Saved
files still contain every underlying field.

```sh
./build/lo6rs_alife extract-localization examples/alife/samples/levels build/alife-data/extraction
```

This explicitly collects the two simulation-status executable keys and each
level title with its own origin, using `localization::CExtractionCatalog`. The
new output directory contains `executable.l10n`, `manifest.l10n` and numbered
`resource-N.l10n` files. These are source-key files, not translated language
packs. Existing directories are rejected. As with other demo writes, a failed
extraction may leave partial files; no atomic directory replacement is claimed.

The living-type catalog is now dynamic; built-in entries remain fixed by
application convention. `self-test` adds a temporary prototype, creates and
copies creatures retaining it, verifies deletion is refused while referenced,
then retires it after the references are gone, reinstates the same canonical
name in its original slot, and checks the new loader. A different canonical
name must not receive that slot. This is a bounded exercise, not a persistent custom-prototype editor;
save files still assume the application supplies the named prototype definitions.

### Cell bookmarks: a custom native value codec

While paused, `bookmark 0 0 build/cell.bin` saves the selected coordinate in
a separate reflected document. Later, `edit-bookmark build/cell.bin terrain`
opens the object at that coordinate in the current world. Use `.bin`, `.wire`,
or another extension for the Text format. Paths in these two commands must
not contain spaces. The bookmark is a coordinate, not a persistent object ID
or a level identity: if the world changes, it selects whatever is at that cell.

`CCellPosition` is an ordinary two-integer native value, not a CObject or
resource. A custom `CCodec<CellPosition,F>` uses the active codec's fixed-size
array representation and rejects out-of-range coordinates during reads and
writes. `CBookmark` reflects the entire value as a single property. The live
editor also checks that the coordinate is inside the current level. The
self-test and CLI acceptance test cover all three formats. No level or save
schema changes are needed.

The independent asset-header acceptance format additionally places a raw
one-byte-per-cell occupancy preview before the reflected level body. The
reader checks the preview against reconstructed terrain; a tampered byte is
rejected. The ordinary default level files and gameplay are unchanged.

### Recovery-only level acceptance

The integrated self-test replaces one Maze wall's class label with an unknown
label, confirms strict loading rejects it, explicitly authorizes a native
terrain placeholder and preserves its position and opaque fields. The shared
recovery snapshot reports the unresolved class and an explicitly selected
integer candidate promotes Current HP without changing the original bytes. Re-export
uses ordinary LO6RS Text tree serialization. Restoring the authoritative class
label reconstructs the original level. The recovered placeholder level is
never simulated; this is a controlled compatibility fixture, not an automatic
recovery mode for gameplay or a claim of historical external compatibility.

The recovery-only integrated acceptance also adds an unknown rating to the
embedded original level and independently owned running level in a Text graph.
The shared class-qualified population selects a floating candidate across both
samples and promotes both values; no recovered game is simulated.

The integrated self-test also verifies a hash-map of named level references:
retention and roundtrips through configured formats never load the referenced
level; destroying the map releases the additional references. No gameplay or
normal save schema changes are needed for this acceptance case.

The specialized asset self-test also derives a separate reflected indexed
terrain-preview image from the actual level's occupied cells, round-trips
it through the configured codecs, and checks replacement/undo. This acceptance
document does not add an image field to ordinary level or save files.

The independent preview acceptance fixture also reflects an actual level's
boundary polygon, RGBA tint and nullable owned C-string label and checks
round trips without changing the normal level schema.

`lo6rs_alife dynamic-self-test` runs in a separate opted-in title process. It
roundtrips a bookmark with a dynamic retained wall reference and label, checks
that the wall stays unloaded, and exercises transactional structural/edit undo
and native copy/erase retention. Normal ALife commands leave mode disabled.

### Runtime population turnover

The `--runtime behavior-test` command now exercises 128 controlled waves of
real simulation-kernel births and deaths across both runtime creature classes.
It checks newborn class/defaults, clearing tracked world membership when a dead
creature is still externally owned, expiration after release, and exact named
prototype retention baselines. The scenario runs 256 generations with at
least 384 creatures created and is also run by `--js behavior-test` when the
optional adapter is built. This complements the separate deterministic replay
acceptance cases; it is not a claim of arbitrary runtime lifetime safety.
