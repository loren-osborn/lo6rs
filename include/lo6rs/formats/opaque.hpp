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
struct GenericValue {
    enum class Kind { value, fragment, quoted, object, sequence, group };
    Kind kind = Kind::value;
    memory::String spelling;
    memory::Vector<GenericValue> children;
    bool operator==(const GenericValue&) const = default;
    void render_into(std::string& out) const {
        char open = 0, close = 0;
        switch (kind) {
        case Kind::object:
            open = '{';
            close = '}';
            break;
        case Kind::sequence:
            open = '[';
            close = ']';
            break;
        case Kind::group:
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
struct FieldHeader {
    std::string key;
    std::string spelling;
};
struct GenericProperty {
    memory::String key;
    GenericValue value;
    memory::String header_spelling{};
    GenericProperty() = default;
    GenericProperty(std::string_view k, GenericValue v, std::string_view header = {})
        : key(k), value(std::move(v)), header_spelling(header) {}
    // Immutable typed interpretation of the current bytes, if promoted.
    std::shared_ptr<const RuntimeValue> promoted;
    bool operator==(const GenericProperty& other) const {
        return key == other.key && value == other.value && header_spelling == other.header_spelling;
    }
};
struct FieldLayout {
    memory::String prefix, header;
    FieldLayout() = default;
    FieldLayout(std::string_view p, std::string_view h) : prefix(p), header(h) {}
};
struct ObjectLayout {
    memory::UnorderedMap<memory::String, FieldLayout, memory::StringHash, std::equal_to<>> fields;
    memory::String closing;
};
// Owned, immutable document evidence for opaque values whose byte representation
// depends on file-local mappings. Format-specific code validates and replays it.
struct OpaqueStreamProvenance {
    virtual ~OpaqueStreamProvenance() = default;
};
/// Retained recovery evidence for one native object; not a replacement native schema.
/// Document-local provenance may constrain which profile or identity context can re-export it.
struct GenericData : memory::Allocated {
    memory::String format;
    std::optional<memory::String> unknown_class_name;
    memory::Vector<GenericProperty> properties;
    memory::Vector<memory::String> schema, order;
    // Non-owning program-lifetime descriptor of the inferred placeholder base.
    const CClassInfo* unknown_base = nullptr;
    std::optional<ObjectLayout> layout;
    // Consumer-defined physical schema/dictionary identity for opaque bytes.
    std::optional<memory::String> opaque_context;
    // Opaque graph values may refer to document-local identities.
    bool graph_identity_context = false;
    std::shared_ptr<const OpaqueStreamProvenance> stream_provenance;
    // Immutable evidence from the graph or tree read; independent values stay above.
    std::shared_ptr<const CUnknownPropertySet> unknown_definitions;
    std::shared_ptr<const CUnknownClass> unknown_class;
};
struct Format;
} // namespace lo6rs::serialization
