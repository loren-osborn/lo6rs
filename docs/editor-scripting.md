# Graph editing and scripting

> **Design update (2026-11-25):** See [agreed design direction](design-decisions-2026-11-25.md) for the next implementation requirements. This guide describes the existing baseline; newer requirements there may supersede it.

## Editor session

`lorrs::editor::Session` operates on real native objects via `CClassInfo`, `CProperty` and `CType`. It can bind a native object to an ID, select it, enumerate fields, edit a reflected value, edit a collection element or nested index path, insert/erase variable-length collection elements, follow mutable or const object references, return along navigation history, invoke a method and undo/redo reflected edits. A default-constructible registered class can be instantiated and owned by the session via `create`. The `duplicate(id)` operation copies reflected values into a new default-constructed object, retaining references to the original targets and ignoring unregistered state. It is not deep graph cloning. General deletion and transactional arbitrary method side effects remain open. Explicit grouped reflected edits are supported, as described below.

```cpp
lorrs::editor::Session session;
session.bind("guard", guard);
session.select(guard);
session.edit("health", std::any(90));
session.undo();
lorrs::editor::StreamBackend ui(std::cin, std::cout);
session.present(ui);
```

`edit_text` uses the session's configured readable codec for a value, verifies that the entire input was consumed, then validates before assignment. The default is `Text` when configured, otherwise the first configured human-readable format. A third constructor argument selects another configured readable format: `Session(&backend, &registry, &serialization::format<MyReadable>())`. Property display, text edits, nested collection edits, method arguments and results all use this selection. A binary-only configuration can still perform typed edits and specialized editors, but readable fallback operations report an explicit error. An explicit unconfigured or non-readable selection is rejected at construction. Generic fields created by the editor use the selected format if it supports generic values; existing opaque fields continue to use their originating codec. Generic edit framing uses that codec's field terminator, not a hardcoded semicolon. The terminal command grammar itself remains independent of the value codec. The session tracks object lifetime using `ObjectView`. A stale selection or stale undo target raises an error rather than dereferencing it. A native raw pointer may still dangle if its owner fails to maintain it; following is restricted to bound live objects. Native modifications and method side effects are not observed by undo history. There is no implicit cross-thread editing.

`Backend::present(Session&)` is injected at startup or supplied explicitly. No backend-specific compilation of the core is required. The stream backend and ncurses backend share `CommandModel`, which offers `set NAME VALUE`, `follow NAME [INDEX ...]`, `select ID`, `create CLASS ID`, `duplicate ID`, `call NAME ARGS`, `back`, `undo`, `redo`, `list`, `quit`. Qt Widgets and ImGui adapters also exist as experimental SDK-gated targets, with tests intended to run when those SDKs are installed. Qt owns its event-loop integration; ImGui host code supplies the frame/render loop. Neither has been compiled in the delivery environment. All backends are early inspectors, not a complete graphical graph editing suite. Backend-independent semantics should be extended before toolkit-specific sophistication.

See `tests/editor.cpp` for a headless backend and command tests, `tests/terminal_pty.py` for the actual ncurses terminal test, and `examples/demo.cpp` for startup selection. Type-specific controls, rich custom value editors, full graph deletion and GUI equivalence remain work.

### Nested editing and choices

`edit_path("values", {1, 0}, std::any(5))` edits the first child of the second collection element. `insert_element` and `erase_element` reconstruct a collection from typed values; fixed-size arrays reject resizing and optionals permit at most one element. Undo/redo stores complete property values, rather than pointers into a vector that could be invalidated. Failed native assignments attempt restoration from the previous snapshot; if restoration itself throws, an explicit rollback error is raised. Irreversible side effects of arbitrary user code are outside that guarantee. `list_choices` enumerates named valid list entries, `choose_list_item` selects one (or `-1` when nullable), `object_choices` lists bound compatible object identities and `choose_object` selects one or `std::nullopt` for nullable references. `Session::bind(id, const_object)` and `select(const_object)` support inspection without mutation. `inspect()` returns a const reference, `selected()` requests mutable access, and `read_only()` describes the current view. Following a const reference does not grant mutable access.

### Inspect the reflection system

