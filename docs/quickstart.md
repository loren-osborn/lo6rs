# Quick start: native reflection, serialization and resources

These examples use only the core (see [MSVC backend requirements](build.md#type-erased-value-backend)). All are standalone C++20 programs; no GUI or scripting adapter is required. See [build.md](build.md) for CMake integration and installed headers. Each program supplies the default allocator and an explicit empty metadata contract once. See [consumer metadata](metadata-contract.md) for custom requirements. Use [memory.md](memory.md) to substitute an application-owned provider without recompiling the callers. All APIs are provisional.

## Contents

- [Start with a native object](#start-with-a-native-object)
- [1. Reflection, editing and virtual extension](#1-reflect-serialize-and-edit-an-ordinary-c-object)
- [2. Resource retention and loading](#2-discover-retain-load-and-purge-a-resource)
- [Where to go next](#where-to-go-next)

## Start with a native object

You do not need a scripting engine, a custom editor, a resource catalog or a
virtual method list to use reflection. Begin with one native class. Save this
complete program as `door.cpp`. If you are using CMake, save it as `main.cpp`
instead and follow either [source consumption](build.md#from-source) or
[installed-package consumption](build.md#installed-package). Those routes
require no optional SDK and carry the configured type-erasure backend settings.
The direct compiler command below is for a POSIX shell and the standard backend.

<!-- lo6rs-example: quickstart_door -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <iostream>
#include <sstream>
#include <string>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

struct CDoor : lo6rs::CObject {
    int m_strength = 40;
    bool m_bLocked = false;
    LO6RS_DECLARE_CLASS(CDoor, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CDoor, "Door", "Door")
    LO6RS_PROPERTY_NAMED(m_strength, "strength", "Strength", lo6rs::integer_type<int>(0, 100));
    LO6RS_PROPERTY_NAMED(m_bLocked, "locked", "Locked", lo6rs::boolean_type());
LO6RS_END_CLASS()

int main() {
    using namespace lo6rs::serialization;
    CDoor door;
    door.m_bLocked = true; // ordinary native C++ access

    std::stringstream stream;
    write_tree(stream, door, format<CText>());
    std::cout << stream.str();

    // The stream identifies the class; LO6RS constructs the instance.
    auto restored_ptr = read_tree_strict(stream, format<CText>(), {}, CDoor::GetStaticClassInfo());
    auto& copy = dynamic_cast<CDoor&>(*restored_ptr);
    if (copy.m_strength != 40 || !copy.m_bLocked) return 1;

    lo6rs::editor::CSession editor;
    editor.select(copy);
    editor.edit("strength", 75);
    if (copy.m_strength != 75) return 2;
    try {
        editor.edit("strength", 101);
        return 3;
    } catch (const std::exception&) {
        if (copy.m_strength != 75) return 4;
    }
    if (!editor.undo() || copy.m_strength != 40) return 5;
}
```

From the repository root:

```sh
c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include door.cpp -o door
./door
```

**What just happened?** The native member holds the value; the property
registration links a name to that member and its semantic descriptor. The
class registration supplies construction and property enumeration. The same
descriptors are used by the serializer and editor, not copied into a second
object model. The example intentionally uses `_NAMED` registrations to show
separate native, programmatic and human names. For new classes where the
native identifier is the desired persistent name, use the ordinary registration
macros; use explicit aliases when the names must differ. See the
[conceptual model](architecture.md#mental-model).

The first two macros supply program-wide providers. Put them in only one
translation unit in a larger application. `LO6RS_DECLARE_CLASS` belongs in
the class definition (normally a header); the `BEGIN`/`END` block belongs in
one implementation file. The block registers a class descriptor and two
property descriptors. The integer descriptor limits reflected edits to 0–100;
it does not intercept arbitrary C++ assignments to `door.m_strength`.

The program prints:

```text
"Door" {
    "Strength" = 40;
    "Locked" = true;
}
```

A successful run exits with status zero after checking the round trip,
accepted edit, rejected edit and undo. Nonzero returns identify failed checks.

The readable tree contains the class name and the canonical field names
`Strength` and `Locked`. The programmatic name `strength` is used by the
editor. Neither name is translated. The returned shared pointer owns the
reconstructed door; the editor borrows it. Keep that owner alive while editing.
If you instead have an existing instance, use `write_object` and
`read_object_strict`, as the next example does. For aliases or cycles, use a
[graph document](serialization.md#automatic-graph-serialization).

Continue with the next example only when you need to expose a virtual method
to late-bound classes; otherwise you can go straight to the resource example
or [architecture](architecture.md).

## 1. Reflect, serialize and edit an ordinary C++ object

Save as `actor.cpp`:

<!-- lo6rs-example: quickstart_actor -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <iostream>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

struct CActor : lo6rs::CObject {
    int m_health = 75;
    virtual int damage(int amount) { return m_health -= amount; }
    LO6RS_DECLARE_CLASS(CActor, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Actor")
    LO6RS_PROPERTY_NAMED(m_health, "health", "Current Health", lo6rs::integer_type<int>(0, 100));
#define DEFINE_EACH_METHOD_FOR_LO6RS(X) \
    X(fallback_allowed, int, damage, "damage", (int amount), , (amount), "Take Damage", \
      { return Lo6rsSelf::damage(amount); }, \
      lo6rs::integer_type<int>(), lo6rs::integer_type<int>(0, 100))
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS

int main() {
    using namespace lo6rs::serialization;
    CActor original;
    std::stringstream bytes;
    write_object(bytes, original, format<CText>());
    CActor restored;
    restored.m_health = 0;
    read_object_strict(bytes, restored, format<CText>());
    if (restored.m_health != 75) return 1;

    lo6rs::editor::CSession session;
    session.select(restored);
    session.edit("health", 90);
    if (restored.m_health != 90) return 2;
    try {
        session.edit("health", 101);
        return 3; // validation should reject this
    } catch (const std::exception&) {
        if (restored.m_health != 90) return 4;
    }
    if (!session.undo() || restored.m_health != 75) return 5;
    if (restored.damage(5) != 70) return 6;
    // The generated native runtime bridge uses the explicit fallback
    // when no runtime override is installed.
    auto definition_ptr = std::make_unique<lo6rs::CRuntimeDefinedClass>(
        lo6rs::CName{"hero", "Hero"}, &CActor::GetStaticClassInfo());
    const auto* hero_ptr = definition_ptr.get();
    lo6rs::register_runtime_class(std::move(definition_ptr));
    auto instance_ptr = hero_ptr->create();
    if (dynamic_cast<CActor&>(*instance_ptr).damage(5) != 70) return 7;
    std::cout << bytes.str();
}
```

From the repository root (replace `c++` with your C++20 compiler):

```sh
c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include actor.cpp -o actor
./actor
```

The output contains the canonical human-readable field name `Current Health` with value `75`. The program exits successfully only if reading, editing, validation failure and undo all behave as intended. `m_health` is an ordinary `int`; bounds are enforced at reflected boundaries, not on arbitrary native assignments. `health` is the stable programmatic property identifier used by the editor API; `Current Health` is the canonical human name used by the readable format. Neither is translated. The default built-in readable encoding is not JSON and is not a historical external format.

The scoped X-macro defines a virtual extension point once for reflected invocation and both generated native derivatives. Its bare `fallback_allowed` token permits a runtime class to use the native fallback when no override is installed; `required` instead requires a binding before publication. Unknown objects always use the explicit fallback body. Ordinary non-extensible methods still use `LO6RS_METHOD`; no empty X-macro is necessary. For separately compiled native descendants, use the header-visible contract in [runtime classes](runtime-classes.md#inherited-native-methods-and-exceptional-definitions).

To serialize a graph rather than a single already-constructed object, use `write_graph`/`read_graph_strict` and keep the returned `CObjectGraph` alive for borrowed references and weak-only targets. A graph node may first be encountered through a raw or weak pointer; a later shared pointer uses the same native control block. The root-owned tree API rejects non-null non-owning relationships, independently of its no-repeated-identities rule. See [object lifetime after reconstruction](serialization.md#object-lifetime-after-reconstruction). The normal class terminator generates compatible recovery and runtime bridges for eligible native types; abstract or exceptional types may need a method list or a custom factory. See [serialization.md](serialization.md) before adding raw, shared or weak pointer fields.

## 2. Discover, retain, load and purge a resource

Save as `asset.cpp`:

<!-- lo6rs-example: quickstart_asset -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <iostream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs;
using namespace lo6rs::resources;
struct CImageTag { using Dependencies = CDependencies<>; };
using Images = StaticResourceList<std::string, CImageTag>;
Images& images() {
    static Images catalog({"images", "Images"});
    return catalog;
}
using ImageRef = CResourceIndex<images>;

int main() {
    auto& catalog = images();
    static int loads = 0;
    auto id = catalog.appendNamed("!None", [] {
        ++loads;
        return std::make_unique<std::string>("pixels");
    });
    catalog.seal();
    {
        ImageRef ref(id);
        if (catalog.count(id) != 1 || catalog.resident(id) || loads != 0) return 1;
        if (*ref != "pixels" || loads != 1) return 2;
        if (catalog.purge() != 0) return 3;
    }
    if (catalog.count(id) != 0 || !catalog.resident(id)) return 4;
    if (catalog.purge() != 1 || catalog.resident(id)) return 5;
    std::cout << "Resource retained, loaded and explicitly purged\n";
}
```

```sh
c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include asset.cpp -o asset
./asset
```

Discovery and retaining an index do not load payloads. Dereferencing the index loads the payload. Releasing the last index does not unload it. Purging unloads the zero-count payload but keeps the name and index valid. The demonstration uses a static-lifetime load counter. In production any captured loader state must outlive the catalog's loader use.

For reflected resource members use `LO6RS_RESOURCE_PROPERTY` and `LO6RS_SET_RESOURCE` to keep native and reflected writes on the same validation/callback path. For dependencies between catalogs use the owner tag and `CMasterResourceList`; see [catalogs.md](catalogs.md). Persisted resource references are resolved by name, independently of object graph identity tokens.

## Where to go next

For a second object or a world save, start with [choosing a persistence strategy](persistence-guide.md).
To choose an application-defined mode or override a class's physical body, see
the [named serialization example](named-serialization.md). For a property
collection, choose [lists, maps or resources](collections.md); for a standalone
editor, see [the editor session](editor-scripting.md#editor-session).

- [`examples/catalog.cpp`](../examples/catalog.cpp): complete integrated example of managed resource references, shared character objects, serialization, localization and dependency-ordered purge.
- [`examples/graph.cpp`](../examples/graph.cpp): graph reconstruction, identity and metadata navigation.
- [`examples/demo.cpp`](../examples/demo.cpp): custom value codec, compatibility profiles, optional adapters and retaining resource indices.
- [Documentation index](index.md): task-oriented guide and public header map.
