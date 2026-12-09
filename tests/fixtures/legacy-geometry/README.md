# Historical native geometry documents

Frozen at `de1906cd13f84941720ca3b82eb2dd3eca61ddab`, before the reflected
color/point/line/rectangle/polygon migration. `generate.cpp` defines a small
consumer class using only the old native geometry descriptors and invokes
that revision's existing serializers. These are synthetic acceptance fixtures,
not captured commercial game data. Do not regenerate them against modern code.

The twelve complete-document fixtures cover direct object bodies, owning trees and graphs in
native Text, packed Binary, Wire and the default dictionary Binary document
format. The document includes all five geometry kinds, a present optional
point, a sequence of points, and a trailing ordinary string. Coordinates are
signed 32-bit values; the fixture includes negative, zero and positive values
and a non-opaque color. Fifteen additional fixtures contain the five individual
geometry bodies in native Text, packed Binary and Wire, without document or
class framing. Two independent generator executions produced identical files. `SHA256SUMS` records their exact bytes.

To reproduce (from the repository root, using the historical checkout):

```sh
git worktree add --detach /tmp/lo6rs-legacy-fixture-source de1906cd13f84941720ca3b82eb2dd3eca61ddab
old=/tmp/lo6rs-legacy-fixture-source
c++ -std=c++20 -I"$old/include" -I"$old/embedded/ilcpl/include" \
  tests/fixtures/legacy-geometry/generate.cpp "$old/tests/memory/default.cpp" \
  "$old/tests/metadata_contract/empty.cpp" -o /tmp/legacy-geometry-generator
mkdir -p /tmp/legacy-geometry-output
/tmp/legacy-geometry-generator /tmp/legacy-geometry-output
(cd /tmp/legacy-geometry-output && sha256sum -c "$OLDPWD/tests/fixtures/legacy-geometry/SHA256SUMS")
```

The modern tests read these checked-in files; they must never generate their
expected bytes using the implementation under test.
