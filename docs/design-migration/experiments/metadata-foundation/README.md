# Diagnostic metadata linkage experiment (not production)

Run `bash docs/design-migration/experiments/metadata-foundation/reproduce.sh`
from a compatible Sprint 29 checkout with Clang, `patch`, and a Unix shell.
The script copies the headers to a temporary directory, applies `hooks.patch`,
compiles narrow and foundation translation units and the test allocator,
links and runs the executable. The two deliberate omitted-object link
attempts must fail. It never modifies production source files. This is an
experimental reproduction, not an installed target or new supported ABI.

The positive program checks that incomplete metadata in a narrow TU is
compatible with actual class identity obtained through out-of-line accessors
for `CErrorContext`, `CError` and `CInvalidBooleanError`. The foundation
instantiates existing built-in metadata and uses its normal construction
path. The caller does not link an application metadata-schema provider.
The allocator and foundation are still necessary. This is therefore evidence
for a separately linked architecture only, not proof of provider-free or
compiler-exception-disabled metadata. The untouched descriptor template hooks
remain. Full reflection is still compiled with exception support. In
production, changing the standalone linkage requirement requires an owner
architecture decision.
