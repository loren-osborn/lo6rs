# Resource catalogs and retaining indices

> **Current API guide.** Start with the complete [resource quick start](quickstart.md#2-discover-retain-load-and-purge-a-resource). See [status](status.md) for limitations and [roadmap](roadmap.md) for outstanding requirements.

This is the current resource architecture implementing the [November 25 design decisions](design-decisions-2026-11-25.md). This is the sole resource-management architecture; the earlier eager-lease API has been removed.

All resource lists implement `CVirtualList` through the existing named `CListBase` specialization. The [collection guide](collections.md) distinguishes generic list access from retaining resource operations.

## Contents

- [Catalog identity and discovery](#catalog-identity-and-discovery)
- [Retention and loading](#retention-is-independent-of-loading)
- [Scoped payload borrowing](#scoped-payload-borrowing)
- [Native and reflected setters](#native-and-reflected-setters)
- [Dependencies and manual purge](#dependencies-and-manual-purge)
- [Independent loading](#independent-loading-including-circular-references)
- [Performance notes](#performance-notes)
- [File discovery and dependency audits](#file-discovery-and-dependency-audits)
- [Virtual files and PhysicsFS](#virtual-files-and-optional-physicsfs-archives)
- [Migration](#migration-from-the-eager-lease-api)
- [Implementation map](#implementation-map)

## Catalog identity and discovery

Include `<lo6rs/catalogs.hpp>` (or `<lo6rs/lo6rs.hpp>`). Declare a tag per catalog, with its permitted direct dependency list. For instance:

```cpp
using namespace lo6rs;
using namespace lo6rs::resources;
struct CImagesTag { using Dependencies = CDependencies<>; };
using Images = StaticResourceList<CImage, CImagesTag>;
Images& images() { static Images result({"images", "Images"}); return result; }
struct CModelsTag { using Dependencies = CDependencies<CImagesTag>; };
using Models = DynamicResourceList<CModel, CModelsTag>;
```

`CImage` and `CModel` are application types. Prefer `appendNamed(name, loader)` for ordinary asset names, including exact paths; the loader returns `std::unique_ptr<Payload>`. `findCanonicalId(name)` performs exact, non-loading lookup. `seal()` fixes a static catalog's membership. Dynamic catalogs support append and `erase(index)` if the entry is unreferenced, not loading and not permanently resident. Filesystem discovery and physical location are application policies.

A canonical name is permanently associated with its index within the catalog. Deletion leaves the reserved refcount tombstone and hides the entry from live lookup and iteration. Re-registering the same canonical name restores that index, with zero references, a new loader and no resident payload. A different name always receives a new index. Failed reinstatement preserves the tombstone. `extent()` includes tombstones; `size()` does not. `ids()` and range iteration visit live indices in the ordering policy, not payloads or physical storage order. The default compares canonical names lexically as unsigned bytes; custom strict weak orderings can be supplied. A rename creates a different named resource and explicitly migrates references. No persisted index manifest is required.

**Transitional API:** `append(CName{programmatic, human}, loader)` and `findId(name, human)` are retained temporarily for existing consumers. The human name is the canonical asset identity; the programmatic name is a legacy live alias, not the reinstatement key. Both domains must still be unique among live entries during migration. `findCanonicalId` ignores the alias domain. The shared `CName` representation still stores both strings, and directory discovery accepts a legacy dual-name mapper; removing those redundant asset-specific aliases is outstanding. Classes, properties and enums retain their own dual names.

Normal Text, Binary and Wire resource references now persist the canonical asset name. For older Binary/Wire data, explicitly set `serialization::CSerializationPolicy::m_bLegacyResourceNameDomain = true` when reading with the original legacy alias registrations, then write with a normal Context. The same flag permits writing the old representation for migration tests. Do not try one name domain and then the other: collisions could silently bind the wrong asset. Class catalog references and ordinary non-resource list descriptors retain their existing naming rules. The empty serialized resource name represents null only for nullable references.

## Retention is independent of loading

Each live entry has an unsigned count and an optional unique payload. `retain(index)` and `release(index)` change the count; neither loads nor unloads. `get(index)` dereferences and loads once on demand; `preload(index)` loads without incrementing the count. `resident`, `count`, `itemName` and lookup never load. Null and deletion are separate sentinels: null resource index is `-1`; deleted count is `UINT32_MAX`. Checked arithmetic never increments into the sentinel, and an underflow cannot change zero. A failed loader cannot publish an incomplete payload. A loaded object at count zero remains cached until explicit `purge()` (or explicit deletion or catalog destruction).

| Operation | Retention effect | Residency effect |
|---|---|---|
| `appendNamed`, `findCanonicalId`, enumeration (and transitional registration/lookup) | No retaining reference created | No load |
| Construct/copy `CResourceIndex` | Increment target count | No load |
| Move `CResourceIndex` | Transfer reference | No load |
| Destroy reference | Decrement count | No unload |
| `get`, `preload`, `operator*`, `operator->` | No additional count | Demand-load if necessary |
| `borrow(index)` / `CResourceIndex::borrow()` | Scoped extra retain; release on destruction | Demand-load, roll back retain if loading fails |
| `purge` | Releases references owned by reclaimed payloads | Unloads eligible payloads; keeps identity |
| Dynamic `erase` | Requires zero count | Destroys resident payload, if any; leaves tombstone |

### Scoped payload borrowing

Use `auto borrow = images().borrow(index);` or `auto borrow = image_ref.borrow();`
when a payload must remain alive across arbitrary explicit purge or changes to
its originating reference. `CResourceBorrow<List>` is move-constructible, not
copyable or assignable; access through `get()`, `*borrow`, or `borrow->member`
requires a live lvalue guard. A moved-from guard rejects access. It retains the
index before loading and releases on failed loading or guard destruction.
The exclusive catalog-owned payload is never shared or unloaded by the guard.
A live borrow is an external root for cycle collection, so reachable cyclic
payloads remain resident. `CResourceIndex` retains both its slot and the actual catalog identity.

Use borrows as temporary external access guards, not as unreported owning edges
inside catalog payloads. A borrow made through a context-bound index retains the shared catalog owner; for a direct borrowed catalog API the caller must keep the catalog alive. C++ permits raw
references and pointers obtained through a guard to escape its lifetime; such
escapes are the caller's responsibility and must not be used after the guard
or another sufficient retain ends. Direct `get()` and dereference remain
low-level borrowed access for callers controlling the retention lifetime.
No concurrent access or shutdown synchronization is implied.

A zero-count resident may own references to other resources. They are released only when that payload is destroyed. `get` returns a borrowed reference: retain an index for as long as that reference must survive an explicit purge. A resource index retains its original catalog identity rather than resolving a changing accessor during release. For native, non-owned catalogs, the caller must keep that instance alive. Low-level `retain`/`release` must be balanced; RAII wrappers assume a valid catalog and valid counts at destruction.

The normal reference is `CResourceIndex<images, Nullable, OwnerTag>`: a typed slot with RAII retention, actual catalog identity and optional shared ownership of a context-local catalog; no callback is stored in each instance. This deliberately changes its C++ object size, not its serialized representation. Default nonnullable references retain index 0, so register resources before constructing such objects. Nullable references start at `-1` and retain nothing. Copy retains; move transfers and leaves a null moved-from object (a moved-from nonnullable reference cannot be copied or serialized until reset). Destruction releases. Direct assignment is deleted; use the checked setter. For a payload's own resource references specify the payload catalog's `OwnerTag`, so undeclared dependencies fail compilation. `void` owner is for external/application references. A loader scope additionally rejects undeclared direct low-level retain/dereference operations. An unmanaged integer is only an identifier; it does not retain a resource. Manual low-level calls or ownerless wrappers embedded in payloads outside loader scope can bypass the compile-time contract; do not use those to establish catalog dependencies.

## Native and reflected setters

```cpp
using ModelRef = CResourceIndex<models>;
class CCharacter : public CObject {
    ModelRef m_model;
    void onModelChanging(const ModelRef& previous, int old_id, int next_id) {
        // Preflight all fallible checks first. Then reconcile animation state.
        // The callback can access this, the old property and both indices.
    }
public:
    void changeModel(int next) {
        LO6RS_SET_RESOURCE_WITH_CALLBACK(m_model, next, onModelChanging);
    }
    LO6RS_DECLARE_CLASS(CCharacter, CObject);
};
LO6RS_BEGIN_CLASS(CCharacter, "Character")
    LO6RS_RESOURCE_PROPERTY_NAMED_WITH_CALLBACK(m_model, "model", "Model", onModelChanging);
LO6RS_END_CLASS()
```

`LO6RS_TRY_SET_RESOURCE_WITH_CALLBACK(member, next, callback)` (or the historical `LO6RS_TRY_SET_RESOURCE(member, next)`) returns a `CSetResourceResult` containing `m_index`, `m_bSuccess`, and `m_error` where `m_error` is the original `std::exception_ptr`; the throwing macro calls the same operation and rethrows it. Identical values are a no-op. The operation preflights indices/counts, retains the new value without loading, invokes the explicitly selected callback (or the optional historical `on_<member>_changing(const Ref&, int old, int next)` callback) while the old value is still present, then releases the old reference and commits the new index. On rejected preflight, the original reference is retained and the temporary new reference released. Arbitrary callback side effects are **not** rolled back. Callbacks must finish fallible checks before making changes and must not manipulate the same retention counters behind the setter's back. Reentrant changes to the same reference are rejected. The reflection property binds the same owner-aware operation; native, editor, deserialization and undo use it. Generic rollback can call setters again; callback authors must account for that. Undo snapshots are real retained values, and they may keep otherwise unused resources retained until history is cleared or the editor is destroyed.

An explicitly selected callback must be callable with the old reference and both indices; a missing or incompatible callback fails compilation. Prefer the explicit callback macros for new code so that `m_` member naming and lowerCamelCase methods do not depend on token-pasted identifiers. The explicit persistent name in the reflected macro preserves existing serialized keys. The historical optional callback form remains supported for compatibility.

Array, vector and optional descriptors compose with `resource_index_type<Ref>()`. The nested values do not have owner-specific callbacks; edit the owning property via a custom editor or setter if application-specific reconciliation is necessary. Native vector operations that require element assignment, such as `erase`, cannot be applied directly to nonassignable `CResourceIndex` elements; construct a replacement collection and swap, or use generic collection editing. All such serialization uses resource names, not process pointers or unstable numeric slots, in the format's canonical name convention.

## Dependencies and manual purge

`CMasterResourceList master(models(), images(), class_list())` is itself a registered read-only list. It orders prerequisites before dependents (compile-time topological sort), regardless of the argument order, and rejects missing prerequisite tags, duplicate tags and inter-list cycles. The optional first argument `CName` names a distinct master list. `preloadAll()` visits forward, and `purge()` visits backward. These are explicit bulk operations, not automatic loading or eviction. The catalog of classes implements `CResourceList` with hash lookup, stable parent-before-child enumeration and permanent residency. It references the singleton-owned descriptors, rather than claiming exclusive ownership of their metadata. Reference counts represent actual retaining indices, not an artificial permanent pin. `class_list().purge()` always returns zero.

A catalog with `static constexpr auto SAME_LIST = SameList::CYCLIC` permits same-list references. This is independent of the acyclic inter-list dependency graph. Catalogs without it prohibit same-list dependencies. During explicit purge, cycle-enabled catalogs take a sparse snapshot of the live same-list edges, subtract those incoming counts from each total, trace from remaining external roots, detach all unreachable resident payloads, then destroy the detached group and release their outgoing reference values. The algorithm accounts for unloaded targets: they can have counts but no outgoing payload edges. External references and references from other catalogs protect reachable residents. It visits only published resident entries and their actual targets using an intrusive resident queue and a sparse trial-count table. The randomized test compares it against a separate reachability implementation over 1,000 operations.

For reflected CObject payloads the default edge visitor follows directly contained reflected resource-index values, arrays, vectors, optionals and inline objects. It never follows arbitrary shared/raw object pointers. For other payload types, or unreflected/nested ownership, provide an explicit `Edges` visitor listing every actual counted intra-list reference owned by the payload exactly once (including duplicate references). This replaces the default visitor. Omitting an owned edge can leak a cycle; falsely reporting an external edge can reclaim a live resource. Do not perform loading or mutation in an edge visitor. Use explicit owner tags and correct visitor contracts for sound cycle collection. For same-list dependencies without actual cycles the same algorithm is correct, but no separate optimized acyclicity-only policy is provided yet.

Loaders reject recursive *dereferencing during construction*. Cyclic retaining index references can be constructed without loading; see the independent loading rules below. `purge` cannot run during loading, and retaining/dereferencing/mutating catalogs during purge or cycle destruction is prohibited; destructor release is allowed. Under these contracts one reverse master traversal reclaims eligible resident payloads. Explicit deletion also destroys the unreferenced payload, if any. Keep a retaining index alive while borrowing a payload reference and do not use it past purge/destruction. Catalog instances must outlive all their references; destroy dependent catalogs before prerequisites (or explicitly purge and release before teardown). The code assumes serialized single-threaded access. Audio callbacks should consume preloaded, retained resources, not load, purge or allocate. Real-time safety and synchronized handoff have not been implemented.

See `examples/catalog.cpp`, `tests/catalogs.cpp`, `resource_properties.cpp`, `resource_collections.cpp`, `class_catalog.cpp`, `catalog_graph.cpp`, and `reflected_catalog.cpp` for compiled examples and error conditions.

## Independent loading, including circular references

Each entry has a single loader returning a fully initialized `std::unique_ptr<Payload>`. The catalog sets an entry-local loading flag and publishes the pointer only after the loader returns a non-null result. Recursive `get()` or `preload()` on an unfinished entry throws; `resident()` reports false and `itemAddress()` rejects access while that entry is loading. The flag clears on success or exception, allowing retry. No partial payload is published. A loader can catch a failed nested load and return a valid fallback. Completed loads remain resident until explicit purge, deletion or destruction, **including prerequisites in the same catalog**. Failed loaders clean up their local values through RAII; arbitrary application side effects are not rolled back. There is no staged shell API, group transaction or rollback coordinator. This supersedes the earlier experimental `append_staged`/`LinkContext` API, which was not required by circular retention.

For instance, A can retain B's index while loading A and B can retain A's index when B is later loaded. Neither operation dereferences the other payload. A true initialization-time dereference loop is an application error: use retaining indices and defer the actual payload access until after the loader returns. `tests/catalog_loading.cpp` covers circular retention without eager loading, recursive dereference rejection, successful prerequisite retention after failure, fallback and retry. `tests/cross_catalog_loading.cpp` verifies the same cache semantics across catalogs.

## Performance notes

The implementation tracks purge candidates for catalogs that forbid same-list dependencies and published residents for cycle-enabled catalogs, avoiding a scan of every unloaded historical slot. See [performance.md](performance.md) for implementation details, reproducible benchmarks, and the measured dense/sparse tradeoff. Neither the queue nor the collector algorithm is a required application contract.

## File discovery and dependency audits

Include `<lo6rs/filesystem_catalog.hpp>` to discover actual directory entries without coupling the catalog to a filesystem-specific policy. The application maps a relative path to an exact canonical `std::string` (or `std::nullopt` to skip) and provides the decoder that will run later:

```cpp
using namespace lo6rs::resources;
auto indices = discover_directory(images(), asset_directory,
    [](const std::filesystem::path& relative) -> std::optional<std::string> {
        if (relative.extension() != ".png") return std::nullopt;
        return relative.generic_string();
    },
    [](const std::filesystem::path& full_path) {
        return decode_image(full_path); // unique_ptr<Image>, supplied by application
    }, true); // recursive, optional (default false)
images().seal();
```

The helper enumerates regular files without following directory or file symlinks and sorts relative paths by UTF-8 code-unit order before calling the name mapper. It preflights exact canonical names against existing entries before registration (and checks the legacy alias domain during migration). A transitional mapper returning `std::optional<CName>` is still supported. Mapper errors, duplicate names and directory enumeration errors do not append any entries. The lazy decoder receives an absolute path and may hold move-only state (shared by the registered loader closures). No resource payload is loaded by discovery. The filesystem may change after enumeration; a later missing or unreadable file is an ordinary loader failure, not a change of catalog identity. Registration can still be partial if `append` itself fails for a later entry, for example through allocation failure or a throwing application comparator. This is not a transactional asset database. Archive/virtual discovery can use the optional interface below or explicit `append`.

All reflected `CObject` payloads are checked for owned retaining resource references before the new payload is published, even if it was constructed outside the loader and moved in. The audit follows the same reflected containment structure as the default edge visitor, including inline objects, arrays, vectors and optionals. It never dereferences resource payloads, or follows arbitrary shared/raw pointers. `catalog.validateDependencies(index)` performs the same audit on a resident reflected payload after native edits, or does nothing for a valid unloaded entry. It does not load a payload. An undeclared dependency rejects publication or audit; it does not evict completed prerequisites. Use explicit `OwnerTag` arguments for compile-time enforcement. An unreflected member, manually managed count, or later native mutation can still evade automatic enforcement; automatic detection of all such writes would require explicit owner tracking or restricting native C++ access, contrary to the current native-member design. In particular, a decrement-only collector cannot assume that every transfer of ownership of an existing index generates a count change.

See `tests/filesystem_catalog.cpp` and `tests/reflected_catalog.cpp` for directory filtering, deterministic order, no-loading behavior, duplicate/invalid-name errors, delayed decode failure, localization provenance, moved payloads, and a non-loading post-edit audit.


## Virtual files and optional PhysicsFS archives

`<lo6rs/virtual_filesystem.hpp>` is SDK-independent. Implement `CVirtualFilesystem`
with `listFiles(directory, recursive_bool)` and `openRead(path)` for any application
storage system. Paths are case-sensitive, slash-separated logical names, with
no empty, dot or parent components, leading/trailing slash, backslash, colon or
NUL. An empty directory denotes the root. Listings contain regular file paths
relative to that directory. The helper sorts and deduplicates paths, preflights
mapped names, and retains the backend and decoder in the lazy loaders. The
mapper receives the relative path; the decoder receives the full logical path
and a borrowed `std::istream&`. No payload is opened by discovery or retention.
The decoder is responsible for consuming/validating its resource format.

PhysicsFS 3.x or later is one optional backend, in `<lo6rs/physfs.hpp>`. A
source consumer may link `lo6rs::physfs` when enabled (see [build.md](build.md)).
The core and the SDK-independent virtual interface do not link PhysicsFS.

For example, after application-owned `PHYSFS_init(argv[0])` succeeds:

```cpp
using namespace lo6rs::resources;
// Explicit archive list, not a scan of every file in a host directory.
mount_physfs_packs({"data/020-patch.zip", "data/000-base.zip"});
auto files_ptr = std::make_shared<CPhysFSFilesystem>();
auto ids = discover_virtual_files(images(), files_ptr, "assets",
    [](std::string_view relative) -> std::optional<std::string> {
        if (!relative.ends_with(".png")) return std::nullopt;
        return std::string(relative);
    },
    [](std::string_view logical_path, std::istream& input) {
        return decode_image(logical_path, input); // application-supplied
    }, true);
images().seal();
```

The mount helper sorts the supplied pack filenames in UTF-8 code-unit order
and prepends each in that order: `020-patch.zip` overrides `000-base.zip`,
regardless of the argument order. Duplicate basenames and already-mounted
paths reject. Mount failure attempts to unmount the mounts made by that call;
a failed rollback is reported. Existing mounts remain below the new packs.
Callers can instead configure PhysicsFS search paths entirely themselves;
the adapter only sees the effective merged namespace. PhysicsFS owns archive
compression and supported archive formats. The fixtures exercise stored and
deflated ZIPs. No built-in ZIP parser or writer is introduced.

The adapter streams with bounded buffering (8 KiB), and its input streams are
nonseekable. Use a decoder compatible with nonseekable inputs. PhysicsFS must
remain initialized until all streams close and catalog loaders stop using it.
The application owns initialization, mount/unmount, write directories, shutdown
and symlink policy (leave PhysicsFS symlinks disabled for untrusted packs).
Do not mutate mounts concurrently with discovery or reading. Already resident
resources remain resident until explicitly purged; subsequent loads see the
current overlay while retaining the existing catalog identity. Missing files
and decode failures do not publish a resident resource. As with directory
discovery, registration itself may be partial if an individual append fails.
No automatic remount, hot reload, write support, archive trust or sandbox
contract is provided.

## Migration from the eager-lease API

The earlier `<lo6rs/resources.hpp>` header, `ResourceManager`, `ResourceCatalog<T,Tag>`, `ResourceHandle<T>`, `ResourceId`, `ResourceInfo` and `Lease<T>` have been removed. They are not compatibility aliases. Existing callers must migrate, and an installation over an older prefix may leave a stale removed header; use a clean installation prefix when upgrading.

- Register names and loaders with `StaticResourceList` or `DynamicResourceList::append` (and seal the static catalog when discovery is complete). Declare permissible catalog dependencies in the tag; store typed `CResourceIndex` members in payloads for actual retaining edges.
- Construct a `CResourceIndex<accessor>` to retain the slot without loading it. Dereference it to load on demand, or explicitly `preload` when eager loading is desired. Keep the index alive while borrowing the payload. A context-owned index extends its actual catalog's lifetime; native accessor catalogs remain borrowed. See [independent asset catalogs](asset-contexts.md#independent-resource-catalogs) for binding and loader-lifetime contracts.
- Call `purge()` on a catalog or `CMasterResourceList` to unload eligible resources, including dependent-first reclamation. Successfully loaded prerequisites remain cached on dependent loader failure; there is no transactional eager dependency walk.
- The old byte estimates, `resident_bytes()`, FIFO `evict_one()` and budget-driven `evict_until()` have no direct replacement. Byte accounting and budget eviction would need a separate current-architecture design if applications require them.
- `metadata::CSnapshot()` now inspects the registered lists and includes resource entries' retain counts and residency. It does not reproduce the removed manager's per-resource byte estimates, external-only counts, queue flags or explicit dependency edges.
- Historical serialization profiles, ordinary `CList` / `CListIndex`, and the `resources` namespace used by the current catalogs remain supported. Non-null resource references in the demo retain their name-based serialized representation; general compatibility with old files is application- and schema-dependent.

See `examples/demo.cpp` for the migrated custom-codec and historical-profile demonstration, `tests/catalog_retention.cpp` for a randomized cross-catalog retention model, and `tests/metadata.cpp` for non-retaining diagnostics.


## Implementation map

Read this section when changing list or catalog internals rather than consuming
an existing catalog. The top-level `lists.hpp` and `catalogs.hpp` headers are
convenience entry points; they do not own the implementations.

### Ordinary lists and registry views

| Header under `include/lo6rs/lists/` | Responsibility |
|---|---|
| `base.hpp` | Type-erased list contract and live-list registration. |
| `index.hpp` | Typed positional indices and their positional codec. |
| `value_list.hpp` | Owned ordinary values, non-recycled indices, lookup and edits. |
| `item_type.hpp` | Reflected ordinary list references encoded by name. |
| `registry.hpp` | Read-only registry views and publication of the built-in lists. |

An ordinary list does not retain its referenced items. A resource index, by
contrast, maintains a counted reference that protects a payload against purge.
Use the named list-item descriptor for persistent ordinary references; the bare
`CListIndex` codec represents a positional integer. Deleted ordinary slots are
not reused. Resource catalogs have a separate canonical-name reinstatement
policy. Ordinary list lookups and duplicate-name checks scan live entries
without allocating a temporary enumeration of their IDs.

### Resource catalogs

| Header under `include/lo6rs/resources/` | Responsibility |
|---|---|
| `policies.hpp` | Dependency declarations, sentinel values and ordering policy. |
| `list.hpp` | Abstract resource-list contract, independent of configured codecs. |
| `basic_list.hpp` | Static and dynamic catalogs, entry lifetime, loading and retention. |
| `borrow.hpp` | Scoped retain and payload access. |
| `class_catalog.hpp` | Permanently resident native class metadata catalog. |
| `master.hpp` | Dependency ordering, bulk preload and reverse-order purge. |
| `index.hpp` | Typed retaining index and owner-aware transactional setter. |
| `index_codec.hpp` | Resource name-domain selection, Binary dictionaries and format hooks. |
| `index_type.hpp` | Reflected retaining-index descriptor and reference visitation. |
| `macros.hpp` | Native setter and managed reflected property declarations. |
| `detail/name_directory.hpp` | Canonical identity, live aliases and sorted IDs; rollback of failed publication. |
| `detail/cycle_collection.hpp` | Sparse trial-count subtraction and reachability, independent of native reflection. |
| `detail/operations.hpp` | Loading/purge scope checks and checked count arithmetic. |

A fresh append and a reinstatement both stage the slot, then publish the live
alias and sorted ID through the same name-directory operation. Only a fresh
append creates a canonical mapping. On failure the directory removes only the
mappings created by that attempt; the catalog restores the tombstone or removes
the unpublished slot. The cycle collector computes a set of unreachable IDs
without destroying payloads; the catalog detaches the entire doomed group before
running destructors.

Narrow headers are independently includable. Pure list policies, retaining
indices, and codecs do not require native class registration or selection of the
application's format inventory. Concrete value lists and catalogs use native
type descriptors, but can be used with non-reflected payloads without linking
an application metadata provider. Include `lists/registry.hpp` (or the original
convenience headers) when using the built-in class and list registry views.
Native class publication still requires the application metadata provider.
