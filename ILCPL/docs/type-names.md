# Canonical type names

Native type identity is independent of its spelling. `CTypeNames` is a
catalog-scoped name service; it does not determine `CTypeId` equality.

```cpp
ilcpl::CTypeCatalog catalog;
ilcpl::CTypeNames names(catalog);
names.bind<world::CEnemy>("world::Enemy");
const auto& descriptor = catalog.registerType<const world::CEnemy*>();
// names.canonicalName(descriptor) == "world::Enemy const*"
// names.find("const world :: Enemy *") == &descriptor
```

Fundamental types and void have built-in canonical names. Classes, unions
and enums require an explicit name supplied by their registering application.
`bind` rejects conflicting names, renaming, and non-leaf types. Rebinding
exactly the same name to the same type is idempotent. A successful bind
registers the leaf in the catalog. Unnamed descriptors return an empty name.
Lookup only finds registered types; it never creates new descriptors. Names
are case-sensitive and are not persistent wire identifiers or localized text.

The initial grammar supports ASCII identifiers, namespace qualification,
optional leading `::`, fundamental integer specifier permutations, leading
and trailing const/volatile qualifiers on the base type, pointer qualifiers,
and terminal lvalue/rvalue references. Whitespace around tokens is ignored.
Canonical cv qualifiers follow the type they qualify, in const-volatile order.
For example, `const X*` and `X const *` are equivalent, whereas `X* const`
is distinct. Invalid, unsupported and unknown spellings return null.
Template argument lists, arrays, function declarators, member pointers,
qualified-name aliases and compiler-specific names are deferred. This is
not a full C++ parser or a platform ABI mangler.

`CTypeNames` uses an optional polymorphic memory resource for name storage
and temporary normalization. Its resource and associated catalog must
outlive it; the resource must also outlive any returned name string. The
initial lookup scans the registered types; an index can be added when tests
and measured workloads justify it.
