# Serialization and backward compatibility

> **Design update (2026-11-25):** See [agreed design direction](design-decisions-2026-11-25.md) for the next implementation requirements. This guide describes the existing baseline; newer requirements there may supersede it.

## Usage and format contract

Use `serialization::write_object(std::ostream&, const CObject&, const Format&, const Context&)` and `read_object` with a mutable object. `format<Text>()`, `format<Binary>()`, `format<Wire>()` and `formats()` supply descriptors. The caller chooses the format and profile, constructs the destination class, and manages framing. Standard streams are not assumed seekable. Open physical binary files in binary mode. Errors throw `serialization::Error` or a native validation exception. Do not reuse a partially written stream as though the write were atomic.

The built-in formats are independent examples, not recovered historical encodings:

- Text: braces, quoted human-readable names, equals signs, semicolons, escaped strings, ordered fields and count-prefixed sequences (`[count;value;...]`). It is intentionally **not JSON**. Named fields can be read in any order, with duplicate/missing-field validation. Configurable unknown-field preservation retains structured lexical values and relative field order; field-boundary whitespace is normalized.
- Binary: fixed-width little-endian scalar values, bit representations for supported floating-point values, explicit lengths and schema order. No raw native struct dumps or padding.
- Wire: compact unsigned varints and signed ZigZag varints, binary floating-point values and length-prefixed strings; field order from the schema. No packet framing, session negotiation, replication/delta encoding or compression.

Exact byte fixtures, malformed input and numerical boundary tests are in `tests/formats.cpp`. The `Context` bounds string lengths, collection counts and nesting depth; this is not a fully hardened parser for arbitrary adversarial input. The caller should bound the enclosing message and check trailing bytes when required. Object and list references serialize persistent names/IDs, not unstable addresses. For individual object operations, the caller prebinds live object identities with `Context::bind`; cycles among prebound references work without recursively serializing pointers. `Context::bind(id, const CObject&)` supports writing const objects and resolving const, but not mutable, pointer references. Automatic graph allocation is provided separately below.

## Automatic graph serialization

Include `lorrs/graph.hpp` (also in the umbrella header). `write_graph(stream, root, format, context)` traverses the **serialized** references encountered in codec writes, including pointers inside collections and compatibility adapters. It assigns local IDs in first-discovery order (`1` is the root), preserving shared references, cycles and actual registered derived classes. `read_graph` reads the class table, creates all objects with their reflected default factories, binds every identity, and then reads the bodies. The returned movable `ObjectGraph` holds one shared owner per reconstructed node. `root()`, `at(i)` and `size()` expose the result; `shared_root()` and `shared_at(i)` expose the existing shared control blocks. Raw pointers remain borrowed; reflected shared and weak pointers use ordinary C++ ownership semantics and preserve identity. Strong shared-pointer cycles in application objects must be broken by the application; the resource cycle collector does not collect arbitrary CObjects. A root-only write discovers reachable objects, while the ObjectGraph overload preserves all original nodes and their identity order. Borrowed references require their target to remain alive; native destructors must not assume other graph nodes survive destruction.

```cpp
std::stringstream bytes;
const auto& format = lorrs::serialization::format<lorrs::serialization::Text>();
lorrs::serialization::write_graph(bytes, root, format);
auto owned = lorrs::serialization::read_graph(bytes, format);
// owned.root() has the original dynamic class and reconstructed references.
```

The experimental graph envelope contains `Classes` (ordered class names) and `Objects` (the matching sequence of ordinary object bodies). Text uses human-readable class and field names and exposes body values directly, not escaped nested documents. Binary/wire use programmatic class names and their own sequence encodings. It is not a historical Velocity format. No external identity bindings are accepted for automatic graphs. All pointer targets must be live at write time, and references to inline subobjects cannot automatically preserve subobject identity. Class factories and migration functions may have external side effects that cannot be rolled back. `Context::allow_graph_class` can restrict permitted classes, especially when loading files, and `max_graph_bytes` (default 64 MiB), `max_collection`, `max_string` and `max_depth` constrain I/O. The graph reader does not seek or buffer ahead; applications should still check framing/trailing data as appropriate. Write buffers encoded bodies to discover references before emitting the class table, with a byte budget, and an output failure can leave a partial stream. These controls do not make arbitrary codecs or native constructors safe for adversarial inputs.

See `examples/graph.cpp` and `tests/graph.cpp` for complete runnable examples, round trips in all formats, legacy class names, class policy, malformed data, size limits and consecutive graphs on a stream.

## Unknown fields and classes

The `Context::unknown_fields` policy is reject (default), ignore, preserve, or delegate. Delegate calls `CObject::handle_unknown_property(key, GenericValue)`; a true return consumes the property, a false return uses `unknown_fallback`. `GenericData` in the base object is allocated on demand and contains dynamic properties, the originating format and source order. `generic_properties()` exposes a read-only structured view; `edit_generic_property` and the generic editor support explicit edits. The token tree keeps original quoted/fragment spellings and balanced nesting; it does not infer arbitrary native type identities. Generic names cannot shadow declared properties. A failing parse leaves previous generic data intact. Native handler side effects outside registered properties cannot be rolled back. Unknown values must be emitted in their originating capable format; positional binary/wire reject them instead of inventing a representation. This is semantic/lexical preservation, not guaranteed byte-exact document preservation.

