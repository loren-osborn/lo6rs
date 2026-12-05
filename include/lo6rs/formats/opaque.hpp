/** @file
 * @brief Retained unknown values, field spelling and document provenance.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/memory.hpp>
#include <lo6rs/unknown_definitions.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace lo6rs::serialization {
// A lossless token tree for an opaque value within a named-field format.
// Structural delimiters are represented explicitly; leaf spellings are kept
// verbatim rather than guessed to be a particular native type.
struct CGenericValue {
    enum class Kind { VALUE, FRAGMENT, QUOTED, OBJECT, SEQUENCE, GROUP };
    Kind kind = Kind::VALUE;
    memory::String spelling;
    memory::Vector<CGenericValue> children;
    bool operator==(const CGenericValue&) const = default;
    void render_into(std::string& out) const {
        char open = 0, close = 0;
        switch (kind) {
        case Kind::OBJECT:
            open = '{';
            close = '}';
            break;
        case Kind::SEQUENCE:
            open = '[';
            close = ']';
            break;
        case Kind::GROUP:
            open = '(';
            close = ')';
            break;
        default:
            break;
        }
        if (open)
            out += open;
        out += spelling;
        for (auto& child : children)
            child.render_into(out);
        if (close)
            out += close;
    }
    std::string render() const {
        std::string out;
        render_into(out);
        return out;
    }
};
struct CFieldHeader {
    std::string key;
    std::string spelling;
};
struct CGenericProperty {
    memory::String key;
    CGenericValue value;
    memory::String header_spelling{};
    CGenericProperty() = default;
    CGenericProperty(std::string_view k, CGenericValue v, std::string_view header = {})
        : key(k), value(std::move(v)), header_spelling(header) {}
    // Immutable typed interpretation of the current bytes, if promoted.
    std::shared_ptr<const CRuntimeValue> promoted;
    bool operator==(const CGenericProperty& other) const {
        return key == other.key && value == other.value && header_spelling == other.header_spelling;
    }
};
struct CFieldLayout {
    memory::String prefix, header;
    CFieldLayout() = default;
    CFieldLayout(std::string_view p, std::string_view h) : prefix(p), header(h) {}
};
struct CObjectLayout {
    memory::UnorderedMap<memory::String, CFieldLayout, memory::CStringHash, std::equal_to<>> fields;
    memory::String closing;
};
// Owned, immutable document evidence for opaque values whose byte representation
// depends on file-local mappings. Format-specific code validates and replays it.
struct COpaqueStreamProvenance {
    virtual ~COpaqueStreamProvenance() = default;
};
/// Retained recovery evidence for one native object; not a replacement native schema.
/// Document-local provenance may constrain which profile or identity context can re-export it.
struct CGenericData : memory::CAllocated {
    memory::String format;
    std::optional<memory::String> unknown_class_name;
    memory::Vector<CGenericProperty> properties;
    memory::Vector<memory::String> schema, order;
    // Non-owning program-lifetime descriptor of the inferred placeholder base.
    const CClassInfo* unknown_base = nullptr;
    std::optional<CObjectLayout> layout;
    // Consumer-defined physical schema/dictionary identity for opaque bytes.
    std::optional<memory::String> opaque_context;
    // Opaque graph values may refer to document-local identities.
    bool graph_identity_context = false;
    std::shared_ptr<const COpaqueStreamProvenance> stream_provenance;
    // Immutable evidence from the graph or tree read; independent values stay above.
    std::shared_ptr<const CUnknownPropertySet> unknown_definitions;
    std::shared_ptr<const CUnknownClass> unknown_class;
};
struct CFormat;
} // namespace lo6rs::serialization
