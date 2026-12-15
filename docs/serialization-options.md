# Serialization options and operation context

Most applications never need to construct a `CContext` directly. Choose a
[physical plan](persistence-guide.md), then provide a `CSerializationOptions`
only if you need something other than the default strict policies and limits.
This is separate from the class definition, format and prepared plan.

## Configure an ordinary operation

```cpp
CSerializationOptions options;
options.limits().m_maxDepth = 64;
options.limits().m_maxGraphBytes = 8u << 20;
plan.readObject(input, byte_count, destination, options);
```

The application supplies values, not a live graph reader, transaction or
stream service. The same options can be reused across independent calls.
Document entry points take a codec-facing `const CContext&`; the intentional
one-way construction from `CSerializationOptions` creates fresh state and
allows direct use without another family of overloads. A `CContext` cannot
be implicitly converted back into options. An active context is not reusable
root configuration.

For the first result-based primitive reads and the optional application
Boolean repair callback, see [error handling and recovery](error-handling.md).
Existing object-read entry points remain throwing during the migration.

## A complete example

This program uses ordinary tree serialization and a real reflected color.
It authorizes only the color class, checks the reconstructed object, rejects
an independently disallowed class, and uses the original options again. The
reader and writer do not install traversal services or alter the caller's
limits and policies.

<!-- lo6rs-example: serialization_options -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <cassert>
#include <sstream>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

using namespace lo6rs;
using namespace lo6rs::serialization;

int main() {
    CColor original(10, 20, 30, 255);
    CSerializationOptions options;
    options.limits().m_maxDepth = 16;
    options.limits().m_maxGraphBytes = 4096;
    options.policy().m_allowGraphClass = [](const CClassInfo& cls) {
        return &cls == &CColor::GetStaticClassInfo();
    };

    const auto& plan = default_stream_binary();
    std::ostringstream out;
    plan.writeTree(out, original, options);
    const auto bytes = out.str();
    std::istringstream input(bytes);
    const auto restored_ptr = plan.readTreeStrict(input, options);
    assert(dynamic_cast<const CColor&>(*restored_ptr) == original);
    assert(input.peek() == EOF);

    auto denied = options;
    denied.policy().m_allowGraphClass = [](const CClassInfo&) { return false; };
    std::istringstream forbidden(bytes);
    bool rejected = false;
    try {
        (void)plan.readTreeStrict(forbidden, denied);
    } catch (const CLegacyException&) {
        rejected = true;
    }
    assert(rejected);
    assert(options.limits().m_maxDepth == 16 && options.bindings().empty());
    std::istringstream again(bytes);
    assert(dynamic_cast<const CColor&>(*plan.readTreeStrict(again, options)) == original);
}
```

## What belongs in options?

| Need | Interface | Notes |
|---|---|---|
| Bound input and staging | `limits()` | Five unchanged default ceilings, below. |
| Authorize class construction or recovery | `policy()` | Includes allowlists, unknown-field/class policy and trusted mismatch callbacks. |
| Select semantic definitions and catalogs | `setAssetContext()`, `select()`, `knowledge()` | An asset environment is shared explicitly. An exclusive selected definition is authoritative. |
| Resolve borrowed references in a direct object | `bind(id, object)`, `bindings()` | The caller keeps objects alive. Mutable and const references are distinct. Automatic trees/graphs own their namespace and reject external identities. |
| Supply host-specific codec data | `formatState()` | `memory::any` is copied by value; store a shared handle for intentionally shared host state. |
| Choose an identity representation | `identityEncoding()` | Defaults to sequential IDs. Physical eligibility still depends on the selected format. |

The default values of `CSerializationLimits` are:

| Member | Default | Meaning |
|---|---:|---|
| `m_maxString` | 1 MiB | Decoded string length and other string bounds as specified by a codec. |
| `m_maxCollection` | 1,048,576 | Maximum collection cardinality (some document grammars also bound aggregate counts). |
| `m_maxDepth` | 128 | Remaining structural depth, including the root. Grammar recursion may also consume depth. |
| `m_maxGraphBytes` | 64 MiB | Existing physical document/record/staging byte ceiling, not solely graph data. |
| `m_maxBlobBytes` | 16 MiB | Individual bulk payload ceiling. |

These are ceilings checked by the respective grammar, not reservations or a
universal process-memory limit. Trusted custom codecs must honor their own
bounds. No policy option authorizes silently losing state or selecting a
different representation. For recovery and schema authority, see [asset
contexts](asset-contexts.md) and [unknown recovery](unknown-recovery.md).

## When implementing a codec

A native codec receives `const CContext& context` for the synchronous call.
Inspect `context.limits()`, `context.policy()`, `context.knowledge()` or
`context.formatState()` when the contract needs that information. The current
reflected field is available through `context.field()`; its class/property/type
pointers and string view are borrowed. They are not owning handles.

| Operation | What is inherited |
|---|---|
| `atField(location)` | Same operation, new field location, unchanged depth. |
| `nested()` | Same operation and applicable services, one fewer depth level. |
| `sequenceElement()` | Same as `nested()`, increments the current field's sequence depth. |
| `nestedDocumentInheritingKnowledge()` | Fresh physical/identity/traversal state; copies the semantic policy and knowledge and shares the active asset-read transaction when present. |
| `nestedDocumentIsolated(options)` | Fresh physical/identity/traversal state and independently supplied options, clamped to parent limits. |

The last two helpers apply only when the physical format actually contains a
separate framed document. Supply an exact boundary and account for its bytes
in the parent. A failure in an inherited read must propagate to the enclosing
asset transaction. Isolated options cannot reuse the parent's asset environment
or carry external identity bindings. Isolated asset transactions commit
independently; these helpers are not a general rollback facility for external
callback effects. See [nested document scopes](stream-formats.md#explicit-nested-document-scopes).

Application code must not manipulate internal traversal callbacks, selected
body dispatch pointers, physical sessions or active transaction state. The
library owns those mechanisms; an operation's internal `detail` access is not
a supported extension contract. Use public format/registry/codec interfaces
instead. Do not retain a live context beyond its operation or convert it into
root options. In particular, borrowed services may no longer be valid even
when a context copy itself is still alive.

For migrating older source, see the [pre-alpha migration note](pre-alpha-migration.md).
