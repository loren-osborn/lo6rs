# Application localization

> **Current API guide.** Translation applies to application-facing strings, not reflection names or serialized output.

Use this guide to translate visible application labels and extract source keys
from assets. Keep class, property and resource identities independent of the
active language.

## Contents

- [Source keys and language selection](#source-keys-and-language-selection)
- [Editor-build extraction](#editor-build-extraction)
- [File-backed resource extraction](#file-backed-resource-extraction)

## Source keys and language selection

`lo6rs::localization::CLocalizedString` stores a source string and optional context using `memory::String` (the standard string template with the link-selected allocator). The constructor accepts `std::string_view` and optional `std::string_view` and copies their contents. `source()` and `context()` return `const memory::String&` and `const std::optional<memory::String>&` respectively. This is a source-level change from the earlier `std::string` accessors: use `auto`, string views, or explicitly construct an owning `std::string` when required. Absent and empty context remain distinct. Language packs also store translations using the provider; `translate()` still returns `std::string` and file encodings are unchanged. See [memory management](memory.md#pmr-interoperability-and-strings). It is an ordinary copyable native value with paired `CCodec<CLocalizedString,F>` for every configured format. A reflected member may use `value_type<CLocalizedString>()`; the generic editor can edit the serialized source/context. Canonical class/property names and serialized values are never translated.

Save the following as `language.cpp`. It uses no scripting or UI adapter.

<!-- lo6rs-example: localization_pack -->

```cpp
#include <lo6rs/lo6rs.hpp>
#include <cassert>
#include <stdexcept>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()

int main() {
    using namespace lo6rs::localization;
    CLocalizedString play{"Play", "menu button"};
    CLocalizedString action{"Play", "action verb"};
    CLanguagePack french;
    french.add(play, "Jouer");
    select_language(&french);
    assert(translate(play) == "Jouer");
    assert(translate(action) == "Play"); // context is part of the key
    select_language(nullptr); // deselect before destroying the borrowed pack
    assert(translate(play) == "Play");
    bool rejected_bool = false;
    try {
        french.add(play, "Another translation");
    } catch (const std::exception&) {
        rejected_bool = true;
    }
    assert(rejected_bool);
}
```

Compile with `c++ -std=c++20 -Iinclude -Iembedded/ilcpl/include language.cpp -o language` and run
`./language`. CTest compiles and runs this exact example.

The exact key is `(source, optional context)`; absent and empty context differ. The language pack is a map with source-text fallback, rejecting duplicate keys. `CLanguagePack::write` and `read` use any configured serialization format. The pack encodes a sequence of `Key`/`Translation` records, with keys containing `Source` and `CContext`. A failed read leaves the previous pack intact. A selected pack is a borrowed pointer: the application retains its lifetime until deselection. This startup selection is single-threaded. The actual language selection policy (configuration file, OS locale, CLI, etc.) is an application decision.

`CLocalizedString::literal(source)` is the explicit nonlocalizable mode used by
[canonical fallback storage](fallback-values.md). It does not collect a key,
cannot be added to a language pack, and always returns its source from
`translate()`. `localizable()` distinguishes it from an application-facing key.
Use an ordinary string descriptor for persisted literal text; the existing
localized-key codec rejects a literal carrier rather than losing this distinction.

## Editor-build extraction

Configure `-DLO6RS_COLLECT_LOCALIZATION=ON` consistently across the application and linked adapters. In these builds constructing a localized string with an explicit source records its source/context in the global extraction catalog. Default construction and copying do not independently register new keys. Static native strings are included. Wrap resource deserialization in a provenance scope:

```cpp
{
    CResourceOrigin source{"levels/castle.map"};
    // Load/deserialize the resource. LocalizedString constructions are collected.
}
extraction_catalog().writeFiles("translations/source");
```

Nested scopes restore the enclosing origin. Pack reads suppress collection, so reading translations does not itself introduce new application keys. Identical keys within an origin are deduplicated; ordering is deterministic. The extraction source-file syntax uses the built-in Text codec even if the application selects other resource formats. The extraction catalog generates `executable.l10n`, one numbered `resource-N.l10n` for each origin, and `manifest.l10n` mapping those files to original resource paths. Numbered filenames avoid path traversal and filesystem-length problems; the manifest is authoritative. Use a dedicated output directory or clean stale generated files as needed. File writing reports errors but is not an atomic directory replacement. The extraction operation does not automatically load resource catalogs: an application can perform an explicit extraction pass to load all relevant resource files with their origin scopes. In non-extraction builds ordinary localized-string construction does not update the global source catalog. The editor UI itself need not be translated.

See `tests/localization.cpp` and the compiled `examples/catalog.cpp`. No gettext dependency is required, and neither the pack grammar nor extraction filenames are a commitment to a historical external file format.

### File-backed resource extraction

`discover_directory` from `<lo6rs/filesystem_catalog.hpp>` supplies an absolute file path to the application's deferred decoder. For a localized resource loader, establish `CResourceOrigin` using an application-wide stable file identifier before constructing or deserializing its values. For example, capture the application's asset root and scope the relative path:

```cpp
[asset_root](const std::filesystem::path& path) {
    lo6rs::localization::CResourceOrigin origin(
        path.lexically_relative(asset_root).generic_string());
    return decode_resource(path);
}
```

Use a common root or another unambiguous file identifier when multiple catalogs contain similarly named files. Discovery itself does not collect or load strings; an explicit editor extraction pass can preload the desired catalogs or files. `tests/filesystem_catalog.cpp` exercises this using a real file and verifies provenance and unchanged reference counts. The library does not choose which archives or resources to scan, and does not change language selection or serialization.