Include `<lorrs/metadata.hpp>` and construct `metadata::Snapshot snapshot;` (or `metadata::Snapshot snapshot(&manager);` to include retention data). `snapshot.attach(session)` binds and selects a read-only reflected graph. It includes class names, base links, properties, numeric bounds, type composition, method argument and return descriptors, profiles, list entries and configured formats. References link metadata nodes rather than recursively expanding arbitrary class relationships. Follow `children` by index and `references` to inspect dependencies. Keep the snapshot alive for the editor session; rebuild it to refresh changing registries or resource counts. The metadata projections are ordinary CObjects but the actual registries/descriptors are not editable through them.

## Editor overrides (current API)

`EditorRegistry` resolves an edit in the exact agreed order: property/UI, property/common, semantic type/UI, semantic type/common, then generic serialized text. Supply the registry and selected backend to `Session` at startup. A callback receives the session, actual property and backend; it may decline if application context (e.g. a world viewport) is unavailable. Use `Session::edit` / `edit_text` to commit through the normal validation, retention and undo machinery. The registry matches semantic type equality, not merely the native C++ representation. Overrides need not be defined inside native types. `tests/editor_overrides.cpp` covers every precedence tier and fallback with a test backend. Generic unknown fields can be inspected and edited via the session; the command interface supports `set-generic`. Backend-specific graphical controls remain optional and SDK-gated.

## JavaScript (experimental, expansion deferred)

The core `scripting::Session` implements engine-independent type conversion and object identity checks. `DuktapeEngine` optionally embeds Duktape and builds JavaScript wrappers for explicitly bound native objects. It exposes registered fields and methods by **programmatic** name. A list item can be bound as a typed script value; the adapter validates its target list rather than treating it as an arbitrary integer.

Run the demo with `--script` after enabling Duktape. The demo binds `hero`, `guard` and `soldier`, then evaluates `hero.model = soldier; hero.target = guard; hero.damage(12)`. The returned number and native member agree. Tests verify read/write, method calls, derived-object identity, null, rejected arguments and expired objects. Arrays and vectors map to recursive JavaScript arrays, optional values map to a value or null, and enumerations map to their programmatic choice names. Collection assignment is by value, so edit a returned array and assign it back to update native state. Shared native objects appearing in arrays still have stable wrapper identity. Arbitrary custom value structures, inline CObject values and unsupported invocation forms fail instead of silently coercing native types. JavaScript numeric conversion checks safe integer range, bounds, and appropriate value types.

The bridge is a trusted-script integration, not a security sandbox. It does not supply memory or instruction quotas, sandbox policies, arbitrary callbacks from C++ to JavaScript, or a complete structured-value marshaler for arbitrary user types. Do not use it for adversarial scripts. Duktape uses nonlocal error handling internally; unusual engine failures such as allocation failure are not exhaustively tested. The optional adapter uses the same runtime descriptors as the editor and serialization, not separately hand-written class-specific bindings. QuickJS-NG was considered but Duktape was selected for the available environment; the engine-neutral core does not depend on it.

Editor duplication copies both declared reflected values and preserved generic properties, including an unknown class name when applicable; generic data is a separate copy. It still does not recursively clone reference targets, nor rewrite opaque graph identities.

## Navigating contained and smart-owned objects

`Session::follow` and `follow_path` can inspect inline reflected objects and
`shared_ptr` / `weak_ptr` targets even if they have not been given a separate
application binding. For example, `session.follow("position")` selects an inline
reflected object, and `session.follow_path("children", {0})` selects the first
object in a collection. The usual property validation and undo apply to edits
of the selected object. A const source view or const pointee produces a read-only
selection. Existing explicit read-only bindings also continue to take precedence.

Selections are non-owning, lifetime-checked views. Removing an inline vector
element or destroying a shared target invalidates its view rather than keeping
the target artificially alive. Existing undo entries for destroyed objects fail
explicitly. Editing a contained object is not a graph-wide transaction and does
not automatically invoke custom setters on the enclosing collection. Raw-pointer
targets still require an explicit live binding: the editor cannot safely infer
the lifetime of an arbitrary raw address. All these contracts assume the current
single-threaded model. See `tests/editor_navigation.cpp` for an executable example.

## Nested collection commands

