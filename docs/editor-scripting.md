# Graph editing

> **Current API guide.** See [status](status.md) for limitations and [development direction](roadmap.md) for future requirements.

For engine-neutral scripting sessions, generic-field operations, custom native value converters and the optional JavaScript adapter see [scripting.md](scripting.md).

## Editor session

`lo6rs::editor::Session` operates on real native objects via `CClassInfo`, `CProperty` and `CType`. It can bind a native object to an ID, select it, enumerate fields, edit a reflected value, edit a collection element or nested index path, insert/erase variable-length collection elements, follow mutable or const object references, return along navigation history, invoke a method and undo/redo reflected edits. A default-constructible registered class can be instantiated and owned by the session via `create`. The `duplicate(id)` operation copies reflected values into a new default-constructed object, retaining references to the original targets and ignoring unregistered state. It is not deep graph cloning. General deletion and transactional arbitrary method side effects remain open. Explicit grouped reflected edits are supported, as described below.

```cpp
lo6rs::editor::Session session;
session.bind("guard", guard);
session.select(guard);
session.edit("health", std::any(90));
session.undo();
lo6rs::editor::StreamBackend ui(std::cin, std::cout);
session.present(ui);
```

`edit_text` uses the session's configured readable codec for a value, verifies that the entire input was consumed, then validates before assignment. The default is `Text` when configured, otherwise the first configured human-readable format. A third constructor argument selects another configured readable format: `Session(&backend, &registry, &serialization::format<MyReadable>())`. Property display, text edits, nested collection edits, method arguments and results all use this selection. A binary-only configuration can still perform typed edits and specialized editors, but readable fallback operations report an explicit error. An explicit unconfigured or non-readable selection is rejected at construction. Generic fields created by the editor use the selected format if it supports generic values; existing opaque fields continue to use their originating codec. Generic edit framing uses that codec's field terminator, not a hardcoded semicolon. The terminal command grammar itself remains independent of the value codec. The session tracks object lifetime using `ObjectView`. A stale selection or stale undo target raises an error rather than dereferencing it. A native raw pointer may still dangle if its owner fails to maintain it; following is restricted to bound live objects. Native modifications and method side effects are not observed by undo history. There is no implicit cross-thread editing.

`Backend::present(Session&)` is injected at startup or supplied explicitly. No backend-specific compilation of the core is required. The stream backend and ncurses backend share `CommandModel`, which offers `set NAME VALUE`, `follow NAME [INDEX ...]`, `select ID`, `create CLASS ID`, `duplicate ID`, `call NAME ARGS`, `back`, `undo`, `redo`, `list`, `quit`. Qt Widgets and ImGui adapters also exist as experimental SDK-gated targets, with tests intended to run when those SDKs are installed. Qt owns its event-loop integration; ImGui host code supplies the frame/render loop. Neither has been compiled in the delivery environment. All backends are early inspectors, not a complete graphical graph editing suite. Backend-independent semantics should be extended before toolkit-specific sophistication.

See `tests/editor.cpp` for a headless backend and command tests, `tests/terminal_pty.py` for both actual ncurses terminal tests, and `examples/demo.cpp` for startup selection. Type-specific controls, rich custom value editors, full graph deletion and GUI equivalence remain work.

### Promoted recovery fields

