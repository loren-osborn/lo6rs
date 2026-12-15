# Native object and graph editing

> **Current API guide.** See [status](status.md) for limitations and [development direction](roadmap.md) for future requirements.

Use this guide to build an editor for reflected native objects, navigate live
references, supply application-specific controls and group changes into undoable
transactions. The editor does not own the application world and is not a general
transaction manager. For engine-neutral scripting, see [scripting.md](scripting.md).

For the first editor session, start with the [Door program](quickstart.md#start-with-a-native-object)
and the ordinary session below. Use a compatibility context only when the
application selects an alternate class description; advanced interaction
representations are independent of that selection.

## Contents

- [Editor session](#editor-session)
  - [Readable codecs and backend selection](#readable-codecs-and-backend-selection)
  - [Promoted recovery fields](#promoted-recovery-fields)
  - [Nested editing and choices](#nested-editing-and-choices)
  - [Inspect the reflection system](#inspect-the-reflection-system)
- [Editing through a game-specific compatibility context](#editing-through-a-game-specific-compatibility-context)
- [Independent interaction representations](#independent-interaction-representations)
- [Editor overrides](#editor-overrides-current-api)
- [Duplication and ownership](#duplication-and-ownership)
- [Navigating contained and smart-owned objects](#navigating-contained-and-smart-owned-objects)
- [Nested collection commands](#nested-collection-commands)
- [Grouping reflected edits](#grouping-reflected-edits)
  - [Editing without retained history](#editing-without-retained-history)
- [Explicit generic property membership](#explicit-generic-property-membership)
- [Property presentation and composite controls](#property-presentation-and-composite-controls)
- [Dynamic properties](#dynamic-properties)
- [Editor implementation map](#editor-implementation-map)

## Editor session

`lo6rs::editor::CSession` operates on real native objects through their reflected
class, property and type descriptors. It can:

- Bind objects to identities and select or inspect live objects.
- Enumerate fields, edit typed values or decode serialized input.
- Edit nested collections, follow references and navigate backward.
- Create or duplicate session-owned objects, invoke methods and undo/redo
  reflected edits.

General object deletion and rollback of arbitrary method side effects are not
implemented. See [grouping reflected edits](#grouping-reflected-edits) for the
transaction boundary.

```cpp
lo6rs::editor::CSession session;
session.bind("guard", guard);
session.select(guard);
session.edit("health", lo6rs::memory::any(90));
session.undo();
lo6rs::editor::CStreamBackend ui(std::cin, std::cout);
session.present(ui);
```

### Readable codecs and backend selection

`editText` uses the session's configured readable codec to decode a complete
value before validation and assignment. The default is `CText` when configured,
otherwise the first configured human-readable format. Select another configured
readable format through the third constructor argument:

```cpp
editor::CSession session(&backend, &registry, &serialization::format<MyReadable>());
```

Property display, text edits, nested collection edits and method arguments and
results all use that selection. Typed edits and specialized controls work even
in a binary-only configuration; operations requiring a readable codec report an
explicit error. An explicit unconfigured or non-readable selection is rejected
at construction.

Generic fields created by the editor use the selected codec if it supports
opaque values. Existing opaque fields use their originating codec and context.
The terminal command grammar is independent of the value codec. See
[explicit generic property membership](#explicit-generic-property-membership).

Inject a borrowed `CBackend` in the constructor or call `present(backend)`.
No UI toolkit is required by the editor core. The stream and ncurses backends
share `CCommandModel`, including `set`, `follow`, `select`, `create`, `duplicate`,
`call`, `back`, `undo`, `redo`, `list` and `quit`. See the
[nested collection commands](#nested-collection-commands) and
[composite controls](#property-presentation-and-composite-controls) for more.

Qt Widgets and ImGui adapters are experimental SDK-gated targets. Qt owns its
event-loop integration; ImGui host code supplies the frame/render loop.
Consult [verification history](verification-history.md) for actual tested SDKs.
These backends are inspectors, not complete graphical graph editors. See
`tests/editor.cpp` for a headless backend and command tests,
`tests/terminal_pty.py` for terminal tests, and `examples/demo.cpp` for startup
selection.

### Promoted recovery fields

Ordinary field enumeration and typed/serialized edits include promoted
properties through `CReflectedPropertyView`, without changing native class
registration. `CField::m_bInferred` marks provenance; `CField::m_pTypeOwner` retains
the descriptor for a copied field snapshot. Edits and collection changes
participate in the ordinary transaction/undo path. `set "Current HP" 7`
illustrates quoting a property key containing spaces; `edit` and indexed
collection commands also accept quoted names. Unpromoted fields remain in
the generic interface. No default is inferred from samples, so reset and
default insertion are not available for a promoted field. Native-property
specialized editors do not receive a fabricated CProperty; a backend may
implement `promptInferred` or use its ordinary inline text control.
See [unknown recovery](unknown-recovery.md#instance-level-typed-reflection).

### Nested editing and choices

`editPath("values", {1, 0}, lo6rs::memory::any(5))` edits the first child of the second
collection element. `insertElement` and `eraseElement` reconstruct a collection
from typed values; fixed arrays reject resizing and optionals permit at most
one element. Undo/redo stores complete property values rather than pointers into
a vector that could be invalidated. Failed native assignments attempt restoration
from the previous snapshot; rollback failure is reported explicitly.

| Operation | Contract |
|---|---|
| `listChoices` / `chooseListItem` | Enumerate valid named entries and select an ID (or `-1` when nullable). |
| `objectChoices` / `chooseObject` | Enumerate compatible live bound objects and select an identity (or `std::nullopt` when nullable). |
| `inspect` / `selected` | Request const inspection or mutable access; expired views fail explicitly. |
| `readOnly` | Report the current view's constness; following a const reference never grants mutable access. |

`setMapEntry`, `eraseMapEntry` and `renameMapKey` stage a replacement
associative value. `bitfieldValue`, `editBitfield` and `editBitfieldText`
operate on a named bitfield member. The descriptor determines validation;
changes participate in the same whole-property history as collection edits.

### Inspect the reflection system

Include `<lo6rs/metadata.hpp>` and construct `metadata::CSnapshot snapshot;`.
Snapshot construction resolves lazy class and list type accessors before freezing
the published inventory, including nested element, associative, variant and
metadata attribute types. As with registry operations generally, this is a
single-threaded inspection operation; list accessors must retain their
published lists. This does not load resource payloads.
`snapshot.attach(session)` binds and selects a read-only reflected graph.
Follow `children` by index and `references` to inspect class and type
relationships. Keep the snapshot alive for the editor session; rebuild it to
refresh changing registries or resource counts.

The snapshot exposes class names, base links, properties, numeric bounds, type
composition, method parameters and return descriptors, profiles, list entries
and configured formats. Resource entries include retain counts and residency
without loading or retaining payloads. Dependency edges, estimated payload
bytes and external-only counts are not exposed. The projections are ordinary
CObjects; actual registry descriptors are not mutable through them.

## Editing through a game-specific compatibility context

The [multi-game contextual class contract](asset-contexts.md#owner-approved-contextual-class-definitions-2026-12-09)
applies to editors as well as persistence. Select reusable per-class profiles
in the application, then construct a session with that context:

```cpp
serialization::CContext game;
game.select(CEnemy::GetStaticClassInfo(), "game_a");
editor::CSession session(game);
session.select(enemy);
// Use the selected profile's field names, not hidden native member names.
for (const auto& field : session.fields())
    inspect_field(field); // application presentation function
```

`CSession` freezes the supplied class selections and asset environment on
construction. Ordinary object binding and editor format state remain local to
the session. An explicit new session is required to choose another profile.
`className()` reports the effective class name; `reflected_properties(view,
context)` and `reflected_property(view, name, context)` share persistence's
field resolver. Native reflection without a context is unchanged. The current
mapped-field API uses the selected wire field name as both editor identifier
and display label. Direct mappings preserve native interaction descriptors,
validation and undo; field enumeration follows the effective declaration order.

Adapters created by `CSerializedField::adapt` provide a read-only snapshot
projection, refreshed on each inspection. Custom adapters need an inspection
projection or inspection fails explicitly. Transactional synthetic-field
setters and arbitrary whole-class translation editing remain unqualified.
Native-only fields, generic extensions and class-level native composite and
specialized controls are not exposed for a selected class. Custom contextual
controls and separate labels are future work. Nested object navigation keeps
the same context; replacing a whole native compound containing a selected
embedded class is currently blocked because replacement might reset omitted
native state. Navigate to its applicable fields instead. The restriction also
applies when the containing class itself has no selected shim. Reference
replacement does not replace the referenced object's fields. Existing
parent-constraint navigation guards still apply. These checks govern LO6RS
editor operations, not unrestricted native C++ access. Rich-script method and
property dispatch are not yet generalized to this contextual interface.

## Independent interaction representations

A native property may retain its canonical semantic CType while exposing an
explicit same-storage editor and rich-script value representation, for
example the indexed components of a reflected point:

This fragment uses the ALife example-owned historical indexed view in
[`examples/support/lo6rs_example/legacy_geometry.hpp`](../examples/support/lo6rs_example/legacy_geometry.hpp).
The reusable interaction-binding API does not require that helper.

```cpp
LO6RS_PROPERTY(m_cell, "Cell", object_type<CPoint<int>>());
LO6RS_PROPERTY_INTERACTION_TYPE(m_cell,
    legacy_point_type(integer_type<int>(0, 63)));
```

Use `CClassInfo::setPropertyInteractionType` after registering an own writable,
non-managed native member, before publication. The representation is distinct
from the physical field binding and does not change ordinary native reflection.
`CProperty::interactionType()` and `interactionTypeDescriptor()` expose it;
`CReflectedPropertyView` supplies the corresponding instance view. Editor field
lists, specialized type controls, path edits and rich-script get/set use that
representation. A checked interaction validates the replacement against both
interaction and native policy and checks the old value's preservation guard;
unsupported metadata causes rejection instead of silent loss. History uses
native snapshots and exact rollback; reset still uses the semantic default.
Native `set` and `assign` retain canonical semantics. This is an executable-local
adapter, not a portable schema or a new ILCPL native invocation policy.

Editor navigation through a constrained property's embedded object is
read-only: a separately edited child cannot revalidate its parent. Use a checked
whole-property or indexed path edit instead. This guard does not intercept
raw C++ writes or independent application-supplied child bindings.


## Editor overrides (current API)

`CEditorRegistry` resolves a native-property edit in this order:

1. Property and exact backend type.
2. Property, backend-independent.
3. Semantic type and exact backend type.
4. Semantic type, backend-independent.
5. Generic serialized text fallback.

A callback receives the session, actual property and backend. It may decline
when application context (for example a world viewport) is unavailable. The
registry matches semantic type equality, not just native C++ representation.
Overrides need not be defined inside native types. Use `CSession::edit` or
`editText` for validation, retention and undo. `tests/editor_overrides.cpp`
covers each precedence tier and fallback.

### Registering an application editor

The registration methods are `property`, `propertyFor<BackendType>`, `type`, and `typeFor<BackendType>`. Backend-specific overrides match an explicitly identified final backend type, without compiler RTTI. A concrete backend using these registrations derives from `CTypedBackend<YourBackend>` (or `CTypedBackend<YourBackend, CommonBackend>` for shared implementation). Declare it `final`: an unregistered derived class must never accidentally inherit the identity of a registered base. An ordinary `CBackend` subclass can remain extensible and participate in generic overrides, but cannot be used with `propertyFor` or `typeFor` until it opts in. The stream, Qt, ncurses and ImGui backends opt in. `CStreamBackend` is now final; derive from `CStreamBackendBase` for reusable stream behavior (optionally through `CTypedBackend<YourBackend, CStreamBackendBase>`). `CEditorRegistry` and the backend are borrowed by the session and must remain alive while used. `CSession::applicationContext()` provides an application-managed `lo6rs::memory::any` for context such as viewport tools. A callback returning `false` declines and must not mutate the object; `true` means handled (including deliberate cancellation). Duplicate registrations at the same specificity are rejected.

For a minimal backend-independent override, assuming a reflected `actor` with a `health` property:

```cpp
lo6rs::editor::CEditorRegistry registry;
registry.property(actor.GetClassInfo().property("health"),
    [](lo6rs::editor::CSession& edit, lo6rs::editor::CBackend&,
       const lo6rs::CProperty& property) {
        edit.edit(property.name().m_programmatic, 100);
        return true;
    });
lo6rs::editor::CSession session(&backend, &registry);
session.select(actor);
session.editInteractively("health", backend);
```

Here `backend` is an existing concrete backend. This example deliberately uses a typed edit so it also works without a readable codec. Real controls may ask for values or use application context rather than assign a fixed number. Route changes through the session for validation and undo. See `tests/editor_overrides.cpp` for a complete compiled precedence/fallback example.

## Duplication and ownership

`create(class_name, id)` constructs a registered class through its factory,
binds the new identity and selects the object. `duplicate(id)` constructs a
new object from the current selection's class (or its unknown-class factory)
and copies declared, dynamic and preserved generic values, including unknown
class evidence. It does not copy unregistered native state, recursively clone
reference targets or rewrite opaque graph identities.

The session owns these new objects. Ordinary `bind` and `select` only borrow
objects. Creation and duplication stage their objects, lifetime token and
navigation capacity before publishing the identity. If allocation or identity
validation fails, no new owned object is published, selection and navigation
remain unchanged, and earlier edit history is retained. This is not a rollback
promise for arbitrary external side effects of native factories or setters.
The provider-failure sweep is in `tests/memory/editor_publication.cpp`.

## Navigating contained and smart-owned objects

`CSession::follow` and `followPath` can inspect inline reflected objects and
`shared_ptr` / `weak_ptr` targets even if they have not been given a separate
application binding. For example, `session.follow("position")` selects an inline
reflected object, and `session.followPath("children", {0})` selects the first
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

The equivalent typed APIs are `editPath`, `insertPath` and `erasePath`, with
`insertElement` / `eraseElement` retained as top-level conveniences. The
text APIs are `editPathText` and `insertPathText`. An edit rebuilds the
enclosing value and uses the ordinary property setter once, so validation,
resource retention, and undo/redo operate on the complete property. Fixed arrays
can contain resizable collections but cannot themselves be resized. Malformed
paths, invalid values, trailing input, and writes through const views are
rejected without modifying the property. See `tests/editor_collections.cpp`.

## Grouping reflected edits

`CSession::transaction` groups ordinary reflected edits (including nested collection
changes and existing generic fields) on multiple selected live objects into one
transaction. With the default retained-history policy it also creates one
undo/redo entry. Repeated edits to the same property are replayed in reverse
order for undo and forward order for redo. For example:

```cpp
session.transaction([&](lo6rs::editor::CSession& edit) {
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
Failure recovery uses the native property's restore operation, not a new
checked assignment. It can therefore restore an invalid original value left
by direct native code after an unsuccessful attempt to repair it. Explicit
undo and redo still use checked edits. This guarantee requires live, stable
targets and cooperating property setters.
Rollback failure is reported explicitly. Selection/navigation are not part of
the batch; arbitrary native writes and callback side effects are not observed.
Nested transactions, undo/redo, creation, duplication, and arbitrary method
invocation are rejected within a transaction. Do not combine deletion or
structural replacement of a containing value with subsequent edits to invalidated
inline subobject addresses. No general graph transaction/ownership guarantee is
implied.

History snapshots of retaining resource indices and shared pointers are actual
owning values. `session.clearHistory()` releases those references without
changing any live property; it does not purge resources. Call it before a
level-transition purge if previous editor history should no longer pin assets.
See `tests/editor_transactions.cpp` and `tests/resource_properties.cpp`.

A native property setter must not reenter the same editor session to perform
another edit, clear history, or invoke a history operation during assignment or
replay; such operations are rejected. Use an explicit transaction at the editor
callback level to group independent edits. The regression test also exercises
an undo or redo that fails after one change has already been replayed.

### Editing without retained history

Undo/redo is an editor feature, not a required part of reflection or persistence.
A session retains history by default for compatibility. For a lightweight
inspector or runtime editing tool that does not need later undo/redo, construct
it with `HistoryRetention::DISCARD`:

```cpp
lo6rs::editor::CSession inspector(lo6rs::editor::HistoryRetention::DISCARD);
inspector.select(guard);
inspector.edit("health", 80);
inspector.transaction([&](lo6rs::editor::CSession& edit) {
    edit.edit("health", 70);
    edit.select(other_guard);
    edit.edit("health", 60);
});
// Both edits committed; no successful snapshots retained for later undo.
assert(!inspector.undo());
assert(!inspector.redo());
```

The same enum is the optional fourth constructor argument when supplying a
backend, editor registry and readable codec. The policy is chosen when the
session is constructed. A failed single edit still restores its prior value;
a failed group still rolls back its reflected changes. Successful groups
release their temporary snapshots, so they do not keep old assets or shared
object targets alive for undo. Scratch capacity may be reused by later groups.
`clearHistory()` is harmless outside a transaction; undo/redo return `false`
when nothing was retained. Nested transactions and reentrant mutation remain
invalid under either policy. The same target lifetime and setter-side-effect
limitations apply.

See `tests/editor_transactions.cpp`, `tests/dynamic_properties.cpp`,
`tests/resource_properties.cpp` and the allocation failure case in
`tests/memory/main.cpp` for executable examples and error paths.

## Explicit generic property membership

In addition to changing an existing generic property's value, a writable object can gain or lose generic properties using `CSession::addGenericText(key, value)` and `CSession::eraseGeneric(key)`. The common command model exposes `add-generic "Field Name" VALUE` and `erase-generic "Field Name"`; quoted names can contain spaces. A fresh object uses the session’s selected readable format if it supports generic values, while preserved objects keep their existing opaque format. With no readable format or generic-value support, this operation is rejected. New keys cannot shadow either native name spelling or the recorded serialized schema. Values are parsed and checked before mutation. The last generic field can be removed without allocating empty generic storage on an ordinary object; an unknown-class placeholder retains its original class identity and schema even with no generic fields.

With retained history enabled, membership operations retain a copy of the generic-data structure in undo history, so ordering, schema, unknown-class identity and header spellings are restored. They participate in existing grouped transactions alongside ordinary property edits. As with other editor history, application-native changes outside the session are not independent transactional operations. Adding/removing opaque fields is explicit and never guesses, rewrites or follows embedded references. A graph with opaque identity tokens must continue using the original graph context. See `tests/unknown.cpp` and `tests/unknown_classes.cpp`.

`tests/build_contracts/editor_formats.cpp` runs in separate binaries with different application-wide format configurations: two readable alternatives with distinct scalar prefixes and no `CText`, and a binary-only configuration. The tests cover default/explicit selection, rejection of invalid formats, the interactive fallback, nested edit/insert and undo/redo, reflected method text invocation, opaque field editing/round-trip, and typed/specialized editing without a readable format.


## Property presentation and composite controls

`PropertyPresentation::NORMAL` is the default. Use the explicit macros when a
member needs a different presentation policy:

```cpp
LO6RS_PRESENTED_PROPERTY_NAMED(m_id, "id", "ID", PropertyPresentation::NON_EDITABLE,
                         integer_type<int>(1));
LO6RS_PRESENTED_PROPERTY_NAMED(m_x, "x", "X", PropertyPresentation::HIDDEN,
                         integer_type<int>(0, 63));
LO6RS_PRESENTED_PROPERTY_NAMED(m_y, "y", "Y", PropertyPresentation::HIDDEN,
                         integer_type<int>(0, 63));
```

`LO6RS_PRESENTED_RESOURCE_PROPERTY(member, "Label", policy)` is the analogous
managed-resource declaration. Both preserve existing checked resource setter
behavior. Direct builder APIs accept an optional final presentation argument.
`CProperty::presentation()` and metadata snapshots expose this policy. Normal
fields are visible and editable; non-editable fields are visible but reject
ordinary edits; hidden fields do not appear in `CSession::fields()` and reject
ordinary name-based access. Non-editable references can be followed as
read-only views. All three remain part of normal persistence and native/script
reflection. These are not access-control or security restrictions.

A composite control operates on several native fields without changing their
serialized names or representation. Register it before presenting the object:

```cpp
editor::CEditorRegistry registry;
registry.composite(CCreature::GetStaticClassInfo(), {"position", "Position"},
                   {"x", "y"});
editor::CSession session(nullptr, &registry);
session.select(creature);
session.editComposite("position", {5, 7});
session.undo(); // restores both coordinates
```

The component order is the order used for boxed values and the textual command
`set-composite position 5 7`. Components may be normal or hidden, not
non-editable. Empty, duplicate or unknown component lists are rejected. The
registry and static class metadata must outlive the session. Base-class
registrations apply to derived classes; use distinct control names within each
inheritance family. The original five-tier single-property resolver is unchanged.

`CSession::composites()` and `compositeText(name)` provide discovery and display.
`edit-composite NAME` uses common backend prompts by default; cancelling any
prompt changes nothing. An optional fourth registration argument is a
`CompositeControl`, a callable receiving `const CSession&` and `CBackend&` and
returning `std::optional<std::vector<lo6rs::memory::any>>`. Return `std::nullopt` to cancel,
or one boxed value per component to propose a change. The callback must not
mutate the object or change selection. This supports custom controls without
binding the core to a GUI toolkit. The common command model also works in the
experimental GUI backends; custom graphical widgets remain application/backend
work.

All boxed values are validated before assignment. An optional final validation
callback on `editComposite` or `editCompositeText` runs after the proposed
assignments within the same transaction, allowing the application to reject an
invalid combination. It must not perform untracked mutation. A successful edit
is one undo operation when history is retained; exceptions trigger existing rollback semantics. Undo and
redo are reflected snapshots, not general rollback of external side effects.
ALife uses this to move terrain and creatures while preserving occupancy rules.
See `tests/editor_presentation.cpp` for positive, rejection and cancellation cases.

## Dynamic properties

For a title with enabled dynamic properties, ordinary instance reflection and
editor `edit`/`editText` include those fields. `reset` uses the registered
semantic type default and, with retained history, records an undoable dynamic-property edit; no native
member descriptor is needed. Inferred fields still have no authoritative
default and cannot be reset. The structural editor methods
`addDynamic`, `renameDynamic` and `eraseDynamic` use the same transactional
history as native edits. Engine-neutral scripting get/set resolves existing
dynamic fields through the reflected view; explicit structural scripting and
specialized dynamic UI are not yet supplied.

## Editor implementation map

`<lo6rs/editor.hpp>` remains the convenience entry point. Include the narrow
public header when implementing one part of the editor. The following headers
are independently includable; no UI SDK is required.

| Public header under `editor/` | Responsibility |
|---|---|
| `backend.hpp` | Abstract presentation and prompt contract, independent of native reflection and format configuration. |
| `registry.hpp` | Specialized and composite-control registration and dispatch; no Session implementation required. |
| `session.hpp` | Complete typed and text editing, navigation, ownership and history, without command UI definitions. |
| `command_model.hpp` | Common text commands and rows for terminal and other backends. |
| `stream_backend.hpp` | Input/output-stream interactive editor. |

The session's implementation is divided by responsibility under `editor/detail/`.
These are internal implementation headers, not separate public APIs; include
`session.hpp` to obtain all inline definitions. The session declaration shows the
complete API in one place.

| Internal header | Responsibility |
|---|---|
| `session_declaration.hpp` | Session interface and state, including visible field snapshots. |
| `change.hpp` | Reflected change targets, current-value snapshots and transactional value application. |
| `history.hpp` | Grouping, batch rollback and optional retained undo/redo; no target-kind dispatch. |
| `session_context.hpp` | Live identity context, readable format and property-access policy. |
| `session_edits.hpp` | Native, dynamic and opaque field edit staging. |
| `collection_path.hpp` | Shared path descent and boxed-value transformation. |
| `session_collections.hpp` | Collection, map and bitfield edit operations. |
| `session_navigation.hpp` | Bindings, ownership, creation, duplication, reference choices and traversal. |
| `session_controls.hpp` | Field presentation, backend dispatch and composite edits. |
| `session_methods.hpp` | Typed and text method invocation. |

The history component delegates initial edits and undo/redo to the same
change representation. It does not own selections, controls or the UI. This
keeps rollback and retention policy out of individual presentation paths.