The common command model now exposes nested collection operations to both the
stream and terminal backends. A path is a slash-separated sequence of zero-based
indices; `.` denotes the whole property. Values use the session's configured readable grammar.
For a `rows` property of type `std::vector<std::vector<int>>`:

```text
set-at rows 0/1 7
insert-at rows 1 0 5
erase-at rows 1 2
insert-at rows . 2 [2;9;10;]
undo
redo
```

The equivalent typed APIs are `edit_path`, `insert_path` and `erase_path`, with
`insert_element` / `erase_element` retained as top-level conveniences. The
text APIs are `edit_path_text` and `insert_path_text`. An edit rebuilds the
enclosing value and uses the ordinary property setter once, so validation,
resource retention, and undo/redo operate on the complete property. Fixed arrays
can contain resizable collections but cannot themselves be resized. Malformed
paths, invalid values, trailing input, and writes through const views are
rejected without modifying the property. See `tests/editor_collections.cpp`.

## Grouping reflected edits

`Session::transaction` groups ordinary reflected edits (including nested collection
changes and existing generic fields) on multiple selected live objects into one
undo/redo entry. Repeated edits to the same property are replayed in reverse
order for undo and forward order for redo. For example:

```cpp
session.transaction([&](lorrs::editor::Session& edit) {
    edit.select(guard);
    edit.edit("health", 80);
    edit.select(other_guard);
    edit.edit("health", 70);
});
session.undo(); // undo both edits
session.redo(); // redo both edits
```

If the callback throws, the recorded edits are rolled back and prior undo/redo
history remains unchanged. Empty transactions do not discard redo history. A
batch with expired targets fails before replay; if a later assignment fails
during replay, the editor attempts to restore the actual pre-replay values.
This guarantee requires live, stable targets and cooperating property setters.
Rollback failure is reported explicitly. Selection/navigation are not part of
the batch; arbitrary native writes and callback side effects are not observed.
Nested transactions, undo/redo, creation, duplication, and arbitrary method
invocation are rejected within a transaction. Do not combine deletion or
structural replacement of a containing value with subsequent edits to invalidated
inline subobject addresses. No general graph transaction/ownership guarantee is
implied.

History snapshots of retaining resource indices and shared pointers are actual
owning values. `session.clear_history()` releases those references without
changing any live property; it does not purge resources. Call it before a
level-transition purge if previous editor history should no longer pin assets.
See `tests/editor_transactions.cpp` and `tests/resource_properties.cpp`.

A native property setter must not reenter the same editor session to perform
another edit, clear history, or invoke a history operation during assignment or
replay; such operations are rejected. Use an explicit transaction at the editor
callback level to group independent edits. The regression test also exercises
an undo or redo that fails after one change has already been replayed.

## Explicit generic property membership

In addition to changing an existing generic property's value, a writable object can gain or lose generic properties using `Session::add_generic_text(key, value)` and `Session::erase_generic(key)`. The common command model exposes `add-generic "Field Name" VALUE` and `erase-generic "Field Name"`; quoted names can contain spaces. A fresh object starts in the readable Text format, while preserved objects keep their existing opaque format. New keys cannot shadow either native name spelling or the recorded serialized schema. Values are parsed and checked before mutation. The last generic field can be removed without allocating empty generic storage on an ordinary object; an unknown-class placeholder retains its original class identity and schema even with no generic fields.

Membership operations retain a copy of the generic-data structure in undo history, so ordering, schema, unknown-class identity and header spellings are restored. They participate in existing grouped transactions alongside ordinary property edits. As with other editor history, application-native changes outside the session are not independent transactional operations. Adding/removing opaque fields is explicit and never guesses, rewrites or follows embedded references. A graph with opaque identity tokens must continue using the original graph context. See `tests/unknown.cpp` and `tests/unknown_classes.cpp`.

`tests/build_contracts/editor_formats.cpp` runs in separate binaries with different application-wide format configurations: two readable alternatives with distinct scalar prefixes and no `Text`, and a binary-only configuration. The tests cover default/explicit selection, rejection of invalid formats, the interactive fallback, nested edit/insert and undo/redo, reflected method text invocation, opaque field editing/round-trip, and typed/specialized editing without a readable format.
