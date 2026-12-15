#!/usr/bin/env bash
# Non-production experiment: never patch the working repository.
set -euxo pipefail
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../../../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp -R "$repo/include" "$work/include"
(cd "$work" && patch -p1 < "$here/hooks.patch")
compiler=${CXX:-clang++}
flags=(-std=c++20 -g0 -O0 -fno-rtti -Wall -Wextra -Wpedantic -Werror -I"$work/include" -I"$repo/embedded/ilcpl/include")
"$compiler" "${flags[@]}" -c "$here/narrow.cpp" -o "$work/narrow.o"
"$compiler" "${flags[@]}" -c "$here/foundation.cpp" -o "$work/foundation.o"
"$compiler" "${flags[@]}" -c "$repo/tests/memory/default.cpp" -o "$work/provider.o"
"$compiler" "$work/narrow.o" "$work/foundation.o" "$work/provider.o" -o "$work/program"
"$work/program"
# These two failures are expected, not successes of the old linkage contract.
if "$compiler" "$work/narrow.o" "$work/foundation.o" -o "$work/no-provider"; then exit 1; fi
if "$compiler" "$work/narrow.o" "$work/provider.o" -o "$work/no-foundation"; then exit 1; fi
