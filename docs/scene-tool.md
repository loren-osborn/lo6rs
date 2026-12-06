# File-backed scene editing example

`lo6rs_scene_tool` is a small command-line application that exercises multiple core subsystems together across process boundaries. It is deliberately not a renderer, complete level editor, historical Velocity reader or untrusted-input sandbox. Its `.scene` files use LO6RS's illustrative Text graph codec.

## Contents

- [Build and run](#build-and-run)
- [Application design](#application-design)
- [Error handling and boundaries](#error-handling-and-boundaries)
- [Acceptance test](#acceptance-test)

## Build and run

From a standalone checkout, with the examples enabled (the default):

```sh
cmake -S . -B build -DLO6RS_BUILD_EXAMPLES=ON
cmake --build build --target lo6rs_scene_tool
mkdir -p sample-assets
printf 'scout sprite placeholder\n' > sample-assets/scout.asset
build/lo6rs_scene_tool new sample-assets original.scene scout.asset
build/lo6rs_scene_tool inspect sample-assets original.scene
build/lo6rs_scene_tool move sample-assets original.scene edited.scene 7 -3
build/lo6rs_scene_tool inspect sample-assets edited.scene
```

On Windows, use the appropriate `.exe` and configuration-specific executable path. The ordinary CMake and Make builds include this example when examples are enabled. It has no dependency on a graphical SDK, Duktape, Python or clang-format.

## Application design

- Discover direct-child `.asset` files without opening their contents, register both names from the relative filename, then seal the static catalog. Payloads are single nonempty lines of text, not decoded images. `inspect` dereferences the resource lazily; `new` and `move` never load it. Missing catalog names fail resolution; a registered file with invalid content fails only on dereference.
- A `CScene` owns a sequence of shared `CActor` objects and holds its focus through a weak pointer. The sample intentionally stores two references to one actor to demonstrate that persistence preserves identity, not just equal values.
- An actor has a native `CPoint` and a sequence of optional points. A custom codec delegates point encoding to the configured format's fixed-size array codec, rather than assuming Text syntax. The custom descriptor is composed into the optional/sequence descriptors; editing the whole point uses an application-specific editor.
- `move` registers a backend-specific editor for the reflected `position` property. The edit goes through `editor::CSession`, not a direct native assignment. `move` changes only the focused actor and does not offer an interactive undo history across process invocations.
- Read with unknown-field and unknown-class preservation enabled. Only Scene and Actor-family classes are authorized, and unknown classes must infer the Actor base. Re-export the original `CObjectGraph`, not just the root, to preserve the identity order of unknown references. The example does not claim arbitrary unknown custom-codec type inference or cross-format conversion.
- After the document is destroyed, explicitly purge unretained assets. `inspect` prints the residency before dereference and the number of purged payloads. `new` and `move` should report zero purged because they do not load any payload.

## Error handling and boundaries

The command exits nonzero with a diagnostic on invalid arguments, missing assets or malformed scene data. Serialization is performed before opening the destination; a parser, editor or codec failure cannot truncate an existing destination. An actual filesystem write failure can still leave a partial file; the example does not implement atomic file replacement. Coordinates are signed native `int` values. The application model is intentionally small, trusted and single-threaded. Its authorization checks are not a substitute for a hostile-input audit.

## Acceptance test

```sh
ctest --test-dir build -R '^lo6rs_scene_acceptance$' --output-on-failure
```

The test creates its fixtures in the build tree and invokes the executable in independent processes. It checks native editing, shared and weak identity, nested custom values, changing catalog indices between runs, lazy loading and purge, known-class unknown fields, typed unknown actor classes and same-format opaque data preservation. It also checks invalid coordinates, missing resources, malformed data, failed load and destination preservation on pre-write failures. For these particular generated fixtures, the only difference in the re-export is the edited position. This does not imply byte-exact preservation for arbitrary documents.

This is a step toward the roadmap's representative-application goal, not completion of that goal: a substantial game or editor, actual graphical controls, real asset decoding and historical fixtures are still needed.
