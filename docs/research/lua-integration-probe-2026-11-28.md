# Lua as an independent scripting language — 2026-11-28

> Historical record: native identifiers in older examples and quoted findings refer to the source revision being discussed. For current C++ spellings, see the [shared coding standard](../development/coding-style.md) and current API guides. Persistent file and script names are unchanged by the C++ naming migration.

This is the original research checkpoint. A subsequent experimental adapter
and Lua ALife species acceptance are documented in [scripting](../scripting.md#lua-54-experimental).
The historical probe evidence and limitations below remain unchanged.

The owner suggested testing Lua instead of QuickJS while the latter SDK is
unavailable. This is an acceptance experiment, not a mandatory dependency,
publication requirement or choice of the eventual application language.

## Actual executable evidence

`experiments/lua-class-probe.cpp` uses the existing `Session`,
`ClassDeclarations`, generated native derivative and strict tree I/O. Lua
itself supplies the class declaration table and a retained virtual behavior
function. The test exercises native virtual dispatch, reflected runtime value
access and modification through Session, semantic default and argument
validation, const-receiver rejection, retaining a closure across global
replacement/collection, Text/Binary/Wire strict reconstruction, protected Lua
errors, and expired engine rejection while the Session still lives. No core
changes were needed.

The host has Debian `liblua5.4-0` 5.4.7-1+b2 (x86-64) but no Lua development
headers, interpreter or pkg-config entry. GCC 14.2 C++20 Debug (`-O0 -g0`)
compiled the experiment using temporary, locally written C ABI declarations
for the small set of Lua 5.4 calls used, linked to the actual
`/lib/x86_64-linux-gnu/liblua5.4.so.0`. The declarations assumed the local
64-bit integer/double build and are **not included in LO6RS**. The first
compile exposed a probe mistake: ClassDeclarations::define expects an Array,
not the enclosing Value. The corrected executable passed all its checks and
printed three format passes and a final class/dispatch/lifetime pass. No
compiler warnings appeared in the final log. The official SDK has not been
used to compile this experiment; the local ABI observation is not a supported
portable SDK contract.

With a normal matching Lua 5.4 development package, the intended reproduction
command from the repository root is:

```sh
c++ -std=c++20 -O0 -g -Iinclude $(pkg-config --cflags lua5.4) \
  docs/research/experiments/lua-class-probe.cpp \
  tests/memory/default.cpp tests/metadata_contract/empty.cpp \
  $(pkg-config --libs lua5.4) -o /tmp/lo6rs-lua-class-probe
/tmp/lo6rs-lua-class-probe
```

This normal-SDK command remains to be verified. The probe is not registered
in CMake or installed and is not a third production adapter.

## Implications for a production adapter

- Use official matching headers and a separately optional source target;
  keep Lua out of the header-only core. Reuse Session semantic validation and
  ClassDeclarations rather than invent a second runtime class registry.
- Use lifetime-checked userdata/metatables for reflected object/list tokens,
  not the trusted numeric token convention in this narrow probe. Preserve
  const/read-only access, identity and expiration.
- Use Lua registry references for retained closures; release on the owning
  runtime thread, and test final root removal, protected call errors and
  engine destruction. This probe exercised closure retention and expiry, not
  allocation failure, coroutine handling, general reentrancy or cross-thread
  use. Lua nonlocal error handling needs special care around C++ destructors;
  here ordinary host errors are returned as `(nil, message)` and raised from
  Lua via `assert`. Out-of-memory handling has not been established.
- Lua's 64-bit integer model is richer than the current double-based scripting
  Value algebra; the probe rejects integers outside the shared safe-number
  range, rather than silently round them. Review integer representation with
  the owner before broadening that public contract.
- Define a dense-table/array and null convention explicitly; Lua tables use
  one-based indexing and nil removes entries. This narrow probe only reads
  small array-like tables and scalar returns; it does not validate every key,
  support cycles or provide general collection conversion. Test these in a
  proper adapter rather than assume JS collection rules transfer.
- Extract language-independent behavioral scenarios from the shared JS tests
  so Lua can express the same cases idiomatically. Exercise actual ALife Lua
  species, on-demand trusted definition loading and persistence across Lua and
  JavaScript implementations of the same logical class. Compare equivalent
  behavior, not arbitrary language syntax or closure state.

No sandbox, authentic historical compatibility, Lua ALife integration or full
release qualification is claimed. QuickJS remains a useful optional embedded
engine when its SDK becomes available.