`Context::unknown_classes=UnknownClassPolicy::preserve` permits unknown graph class names in formats providing `read_generic` / `write_generic`; strict mode remains the default. A typed placeholder retains the original class name and fields. Existing base fields are decoded when present; absent base fields retain their default values and are not invented in the re-export. Unrecognized fields are preserved on placeholders even when the ordinary unknown-field policy is strict. Native code must not treat placeholders as genuine implementations of unknown behaviors.

Every non-final polymorphic class used as a raw/shared/weak pointer deserialization target (including within standard collections and custom profile adapters) requires an out-of-line factory definition. Use `LORRS_DEFINE_UNKNOWN_OBJECT(Base, Placeholder, "Unknown …")` for a default-constructible concrete base, or define a derived class that implements necessary pure virtual methods and register it with `LORRS_REGISTER_UNKNOWN(Base, Placeholder)`. The macro checks compatibility, non-abstractness and constructibility. It defines the base's static factory declared by `LORRS_DECLARE_CLASS`; missing factories fail linking even across translation units. CObject has a built-in generic placeholder. Method-only argument types do not impose this obligation. Final classes cannot have unknown subclasses. The `tests/build_contracts/unknown_*` files demonstrate split-TU definitions.

The graph reader allocates known classes first. For unknown classes it uses the expected pointer target class to choose the appropriate factory lazily. A root with no typed incoming reference defaults to `CUnknownObject`; set `unknown_root_base` or supply `unknown_base_for(original_name)` when more precise type information is available. If an unknown identity is first encountered through a broad base and later through an incompatible narrower base, the reader rejects the graph rather than manufacture a second identity or unsafe cast; a base hint resolves this case. `allow_graph_class` restricts known factories; when present, unknown factories also require explicit permission through `allow_unknown_graph_class`. These restrictions do not constitute a security sandbox.

Use `write_graph(stream, original_graph, format, context)` for graphs containing opaque data. It preserves the original record order and local IDs, including records reachable only through opaque fields. A root-only write rejects opaque data because it cannot reliably discover/rewrite hidden reference identities. Do not interpret opaque identifiers as ordinary native pointers. Opaque data cannot automatically change encoding or schema. Unknown named values and classes currently round-trip with Text; no claim is made about actual historical Velocity grammar or Krisztián's editor fixtures.

## Compatibility profiles

Each class can describe an alternative ordered schema with `LORRS_PROFILE(programmatic, human, fields)`. An ordinary field is a pair of current programmatic member name and historical serialized name. A profile may omit or reorder fields. `LORRS_PROFILE_NAMED(profile_id, profile_label, historical_class_id, historical_class_label, fields)` also provides a historical class name for automatic graph serialization. The selected profiles must resolve class names unambiguously. `Context::select(class_info, "profile")` selects it independently of other classes, including nested and base classes. No global version integer is required. The default reads/writes the current human names in text. Binary and wire use the selected schema's order.

The more powerful `CSerializedField::adapt<C,T>` binds a legacy field to typed getter/setter functions. In `tests/compatibility.cpp`, old integer hit points are generated from modern floating health, and reading them also initializes a second member. A lossy write is explicitly rejected. Similar adapters can split or combine fields. The migration functions themselves decide conversion policy. An omitted field stays at its destination value unless an adapter or caller supplies a default; initialize the destination accordingly. Inherited profiles are composed base-first, so arbitrary historical flattening across class boundaries is not implemented.

The reader stages and validates incoming values, snapshots registered copyable members for rollback, applies staged changes, then validates every registered property again. Custom migration functions should only modify registered members and should not have irreversible external side effects. Throwing native restoration or side effects cannot be made transactional by this generic system. Profiles do not retain old native layouts. Renaming a human name breaks default textual compatibility unless a profile accounts for it.

## Adding a value type

Use a `Codec<T,F>` specialization in `lorrs::serialization` with these paired operations:

```cpp
static void write(std::ostream&, const T&, const Context&);
static T read(std::istream&, const Context&);
```

The complete `demo::Point` codec in `examples/demo.cpp` shows a generic implementation for format tags using scalar codecs and format aggregate hooks. Alternatively use full specializations per format, with declarations visible in headers and definitions in separate source files. See `tests/build_contracts/custom.hpp` and `custom.cpp`. The property descriptor is `lorrs::value_type<T>()`.

## Adding a format

A format tag provides its identifier, label, human-readable flag, aggregate and sequence read/write hooks, and the scalar codec operations appropriate for that tag. A simple demonstration fourth format is in `tests/build_contracts/config.hpp` (extends Text). Supply a common configuration header defining `lorrs::serialization::ConfiguredFormats`, e.g. `std::tuple<Text,Binary,Wire,Additional>`, and compile **all** relevant TUs and adapters with `LORRS_FORMAT_CONFIG` naming that header. Inconsistent settings violate the C++ ODR. This is program-level configuration, not a runtime plugin ABI.

Property descriptor construction instantiates both read and write bindings for all configured formats. Incorrect or missing declarations fail the compile-time checks; missing out-of-line definitions fail linking when the dispatch table is retained. The executable's format list can be inspected at runtime; calls can choose any configured format. No runtime enable/disable state is necessary. See the positive and intentionally failing build contracts. A format added only to a separately loaded binary after program compilation cannot satisfy this closed-set completeness contract.