Ordinary field enumeration and typed/serialized edits include promoted
properties through `ReflectedPropertyView`, without changing native class
registration. `Field::inferred` marks provenance; `Field::type_owner` retains
the descriptor for a copied field snapshot. Edits and collection changes
participate in the ordinary transaction/undo path. `set "Current HP" 7`
illustrates quoting a property key containing spaces; `edit` and indexed
collection commands also accept quoted names. Unpromoted fields remain in
the generic interface. No default is inferred from samples, so reset and
default insertion are not available for a promoted field. Native-property
specialized editors do not receive a fabricated CProperty; a backend may
implement `prompt_inferred` or use its ordinary inline text control.
See [unknown recovery](unknown-recovery.md#instance-level-typed-reflection).

### Nested editing and choices

`edit_path("values", {1, 0}, std::any(5))` edits the first child of the second collection element. `insert_element` and `erase_element` reconstruct a collection from typed values; fixed-size arrays reject resizing and optionals permit at most one element. Undo/redo stores complete property values, rather than pointers into a vector that could be invalidated. Failed native assignments attempt restoration from the previous snapshot; if restoration itself throws, an explicit rollback error is raised. Irreversible side effects of arbitrary user code are outside that guarantee. `list_choices` enumerates named valid list entries, `choose_list_item` selects one (or `-1` when nullable), `object_choices` lists bound compatible object identities and `choose_object` selects one or `std::nullopt` for nullable references. `Session::bind(id, const_object)` and `select(const_object)` support inspection without mutation. `inspect()` returns a const reference, `selected()` requests mutable access, and `read_only()` describes the current view. Following a const reference does not grant mutable access.

### Inspect the reflection system

Include `<lo6rs/metadata.hpp>` and construct `metadata::Snapshot snapshot;`. `snapshot.attach(session)` binds and selects a read-only reflected graph. It includes class names, base links, properties, numeric bounds, type composition, method argument and return descriptors, profiles, list entries and configured formats. Resource catalog entries include current retain counts and residency, without loading or retaining payloads. References link metadata nodes rather than recursively expanding arbitrary class relationships. Follow `children` by index and `references` to inspect reflected class and type relationships. Resource payload dependency edges, estimated bytes and external-only counts are not exposed by this snapshot. Keep the snapshot alive for the editor session; rebuild it to refresh changing registries or resource counts. The metadata projections are ordinary CObjects but the actual registries/descriptors are not editable through them.

## Editor overrides (current API)

`EditorRegistry` resolves an edit in the exact agreed order: property/UI, property/common, semantic type/UI, semantic type/common, then generic serialized text. Supply the registry and selected backend to `Session` at startup. A callback receives the session, actual property and backend; it may decline if application context (e.g. a world viewport) is unavailable. Use `Session::edit` / `edit_text` to commit through the normal validation, retention and undo machinery. The registry matches semantic type equality, not merely the native C++ representation. Overrides need not be defined inside native types. `tests/editor_overrides.cpp` covers every precedence tier and fallback with a test backend. Generic unknown fields can be inspected and edited via the session; the command interface supports `set-generic`. Backend-specific graphical controls remain optional and SDK-gated.

### Registering an application editor

The registration methods are `property`, `property_for<BackendType>`, `type`, and `type_for<BackendType>`. Backend-specific overrides match the actual backend's dynamic type. `EditorRegistry` and the backend are borrowed by the session and must remain alive while used. `Session::application_context()` provides an application-managed `std::any` for context such as viewport tools. A callback returning `false` declines and must not mutate the object; `true` means handled (including deliberate cancellation). Duplicate registrations at the same specificity are rejected.

For a minimal backend-independent override, assuming a reflected `actor` with a `health` property:

```cpp
lo6rs::editor::EditorRegistry registry;
registry.property(actor.class_info().property("health"),
    [](lo6rs::editor::Session& edit, lo6rs::editor::Backend&,
       const lo6rs::CProperty& property) {
        edit.edit(property.name().programmatic, 100);
        return true;
    });
lo6rs::editor::Session session(&backend, &registry);
session.select(actor);
session.edit_interactively("health", backend);
```

Here `backend` is an existing concrete backend. This example deliberately uses a typed edit so it also works without a readable codec. Real controls may ask for values or use application context rather than assign a fixed number. Route changes through the session for validation and undo. See `tests/editor_overrides.cpp` for a complete compiled precedence/fallback example.

## Duplication and ownership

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
insert-at rows . 2 [9;10;]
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
session.transaction([&](lo6rs::editor::Session& edit) {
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

In addition to changing an existing generic property's value, a writable object can gain or lose generic properties using `Session::add_generic_text(key, value)` and `Session::erase_generic(key)`. The common command model exposes `add-generic "Field Name" VALUE` and `erase-generic "Field Name"`; quoted names can contain spaces. A fresh object uses the session’s selected readable format if it supports generic values, while preserved objects keep their existing opaque format. With no readable format or generic-value support, this operation is rejected. New keys cannot shadow either native name spelling or the recorded serialized schema. Values are parsed and checked before mutation. The last generic field can be removed without allocating empty generic storage on an ordinary object; an unknown-class placeholder retains its original class identity and schema even with no generic fields.

Membership operations retain a copy of the generic-data structure in undo history, so ordering, schema, unknown-class identity and header spellings are restored. They participate in existing grouped transactions alongside ordinary property edits. As with other editor history, application-native changes outside the session are not independent transactional operations. Adding/removing opaque fields is explicit and never guesses, rewrites or follows embedded references. A graph with opaque identity tokens must continue using the original graph context. See `tests/unknown.cpp` and `tests/unknown_classes.cpp`.

`tests/build_contracts/editor_formats.cpp` runs in separate binaries with different application-wide format configurations: two readable alternatives with distinct scalar prefixes and no `Text`, and a binary-only configuration. The tests cover default/explicit selection, rejection of invalid formats, the interactive fallback, nested edit/insert and undo/redo, reflected method text invocation, opaque field editing/round-trip, and typed/specialized editing without a readable format.


## Planned property presentation and composite controls

The current editor supports read-only object views and grouped transactions, but
not yet per-property normal/non-editable/hidden presentation policies or explicit
class-level composite editor registration. See [design §14](design-decisions-2026-11-25.md#14-native-object-conventions-and-property-presentation-2026-11-26)
for the new requirements and open interface choices. Hidden members will remain
serializable; a composite control should group validated edits to its underlying
native properties into a single undo operation. This section describes planned
behavior, not a currently available API.

## Property presentation and composite controls

`PropertyPresentation::normal` is the default. Use the explicit macros when a
member needs a different presentation policy:

```cpp
LO6RS_PRESENTED_PROPERTY(id, "ID", PropertyPresentation::non_editable,
                         integer_type<int>(1));
LO6RS_PRESENTED_PROPERTY(x, "X", PropertyPresentation::hidden,
                         integer_type<int>(0, 63));
LO6RS_PRESENTED_PROPERTY(y, "Y", PropertyPresentation::hidden,
                         integer_type<int>(0, 63));
```

`LO6RS_PRESENTED_RESOURCE_PROPERTY(member, "Label", policy)` is the analogous
managed-resource declaration. Both preserve existing checked resource setter
behavior. Direct builder APIs accept an optional final presentation argument.
`CProperty::presentation()` and metadata snapshots expose this policy. Normal
fields are visible and editable; non-editable fields are visible but reject
ordinary edits; hidden fields do not appear in `Session::fields()` and reject
ordinary name-based access. Non-editable references can be followed as
read-only views. All three remain part of normal persistence and native/script
reflection. These are not access-control or security restrictions.

A composite control operates on several native fields without changing their
serialized names or representation. Register it before presenting the object:

```cpp
editor::EditorRegistry registry;
registry.composite(Creature::static_class_info(), {"position", "Position"},
                   {"x", "y"});
editor::Session session(nullptr, &registry);
session.select(creature);
session.edit_composite("position", {5, 7});
session.undo(); // restores both coordinates
```

The component order is the order used for boxed values and the textual command
`set-composite position 5 7`. Components may be normal or hidden, not
non-editable. Empty, duplicate or unknown component lists are rejected. The
registry and static class metadata must outlive the session. Base-class
registrations apply to derived classes; use distinct control names within each
inheritance family. The original five-tier single-property resolver is unchanged.

`Session::composites()` and `composite_text(name)` provide discovery and display.
`edit-composite NAME` uses common backend prompts by default; cancelling any
prompt changes nothing. An optional fourth registration argument is a
`CompositeControl`, a callable receiving `const Session&` and `Backend&` and
returning `std::optional<std::vector<std::any>>`. Return `std::nullopt` to cancel,
or one boxed value per component to propose a change. The callback must not
mutate the object or change selection. This supports custom controls without
binding the core to a GUI toolkit. The common command model also works in the
experimental GUI backends; custom graphical widgets remain application/backend
work.

All boxed values are validated before assignment. An optional final validation
callback on `edit_composite` or `edit_composite_text` runs after the proposed
assignments within the same transaction, allowing the application to reject an
invalid combination. It must not perform untracked mutation. A successful edit
is one undo operation; exceptions trigger existing rollback semantics. Undo and
redo are reflected snapshots, not general rollback of external side effects.
ALife uses this to move terrain and creatures while preserving occupancy rules.
See `tests/editor_presentation.cpp` for positive, rejection and cancellation cases.

For a title with enabled dynamic properties, ordinary instance reflection and
editor `edit`/`edit_text` include those fields. The structural editor methods
`add_dynamic`, `rename_dynamic` and `erase_dynamic` use the same transactional
history as native edits. Engine-neutral scripting get/set resolves existing
dynamic fields through the reflected view; explicit structural scripting and
specialized dynamic UI are not yet supplied.
