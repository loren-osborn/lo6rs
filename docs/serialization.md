# Serialization and backward compatibility

## Usage and format contract

Use `serialization::write_object(std::ostream&, const CObject&, const Format&, const Context&)` and `read_object` with a mutable object. `format<Text>()`, `format<Binary>()`, `format<Wire>()` and `formats()` supply descriptors. The caller chooses the format and profile, constructs the destination class, and manages framing. Standard streams are not assumed seekable. Open physical binary files in binary mode. Errors throw `serialization::Error` or a native validation exception. Do not reuse a partially written stream as though the write were atomic.

The built-in formats are independent examples, not recovered historical encodings:

- Text: braces, quoted human-readable names, equals signs, semicolons, escaped strings, ordered fields and count-prefixed sequences (`[count;value;...]`). It is intentionally **not JSON**. Formatting and unknown fields are not retained. Field order is checked.
- Binary: fixed-width little-endian scalar values, bit representations for supported floating-point values, explicit lengths and schema order. No raw native struct dumps or padding.
- Wire: compact unsigned varints and signed ZigZag varints, binary floating-point values and length-prefixed strings; field order from the schema. No packet framing, session negotiation, replication/delta encoding or compression.

Exact byte fixtures, malformed input and numerical boundary tests are in `tests/formats.cpp`. The `Context` bounds string lengths, collection counts and nesting depth; this is not a fully hardened parser for arbitrary adversarial input. The caller should bound the enclosing message and check trailing bytes when required. Object and list references serialize persistent names/IDs, not unstable addresses. The caller prebinds live object identities with `Context::bind`; reading an object graph does not automatically allocate all objects or infer their dynamic classes. Cycles among prebound references work without recursively serializing pointers.

## Compatibility profiles

Each class can describe an alternative ordered schema with `LORRS_PROFILE(programmatic, human, fields)`. An ordinary field is a pair of current programmatic member name and historical serialized name. A profile may omit or reorder fields. `Context::select(class_info, "profile")` selects it independently of other classes, including nested and base classes. No global version integer is required. The default reads/writes the current human names in text. Binary and wire use the selected schema's order.

The more powerful `CSerializedField::adapt<C,T>` binds a legacy field to typed getter/setter functions. In `tests/compatibility.cpp`, old integer hit points are generated from modern floating health, and reading them also initializes a second member. A lossy write is explicitly rejected. Similar adapters can split or combine fields. The migration functions themselves decide conversion policy. An omitted field stays at its destination value unless an adapter or caller supplies a default; initialize the destination accordingly. Inherited profiles are composed base-first, so arbitrary historical flattening across class boundaries is not implemented.

The reader first stages the incoming values, validates and then applies them, snapshotting the registered copyable members for rollback. Custom migration functions should only modify registered members and should not have irreversible external side effects. Throwing native restoration or side effects cannot be made transactional by this generic system. Profiles do not retain old native layouts. Renaming a human name breaks default textual compatibility unless a profile accounts for it.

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
