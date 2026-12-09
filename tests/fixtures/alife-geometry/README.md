# Pre-migration ALife geometry fixtures

The 36 synthetic documents were generated against the exact pre-migration
revision `4eda1436648a975bd18b4626b43ce8748ad9b043`. The fertility zone, terrain
preview and ecological creature each have direct object, tree and graph
fixtures in Text, packed Binary, Wire and dictionary Binary. The preview
includes coordinate 64, whereas fertility coordinates are bounded by 63.
The creature includes nonopaque colors, an optional waypoint and a resource
reference. Two generator executions yielded identical bytes. Do not regenerate
these fixtures using the migrated model.

From the current repository root:

```sh
git worktree add --detach /tmp/lo6rs-alife-old 4eda1436648a975bd18b4626b43ce8748ad9b043
old=/tmp/lo6rs-alife-old
c++ -std=c++20 -O0 -g0 -I"$old/include" -I"$old/embedded/ilcpl/include" \
  -I"$old/examples/alife" '-DLO6RS_FORMAT_CONFIG="format_config.hpp"' \
  tests/fixtures/alife-geometry/generate.cpp \
  "$old/examples/alife/model/prototypes.cpp" "$old/examples/alife/model/creature.cpp" \
  "$old/examples/alife/model/world.cpp" "$old/examples/alife/model/reflection.cpp" \
  "$old/examples/alife/asset_format.cpp" "$old/examples/alife/level.cpp" \
  "$old/examples/alife/allocation_profile.cpp" "$old/examples/alife/metadata_provider.cpp" \
  -o /tmp/alife-geometry-generator
mkdir -p /tmp/alife-geometry-output
/tmp/alife-geometry-generator /tmp/alife-geometry-output
(cd /tmp/alife-geometry-output && sha256sum -c "$OLDPWD/tests/fixtures/alife-geometry/SHA256SUMS")
```

These are ALife fixtures, not commercial game files.
