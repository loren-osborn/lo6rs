/** @file
 * @brief Retained opaque value storage independent of diagnostics and metadata definitions.
 */
#pragma once
#include <lo6rs/memory.hpp>
#include <lo6rs/reflection/class_reference.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace lo6rs {
class CClassInfo;
class CProperty;
class CFallbackValue;
struct CUnknownPropertySet;
struct CUnknownClass;
} // namespace lo6rs
namespace lo6rs::serialization {
// A lossless token tree for an opaque value within a named-field format.
// Structural delimiters are represented explicitly; leaf spellings are kept
// verbatim rather than guessed to be a particular native type.
struct CGenericValue {
    enum class Kind { VALUE, FRAGMENT, QUOTED, OBJECT, SEQUENCE, GROUP };
    Kind m_kind = Kind::VALUE;
    memory::String m_spelling;
    memory::Vector<CGenericValue> m_children;
    bool operator==(const CGenericValue&) const = default;
    void renderInto(std::string& out) const {
        char open = 0, close = 0;
        switch (m_kind) {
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
        out += m_spelling;
        for (auto& child : m_children)
            child.renderInto(out);
        if (close)
            out += close;
    }
    std::string render() const {
        std::string out;
        renderInto(out);
        return out;
    }
};
struct CFieldHeader {
    std::string m_key;
    std::string m_spelling;
};
struct CGenericProperty {
    memory::String m_key;
    CGenericValue m_value;
    memory::String m_headerSpelling{};
    CGenericProperty() = default;
    CGenericProperty(std::string_view k, CGenericValue v, std::string_view header = {})
        : m_key(k), m_value(std::move(v)), m_headerSpelling(header) {}
    // Immutable typed interpretation of the current bytes, if promoted.
    std::shared_ptr<const CFallbackValue> m_pPromoted;
    // Supplemental storage for a known property whose native contract cannot
    // accept the encountered value. The descriptor has program lifetime.
    const CProperty* m_pOverrideNative = nullptr;
    bool m_bTypedBinary = false;
    bool operator==(const CGenericProperty& other) const {
        return m_key == other.m_key && m_value == other.m_value &&
               m_headerSpelling == other.m_headerSpelling &&
               m_pOverrideNative == other.m_pOverrideNative &&
               m_bTypedBinary == other.m_bTypedBinary &&
               (!m_bTypedBinary || m_pPromoted == other.m_pPromoted);
    }
};
struct CFieldLayout {
    memory::String m_prefix, m_header;
    CFieldLayout() = default;
    CFieldLayout(std::string_view p, std::string_view h) : m_prefix(p), m_header(h) {}
};
struct CObjectLayout {
    memory::UnorderedMap<memory::String, CFieldLayout, memory::CStringHash, std::equal_to<>>
        m_fields;
    memory::String m_closing;
};
// Owned, immutable document evidence for opaque values whose byte representation
// depends on file-local mappings. Format-specific code validates and replays it.
namespace binary_detail {
struct CRecoveryProvenance;
}
struct COpaqueStreamProvenance {
    virtual ~COpaqueStreamProvenance() = default;
    virtual const binary_detail::CRecoveryProvenance* binaryRecovery() const noexcept {
        return nullptr;
    }
};
/// Retained recovery evidence for one native object; not a replacement native schema.
/// Document-local provenance may constrain which profile or identity context can re-export it.
struct CGenericData : memory::CAllocated {
    // Keep the provider-dependent payload lifetime out of the empty CObject
    // destructor and copy path. The concrete storage is allocated only when
    // opaque data is attached.
    CGenericData() = default;
    CGenericData(const CGenericData&) = default;
    CGenericData(CGenericData&&) = default;
    CGenericData& operator=(const CGenericData&) = default;
    CGenericData& operator=(CGenericData&&) = default;
    virtual ~CGenericData() = default;
    [[nodiscard]] virtual std::unique_ptr<CGenericData> clone() const {
        return std::make_unique<CGenericData>(*this);
    }
    memory::String m_format;
    std::optional<memory::String> m_unknownClassName;
    memory::Vector<CGenericProperty> m_properties;
    memory::Vector<memory::String> m_schema, m_order;
    // Native bases retain an accessor; contextual definitions retain their owner.
    CClassReference m_unknownBase;
    std::optional<CObjectLayout> m_layout;
    // Consumer-defined physical schema/dictionary identity for opaque bytes.
    std::optional<memory::String> m_opaqueContext;
    // Opaque graph values may refer to document-local identities.
    bool m_bGraphIdentityContext = false;
    std::shared_ptr<const COpaqueStreamProvenance> m_pStreamProvenance;
    // Immutable evidence from the graph or tree read; independent values stay above.
    std::shared_ptr<const CUnknownPropertySet> m_pUnknownDefinitions;
    std::shared_ptr<const CUnknownClass> m_pUnknownClass;
};
struct CFormat;
} // namespace lo6rs::serialization
