/** @file
 * @brief Portable physical profile declarations and allowlisted component selection.
 */
#pragma once
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/binary/resource_mapping_validation.hpp>
#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/framed_values.hpp>
#include <lo6rs/stream/numeric.hpp>
#include <lo6rs/stream/variable_integers.hpp>
#include <lo6rs/stream/indented_fields.hpp>
#include <lo6rs/serialization.hpp>
#include <lo6rs/reflection/macros.hpp>
#include <functional>
#include <type_traits>

namespace lo6rs::serialization {
/// One named binding to a trusted, already configured physical component.
struct CPhysicalBinding final : CObject {
    std::string m_slot, m_component;
    CPhysicalBinding() = default;
    CPhysicalBinding(std::string slot, std::string component)
        : m_slot(std::move(slot)), m_component(std::move(component)) {}
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalBinding, CObject);
};
/// Versioned data declaration. Defaults select the unchanged native Text plan.
/// Component implementations and their configuration are supplied by the host.
struct CPhysicalProfile final : CObject {
    std::uint32_t m_version = 1;
    std::string m_base = "lo6rs.text.v1";
    std::uint32_t m_binaryRevision = 0; // Zero inherits the base revision.
    std::vector<CPhysicalBinding> m_bindings;
    std::vector<std::string> m_extraSections, m_sectionOrder;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalProfile, CObject);
};
inline const CClassInfo& CPhysicalBinding::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalBinding", "Physical Component Binding"},
            &CObject::staticClassInfo());
        cls_ptr->setFactory<CPhysicalBinding>();
        cls_ptr->addProperty({"slot", "Slot"}, &CPhysicalBinding::m_slot, string_type());
        cls_ptr->addProperty({"component", "Component"}, &CPhysicalBinding::m_component,
                             string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalProfile::staticClassInfo() {
    (void)CPhysicalBinding::staticClassInfo();
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalProfile", "Physical Profile"},
            &CObject::staticClassInfo());
        cls_ptr->setFactory<CPhysicalProfile>();
        cls_ptr->addProperty({"version", "Version"}, &CPhysicalProfile::m_version,
                             integer_type<std::uint32_t>());
        cls_ptr->addProperty({"base", "Base"}, &CPhysicalProfile::m_base, string_type());
        cls_ptr->addProperty({"binaryRevision", "Binary Revision"},
                             &CPhysicalProfile::m_binaryRevision, integer_type<std::uint32_t>());
        cls_ptr->addProperty({"bindings", "Bindings"}, &CPhysicalProfile::m_bindings,
                             sequence_type(object_type<CPhysicalBinding>()));
        cls_ptr->addProperty({"extraSections", "Extra Sections"},
                             &CPhysicalProfile::m_extraSections, sequence_type(string_type()));
        cls_ptr->addProperty({"sectionOrder", "Section Order"}, &CPhysicalProfile::m_sectionOrder,
                             sequence_type(string_type()));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}

/** Base of a profile-local component definition. A definition is data; the
 * host must explicitly support its exact reflected class before preparing it.
 * IDs use the same syntax as registry IDs and cannot shadow host components.
 */
struct CPhysicalComponentDefinition : CObject {
    std::string m_id;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalComponentDefinition, CObject);
};
/// Parameters of the existing checked fixed-width integer codec.
struct CPhysicalFixedIntegerDefinition final : CPhysicalComponentDefinition {
    std::uint32_t m_bytes = 4;
    StreamByteOrder m_order = StreamByteOrder::LITTLE_ENDIAN_ORDER;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalFixedIntegerDefinition, CPhysicalComponentDefinition);
};
/// Boolean spelling as two distinct unsigned patterns encoded by a named integer component.
struct CPhysicalBooleanDefinition final : CPhysicalComponentDefinition {
    std::string m_integer;
    std::uint32_t m_bytes = 1;
    std::uint64_t m_falseBits = 0, m_trueBits = 1;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalBooleanDefinition, CPhysicalComponentDefinition);
};
/// Base64 transformation around a named outer field component.
struct CPhysicalBase64FieldDefinition final : CPhysicalComponentDefinition {
    std::string m_outer;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalBase64FieldDefinition, CPhysicalComponentDefinition);
};
/// Integer encoding wrapped in a named field component.
struct CPhysicalFramedIntegerDefinition final : CPhysicalComponentDefinition {
    std::string m_integer, m_frame;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalFramedIntegerDefinition, CPhysicalComponentDefinition);
};
/// Checked 32-bit index/count encoding with independently selected byte order.
struct CPhysicalFixedIndexDefinition final : CPhysicalComponentDefinition {
    StreamByteOrder m_order = StreamByteOrder::LITTLE_ENDIAN_ORDER;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalFixedIndexDefinition, CPhysicalComponentDefinition);
};
/// An explicit decoded-byte to escape-code mapping (both 0–255).
struct CPhysicalEscapeMapping final : CObject {
    std::uint32_t m_decoded = 0, m_code = 0;
    CPhysicalEscapeMapping() = default;
    CPhysicalEscapeMapping(std::uint32_t decoded, std::uint32_t code)
        : m_decoded(decoded), m_code(code) {}
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalEscapeMapping, CObject);
};
/// Single-byte delimiters and escape mappings; -1 means absent opening/escape.
struct CPhysicalDelimitedFieldDefinition final : CPhysicalComponentDefinition {
    std::int32_t m_open = '"', m_escape = '\\';
    std::uint32_t m_close = '"';
    std::vector<CPhysicalEscapeMapping> m_mappings;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalDelimitedFieldDefinition, CPhysicalComponentDefinition);
};
/// Index encoding wrapped in a named field component.
struct CPhysicalFramedIndexDefinition final : CPhysicalComponentDefinition {
    std::string m_index, m_frame;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalFramedIndexDefinition, CPhysicalComponentDefinition);
};
/// Raw byte string framed by a named length codec.
struct CPhysicalLengthStringDefinition final : CPhysicalComponentDefinition {
    std::string m_length;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalLengthStringDefinition, CPhysicalComponentDefinition);
};
/// Physical byte extent framed by a named length codec.
struct CPhysicalLengthFieldDefinition final : CPhysicalComponentDefinition {
    std::string m_length;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalLengthFieldDefinition, CPhysicalComponentDefinition);
};
/// Logical element cardinality framed by a named count codec.
struct CPhysicalCountedCollectionDefinition final : CPhysicalComponentDefinition {
    std::string m_count;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalCountedCollectionDefinition,
                                   CPhysicalComponentDefinition);
};
/// Canonical variable-length integer with selected group significance.
struct CPhysicalBase128IntegerDefinition final : CPhysicalComponentDefinition {
    StreamByteOrder m_order = StreamByteOrder::LITTLE_ENDIAN_ORDER;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalBase128IntegerDefinition, CPhysicalComponentDefinition);
};
/// Canonical variable-length index with selected group significance.
struct CPhysicalBase128IndexDefinition final : CPhysicalComponentDefinition {
    StreamByteOrder m_order = StreamByteOrder::LITTLE_ENDIAN_ORDER;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalBase128IndexDefinition, CPhysicalComponentDefinition);
};
/// A numeric Unicode scalar encoded in the selected character encoding.
struct CPhysicalUnicodeScalarIndexDefinition final : CPhysicalComponentDefinition {
    StreamCharacterEncoding m_encoding = StreamCharacterEncoding::UTF8;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalUnicodeScalarIndexDefinition,
                                   CPhysicalComponentDefinition);
};
/// Strict UTF-8 semantic string with selected physical encoding and length unit.
struct CPhysicalUnicodeStringDefinition final : CPhysicalComponentDefinition {
    std::string m_length;
    StreamCharacterEncoding m_encoding = StreamCharacterEncoding::UTF8;
    StreamCharacterLengthUnit m_unit = StreamCharacterLengthUnit::BYTES;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalUnicodeStringDefinition, CPhysicalComponentDefinition);
};
/// Line enclosure with an exact one-to-sixteen-byte space/tab prefix.
struct CPhysicalIndentedFieldDefinition final : CPhysicalComponentDefinition {
    std::string m_indent = "  ";
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalIndentedFieldDefinition, CPhysicalComponentDefinition);
};
/// Raw string carried in a separately defined payload frame.
struct CPhysicalFramedStringDefinition final : CPhysicalComponentDefinition {
    std::string m_frame;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalFramedStringDefinition, CPhysicalComponentDefinition);
};
/// Select one of the supported native Text token vocabularies and indentation.
struct CPhysicalTextSyntaxDefinition final : CPhysicalComponentDefinition {
    bool m_bSwapEnclosures = false, m_bColonAssignment = false, m_bCommaSeparator = false;
    std::string m_indentation = "    ";
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalTextSyntaxDefinition, CPhysicalComponentDefinition);
};
/// One explicit external class version; names are serialized class identities.
struct CPhysicalClassVersion final : CObject {
    std::string m_name;
    std::uint32_t m_version = 0;
    CPhysicalClassVersion() = default;
    CPhysicalClassVersion(std::string name, std::uint32_t version)
        : m_name(std::move(name)), m_version(version) {}
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalClassVersion, CObject);
};
/// Structural Binary choices applied before individual component bindings.
struct CPhysicalBinaryLayoutDefinition final : CPhysicalComponentDefinition {
    std::string m_magic = "LO6B";
    std::vector<BinarySection> m_sections{BinarySection::STRINGS, BinarySection::CLASSES,
                                          BinarySection::OBJECTS};
    StringRepresentation m_strings = StringRepresentation::DICTIONARY;
    BinaryOffsetEncoding m_stringOffsets = BinaryOffsetEncoding::FIXED32;
    BinaryReferenceEncoding m_references = BinaryReferenceEncoding::NUMERIC;
    BinarySchemaSource m_schemas = BinarySchemaSource::EMBEDDED;
    BinaryFieldFraming m_framing = BinaryFieldFraming::LENGTH_PREFIXED;
    BinarySchemaEvolution m_evolution = BinarySchemaEvolution::COMPATIBLE;
    std::vector<CPhysicalClassVersion> m_classVersions;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalBinaryLayoutDefinition, CPhysicalComponentDefinition);
};
/// Immutable prepared structural choices, independent of component bindings.
struct CBinaryLayoutPolicy {
    std::string m_magic;
    memory::Vector<BinarySection> m_sections;
    StringRepresentation m_strings;
    BinaryOffsetEncoding m_stringOffsets;
    BinaryReferenceEncoding m_references;
    BinarySchemaSource m_schemas;
    BinaryFieldFraming m_framing;
    BinarySchemaEvolution m_evolution;
    memory::Map<std::string, std::uint32_t> m_classVersions;

    /// Apply only these choices; existing component and digest bindings are retained.
    void apply(CBinaryConfiguration& config) const {
        config.m_magic = m_magic;
        config.m_sections = m_sections;
        config.m_strings = m_strings;
        config.m_stringOffsets = m_stringOffsets;
        config.m_references = m_references;
        config.m_schemas = m_schemas;
        config.m_framing = m_framing;
        config.m_evolution = m_evolution;
        config.m_classVersions = m_classVersions;
    }
};
/// Indexed resource section using a trusted mapping provider and a digest component.
struct CPhysicalIndexedResourceDefinition final : CPhysicalComponentDefinition {
    std::string m_name, m_catalog, m_digest, m_source;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CPhysicalIndexedResourceDefinition,
                                   CPhysicalComponentDefinition);
};
/** Versioned envelope for profile-local definitions and ordinary named slots.
 * The legacy CPhysicalProfile schema and its wire representation are unchanged.
 * Serialize this envelope as a graph under an independently selected plan.
 */
struct CParameterizedPhysicalProfile final : CObject {
    std::uint32_t m_version = 1;
    CPhysicalProfile m_profile;
    std::vector<std::shared_ptr<CPhysicalComponentDefinition>> m_definitions;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CParameterizedPhysicalProfile, CObject);
};
inline const CClassInfo& CPhysicalComponentDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr =
            std::make_unique<CClassInfo>(CName{"lo6rs::serialization::CPhysicalComponentDefinition",
                                               "Physical Component Definition"},
                                         &CObject::staticClassInfo());
        cls_ptr->setFactory<CPhysicalComponentDefinition>();
        cls_ptr->addProperty({"id", "Identity"}, &CPhysicalComponentDefinition::m_id,
                             string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalFixedIntegerDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalFixedIntegerDefinition",
                  "Fixed Integer Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalFixedIntegerDefinition>();
        cls_ptr->addProperty({"bytes", "Physical Bytes"}, &CPhysicalFixedIntegerDefinition::m_bytes,
                             integer_type<std::uint32_t>());
        cls_ptr->addProperty(
            {"order", "Byte Order"}, &CPhysicalFixedIntegerDefinition::m_order,
            enum_type<StreamByteOrder>(
                {{StreamByteOrder::LITTLE_ENDIAN_ORDER, {"little", "Little Endian"}},
                 {StreamByteOrder::BIG_ENDIAN_ORDER, {"big", "Big Endian"}}}));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalBooleanDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalBooleanDefinition", "Boolean Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalBooleanDefinition>();
        cls_ptr->addProperty({"integer", "Integer Component"},
                             &CPhysicalBooleanDefinition::m_integer, string_type());
        cls_ptr->addProperty({"bytes", "Semantic Bytes"}, &CPhysicalBooleanDefinition::m_bytes,
                             integer_type<std::uint32_t>());
        cls_ptr->addProperty({"falseBits", "False Pattern"},
                             &CPhysicalBooleanDefinition::m_falseBits,
                             integer_type<std::uint64_t>());
        cls_ptr->addProperty({"trueBits", "True Pattern"}, &CPhysicalBooleanDefinition::m_trueBits,
                             integer_type<std::uint64_t>());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalBase64FieldDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalBase64FieldDefinition",
                  "Base64 Field Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalBase64FieldDefinition>();
        cls_ptr->addProperty({"outer", "Outer Field"}, &CPhysicalBase64FieldDefinition::m_outer,
                             string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalFramedIntegerDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalFramedIntegerDefinition",
                  "Framed Integer Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalFramedIntegerDefinition>();
        cls_ptr->addProperty({"integer", "Integer Codec"},
                             &CPhysicalFramedIntegerDefinition::m_integer, string_type());
        cls_ptr->addProperty({"frame", "Field Frame"}, &CPhysicalFramedIntegerDefinition::m_frame,
                             string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalFixedIndexDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalFixedIndexDefinition", "Fixed Index Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalFixedIndexDefinition>();
        cls_ptr->addProperty(
            {"order", "Byte Order"}, &CPhysicalFixedIndexDefinition::m_order,
            enum_type<StreamByteOrder>(
                {{StreamByteOrder::LITTLE_ENDIAN_ORDER, {"little", "Little Endian"}},
                 {StreamByteOrder::BIG_ENDIAN_ORDER, {"big", "Big Endian"}}}));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalEscapeMapping::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalEscapeMapping", "Escape Mapping"},
            &CObject::staticClassInfo());
        cls_ptr->setFactory<CPhysicalEscapeMapping>();
        cls_ptr->addProperty({"decoded", "Decoded Byte"}, &CPhysicalEscapeMapping::m_decoded,
                             integer_type<std::uint32_t>());
        cls_ptr->addProperty({"code", "Escape Code"}, &CPhysicalEscapeMapping::m_code,
                             integer_type<std::uint32_t>());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalDelimitedFieldDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalDelimitedFieldDefinition",
                  "Delimited Field Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalDelimitedFieldDefinition>();
        cls_ptr->addProperty({"open", "Opening Byte (-1 absent)"},
                             &CPhysicalDelimitedFieldDefinition::m_open,
                             integer_type<std::int32_t>());
        cls_ptr->addProperty({"close", "Closing Byte"}, &CPhysicalDelimitedFieldDefinition::m_close,
                             integer_type<std::uint32_t>());
        cls_ptr->addProperty({"escape", "Escape Byte (-1 absent)"},
                             &CPhysicalDelimitedFieldDefinition::m_escape,
                             integer_type<std::int32_t>());
        cls_ptr->addProperty({"mappings", "Escape Mappings"},
                             &CPhysicalDelimitedFieldDefinition::m_mappings,
                             sequence_type(object_type<CPhysicalEscapeMapping>()));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalFramedIndexDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalFramedIndexDefinition",
                  "Framed Index Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalFramedIndexDefinition>();
        cls_ptr->addProperty({"index", "Index Codec"}, &CPhysicalFramedIndexDefinition::m_index,
                             string_type());
        cls_ptr->addProperty({"frame", "Field Frame"}, &CPhysicalFramedIndexDefinition::m_frame,
                             string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalLengthStringDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalLengthStringDefinition",
                  "Length String Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalLengthStringDefinition>();
        cls_ptr->addProperty({"length", "Length Codec"}, &CPhysicalLengthStringDefinition::m_length,
                             string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalLengthFieldDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalLengthFieldDefinition",
                  "Length Field Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalLengthFieldDefinition>();
        cls_ptr->addProperty({"length", "Length Codec"}, &CPhysicalLengthFieldDefinition::m_length,
                             string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalCountedCollectionDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalCountedCollectionDefinition",
                  "Counted Collection Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalCountedCollectionDefinition>();
        cls_ptr->addProperty({"count", "Count Codec"},
                             &CPhysicalCountedCollectionDefinition::m_count, string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalIndexedResourceDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalIndexedResourceDefinition",
                  "Indexed Resource Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalIndexedResourceDefinition>();
        cls_ptr->addProperty({"name", "Section Name"}, &CPhysicalIndexedResourceDefinition::m_name,
                             string_type());
        cls_ptr->addProperty({"catalog", "Catalog"}, &CPhysicalIndexedResourceDefinition::m_catalog,
                             string_type());
        cls_ptr->addProperty({"digest", "Digest"}, &CPhysicalIndexedResourceDefinition::m_digest,
                             string_type());
        cls_ptr->addProperty({"source", "Mapping Source"},
                             &CPhysicalIndexedResourceDefinition::m_source, string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalBase128IntegerDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalBase128IntegerDefinition",
                  "Base-128 Integer Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalBase128IntegerDefinition>();
        cls_ptr->addProperty(
            {"order", "Order"}, &CPhysicalBase128IntegerDefinition::m_order,
            enum_type<StreamByteOrder>(
                {{StreamByteOrder::LITTLE_ENDIAN_ORDER, {"little", "Little Endian"}},
                 {StreamByteOrder::BIG_ENDIAN_ORDER, {"big", "Big Endian"}}}));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalBase128IndexDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalBase128IndexDefinition",
                  "Base-128 Index Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalBase128IndexDefinition>();
        cls_ptr->addProperty(
            {"order", "Order"}, &CPhysicalBase128IndexDefinition::m_order,
            enum_type<StreamByteOrder>(
                {{StreamByteOrder::LITTLE_ENDIAN_ORDER, {"little", "Little Endian"}},
                 {StreamByteOrder::BIG_ENDIAN_ORDER, {"big", "Big Endian"}}}));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalUnicodeScalarIndexDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalUnicodeScalarIndexDefinition",
                  "Unicode Scalar Index Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalUnicodeScalarIndexDefinition>();
        cls_ptr->addProperty({"encoding", "Encoding"},
                             &CPhysicalUnicodeScalarIndexDefinition::m_encoding,
                             enum_type<StreamCharacterEncoding>(
                                 {{StreamCharacterEncoding::UTF8, {"utf8", "UTF-8"}},
                                  {StreamCharacterEncoding::UTF16_LE, {"utf16le", "UTF-16 LE"}},
                                  {StreamCharacterEncoding::UTF16_BE, {"utf16be", "UTF-16 BE"}}}));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalUnicodeStringDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalUnicodeStringDefinition",
                  "Unicode String Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalUnicodeStringDefinition>();
        cls_ptr->addProperty({"length", "Length Codec"},
                             &CPhysicalUnicodeStringDefinition::m_length, string_type());
        cls_ptr->addProperty({"encoding", "Encoding"},
                             &CPhysicalUnicodeStringDefinition::m_encoding,
                             enum_type<StreamCharacterEncoding>(
                                 {{StreamCharacterEncoding::UTF8, {"utf8", "UTF-8"}},
                                  {StreamCharacterEncoding::UTF16_LE, {"utf16le", "UTF-16 LE"}},
                                  {StreamCharacterEncoding::UTF16_BE, {"utf16be", "UTF-16 BE"}}}));
        cls_ptr->addProperty(
            {"unit", "Length Unit"}, &CPhysicalUnicodeStringDefinition::m_unit,
            enum_type<StreamCharacterLengthUnit>(
                {{StreamCharacterLengthUnit::BYTES, {"bytes", "Bytes"}},
                 {StreamCharacterLengthUnit::CODE_UNITS, {"codeUnits", "Code Units"}},
                 {StreamCharacterLengthUnit::SCALAR_VALUES, {"scalarValues", "Scalar Values"}}}));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalIndentedFieldDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalIndentedFieldDefinition",
                  "Indented Field Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalIndentedFieldDefinition>();
        cls_ptr->addProperty({"indent", "Indentation"}, &CPhysicalIndentedFieldDefinition::m_indent,
                             string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalFramedStringDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalFramedStringDefinition",
                  "Framed String Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalFramedStringDefinition>();
        cls_ptr->addProperty({"frame", "Field Frame"}, &CPhysicalFramedStringDefinition::m_frame,
                             string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalTextSyntaxDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalTextSyntaxDefinition", "Text Syntax Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalTextSyntaxDefinition>();
        cls_ptr->addProperty({"swapEnclosures", "Swap Enclosures"},
                             &CPhysicalTextSyntaxDefinition::m_bSwapEnclosures, boolean_type());
        cls_ptr->addProperty({"colonAssignment", "Colon Assignment"},
                             &CPhysicalTextSyntaxDefinition::m_bColonAssignment, boolean_type());
        cls_ptr->addProperty({"commaSeparator", "Comma Separator"},
                             &CPhysicalTextSyntaxDefinition::m_bCommaSeparator, boolean_type());
        cls_ptr->addProperty({"indentation", "Indentation"},
                             &CPhysicalTextSyntaxDefinition::m_indentation, string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalClassVersion::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalClassVersion", "External Class Version"},
            &CObject::staticClassInfo());
        cls_ptr->setFactory<CPhysicalClassVersion>();
        cls_ptr->addProperty({"name", "Class Name"}, &CPhysicalClassVersion::m_name, string_type());
        cls_ptr->addProperty({"version", "Version"}, &CPhysicalClassVersion::m_version,
                             integer_type<std::uint32_t>());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalBinaryLayoutDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalBinaryLayoutDefinition",
                  "Binary Layout Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalBinaryLayoutDefinition>();
        cls_ptr->addProperty({"magic", "Magic"}, &CPhysicalBinaryLayoutDefinition::m_magic,
                             string_type());
        cls_ptr->addProperty({"sections", "Sections"}, &CPhysicalBinaryLayoutDefinition::m_sections,
                             sequence_type(enum_type<BinarySection>(
                                 {{BinarySection::STRINGS, {"strings", "Strings"}},
                                  {BinarySection::CLASSES, {"classes", "Classes"}},
                                  {BinarySection::OBJECTS, {"objects", "Objects"}}})));
        cls_ptr->addProperty(
            {"strings", "String Representation"}, &CPhysicalBinaryLayoutDefinition::m_strings,
            enum_type<StringRepresentation>(
                {{StringRepresentation::LENGTH32, {"length32", "Length 32"}},
                 {StringRepresentation::LENGTH_VARUINT, {"lengthVaruint", "Variable Length"}},
                 {StringRepresentation::TERMINATED, {"terminated", "Terminated"}},
                 {StringRepresentation::DICTIONARY, {"dictionary", "Dictionary"}}}));
        cls_ptr->addProperty({"stringOffsets", "String Offsets"},
                             &CPhysicalBinaryLayoutDefinition::m_stringOffsets,
                             enum_type<BinaryOffsetEncoding>(
                                 {{BinaryOffsetEncoding::FIXED32, {"fixed32", "Fixed 32"}},
                                  {BinaryOffsetEncoding::FIXED64, {"fixed64", "Fixed 64"}}}));
        cls_ptr->addProperty(
            {"references", "Reference Encoding"}, &CPhysicalBinaryLayoutDefinition::m_references,
            enum_type<BinaryReferenceEncoding>(
                {{BinaryReferenceEncoding::LEGACY_STRING, {"legacyString", "Legacy String"}},
                 {BinaryReferenceEncoding::NUMERIC, {"numeric", "Numeric"}}}));
        cls_ptr->addProperty({"schemas", "Schema Source"},
                             &CPhysicalBinaryLayoutDefinition::m_schemas,
                             enum_type<BinarySchemaSource>(
                                 {{BinarySchemaSource::EXTERNAL, {"external", "External"}},
                                  {BinarySchemaSource::VERSIONED_EXTERNAL,
                                   {"versionedExternal", "Versioned External"}},
                                  {BinarySchemaSource::EMBEDDED, {"embedded", "Embedded"}}}));
        cls_ptr->addProperty(
            {"framing", "Field Framing"}, &CPhysicalBinaryLayoutDefinition::m_framing,
            enum_type<BinaryFieldFraming>(
                {{BinaryFieldFraming::POSITIONAL, {"positional", "Positional"}},
                 {BinaryFieldFraming::LENGTH_PREFIXED, {"lengthPrefixed", "Length Prefixed"}}}));
        cls_ptr->addProperty(
            {"evolution", "Schema Evolution"}, &CPhysicalBinaryLayoutDefinition::m_evolution,
            enum_type<BinarySchemaEvolution>(
                {{BinarySchemaEvolution::EXACT, {"exact", "Exact"}},
                 {BinarySchemaEvolution::COMPATIBLE, {"compatible", "Compatible"}}}));
        cls_ptr->addProperty({"classVersions", "External Class Versions"},
                             &CPhysicalBinaryLayoutDefinition::m_classVersions,
                             sequence_type(object_type<CPhysicalClassVersion>()));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CParameterizedPhysicalProfile::staticClassInfo() {
    (void)CPhysicalProfile::staticClassInfo();
    (void)CPhysicalFixedIntegerDefinition::staticClassInfo();
    (void)CPhysicalBooleanDefinition::staticClassInfo();
    (void)CPhysicalBase64FieldDefinition::staticClassInfo();
    (void)CPhysicalFramedIntegerDefinition::staticClassInfo();
    (void)CPhysicalFixedIndexDefinition::staticClassInfo();
    (void)CPhysicalEscapeMapping::staticClassInfo();
    (void)CPhysicalDelimitedFieldDefinition::staticClassInfo();
    (void)CPhysicalFramedIndexDefinition::staticClassInfo();
    (void)CPhysicalLengthStringDefinition::staticClassInfo();
    (void)CPhysicalLengthFieldDefinition::staticClassInfo();
    (void)CPhysicalCountedCollectionDefinition::staticClassInfo();
    (void)CPhysicalIndexedResourceDefinition::staticClassInfo();
    (void)CPhysicalBase128IntegerDefinition::staticClassInfo();
    (void)CPhysicalBase128IndexDefinition::staticClassInfo();
    (void)CPhysicalUnicodeScalarIndexDefinition::staticClassInfo();
    (void)CPhysicalUnicodeStringDefinition::staticClassInfo();
    (void)CPhysicalIndentedFieldDefinition::staticClassInfo();
    (void)CPhysicalFramedStringDefinition::staticClassInfo();
    (void)CPhysicalTextSyntaxDefinition::staticClassInfo();
    (void)CPhysicalClassVersion::staticClassInfo();
    (void)CPhysicalBinaryLayoutDefinition::staticClassInfo();
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CParameterizedPhysicalProfile",
                  "Parameterized Physical Profile"},
            &CObject::staticClassInfo());
        cls_ptr->setFactory<CParameterizedPhysicalProfile>();
        cls_ptr->addProperty({"version", "Version"}, &CParameterizedPhysicalProfile::m_version,
                             integer_type<std::uint32_t>());
        cls_ptr->addProperty({"profile", "Profile"}, &CParameterizedPhysicalProfile::m_profile,
                             object_type<CPhysicalProfile>());
        cls_ptr->addProperty({"definitions", "Component Definitions"},
                             &CParameterizedPhysicalProfile::m_definitions,
                             sequence_type(shared_object_type<CPhysicalComponentDefinition>()));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}

/// Host-owned registry of immutable component configurations. IDs identify
/// an exact component contract, not a C++ type name or executable from a file.
/// A registry may grow but never replace an existing identity.
class CPhysicalComponentRegistry {
    using Component = std::variant<
        std::shared_ptr<const CStreamStringCodec>, std::shared_ptr<const CStreamIntegerCodec>,
        std::shared_ptr<const CStreamIndexCodec>, std::shared_ptr<const CStreamFieldCodec>,
        std::shared_ptr<const CStreamCollectionCodec>,
        std::shared_ptr<const CStreamGraphEnvelopeCodec>,
        std::shared_ptr<const CStreamBinaryHeaderCodec>,
        std::shared_ptr<const CStreamSectionComponent>, std::shared_ptr<const CStreamDigest>,
        std::shared_ptr<const CExternalStringDictionaryProvider>,
        std::shared_ptr<const CExternalClassDictionaryProvider>,
        std::shared_ptr<const ResourceMappingProvider>, std::shared_ptr<const CTextSyntax>,
        std::shared_ptr<const CBinaryLayoutPolicy>, std::shared_ptr<const CStreamBooleanCodec>>;
    memory::Map<std::string, Component> m_components;

public:
    /** Read-only, callback-scoped view of the dependencies declared by a
     * definition. Factories must not retain this view or the declaration.
     */
    class CDefinitionDependencies {
        friend class CPhysicalComponentRegistry;
        const CPhysicalComponentRegistry& m_registry;
        const std::vector<std::string>& m_ids;
        const CContext& m_limits;
        CDefinitionDependencies(const CPhysicalComponentRegistry& registry,
                                const std::vector<std::string>& ids, const CContext& limits)
            : m_registry(registry), m_ids(ids), m_limits(limits) {}

    public:
        CDefinitionDependencies(const CDefinitionDependencies&) = delete;
        CDefinitionDependencies& operator=(const CDefinitionDependencies&) = delete;
        /// Preparation limits for parameters not expressed as dependencies.
        std::size_t maxString() const noexcept {
            return m_limits.m_maxString;
        }
        std::size_t maxCollection() const noexcept {
            return m_limits.m_maxCollection;
        }
        /// Resolve an explicitly declared dependency in the required family.
        template <class Interface> std::shared_ptr<const Interface> get(std::string_view id) const {
            if (std::find(m_ids.begin(), m_ids.end(), id) == m_ids.end())
                throw CError("undeclared physical component dependency: " + std::string(id));
            return m_registry.resolve<Interface>(id);
        }
    };

private:
    struct CDefinitionFactory {
        std::function<std::vector<std::string>(const CPhysicalComponentDefinition&)> m_dependencies;
        std::function<Component(const CPhysicalComponentDefinition&,
                                const CDefinitionDependencies&)>
            m_construct;
    };
    memory::Map<const CClassInfo*, CDefinitionFactory> m_definitionFactories;

    static void validateId(std::string_view id) {
        if (id.empty() || !std::all_of(id.begin(), id.end(), [](char ch) {
                return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                       (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == '_';
            }))
            throw CError("invalid physical component identity");
    }
    template <class Interface>
    void insert(std::string id, std::shared_ptr<const Interface> component_ptr) {
        validateId(id);
        if (!component_ptr ||
            !m_components.emplace(std::move(id), Component(std::move(component_ptr))).second)
            throw CError("null or duplicate physical component");
    }
    template <class Interface> std::shared_ptr<const Interface> resolve(std::string_view id) const {
        auto found = m_components.find(std::string(id));
        if (found == m_components.end())
            throw CError("unknown physical component: " + std::string(id));
        auto result_ptr = std::get_if<std::shared_ptr<const Interface>>(&found->second);
        if (!result_ptr)
            throw CError("wrong physical component family: " + std::string(id));
        return *result_ptr;
    }
    static CDocumentConfiguration base(std::string_view name) {
        if (name == "lo6rs.text.v1")
            return CDocumentConfiguration::text();
        if (name == "lo6rs.wire.v1")
            return CDocumentConfiguration::wire();
        if (name == "lo6rs.binary.v1")
            return CDocumentConfiguration::binary();
        if (name == "lo6rs.binary.v2")
            return CDocumentConfiguration::selfDescribingBinary();
        if (name == "lo6rs.packed.v1")
            return CDocumentConfiguration::packed();
        if (name == "lo6rs.external.v1") {
            auto configuration = CBinaryConfiguration::packed();
            configuration.m_magic = "LO6B";
            configuration.m_revision = 2;
            return {std::move(configuration)};
        }
        throw CError("unknown physical profile base: " + std::string(name));
    }
    static void checkRecord(const CObject& record) {
        if (record.genericData() || !record.dynamicProperties().empty())
            throw CError("physical profile records cannot contain supplemental fields");
    }
    // Both executable profile families use the same string and integer layer.
    bool bindValue(CStreamValueConfiguration& values, const CPhysicalBinding& binding) const {
        const auto& slot = binding.m_slot;
        if (slot == "integer") {
            values.m_pIntegers = resolve<CStreamIntegerCodec>(binding.m_component);
        } else if (slot == "floating.bits") {
            values.m_pFloatingBits = resolve<CStreamIntegerCodec>(binding.m_component);
        } else if (slot == "boolean") {
            values.m_pBooleans = resolve<CStreamBooleanCodec>(binding.m_component);
        } else if (slot == "string") {
            values.m_pStrings = resolve<CStreamStringCodec>(binding.m_component);
        } else {
            constexpr std::array<std::string_view, 5> roles{
                "string.value", "string.class", "string.schema", "string.enum", "string.resource"};
            const auto found = std::find(roles.begin(), roles.end(), slot);
            if (found == roles.end())
                return false;
            values.bindString(static_cast<StreamStringRole>(found - roles.begin()),
                              resolve<CStreamStringCodec>(binding.m_component));
        }
        return true;
    }
    void bindStream(CStreamConfiguration& config, const CPhysicalBinding& binding) const {
        if (bindValue(config.m_values, binding))
            return;
        if (binding.m_slot == "collection")
            config.m_pCollections = resolve<CStreamCollectionCodec>(binding.m_component);
        else if (binding.m_slot == "graph")
            config.m_pGraphEnvelope = resolve<CStreamGraphEnvelopeCodec>(binding.m_component);
        else if (binding.m_slot == "text.syntax")
            config.m_textSyntax = *resolve<CTextSyntax>(binding.m_component);
        else
            throw CError("unsupported stream binding: " + binding.m_slot);
    }
    void bindBinary(CBinaryConfiguration& config, const CPhysicalBinding& binding) const {
        // Make an explicit value configuration only if a value slot is set.
        // A default declaration must retain the original revision-1 plan.
        if (binding.m_slot == "integer" || binding.m_slot == "floating.bits" ||
            binding.m_slot == "boolean" || binding.m_slot == "string" ||
            binding.m_slot.starts_with("string.")) {
            if (!config.m_valueComponents) {
                auto values = binary_detail::value_configuration(config);
                // All four built-in base profiles inherit the default string
                // for every role. Preserve that relationship on replacement.
                values.m_roles.fill(nullptr);
                config.m_valueComponents = std::move(values);
            }
            if (bindValue(*config.m_valueComponents, binding))
                return;
        }
        if (binding.m_slot == "index")
            config.m_pIndexComponent = resolve<CStreamIndexCodec>(binding.m_component);
        else if (binding.m_slot == "count")
            config.m_pCountComponent = resolve<CStreamIndexCodec>(binding.m_component);
        else if (binding.m_slot == "field")
            config.m_pFieldComponent = resolve<CStreamFieldCodec>(binding.m_component);
        else if (binding.m_slot == "collection")
            config.m_pCollectionComponent = resolve<CStreamCollectionCodec>(binding.m_component);
        else if (binding.m_slot == "graph")
            config.m_pGraphEnvelope = resolve<CStreamGraphEnvelopeCodec>(binding.m_component);
        else if (binding.m_slot == "header")
            config.m_pHeaderComponent = resolve<CStreamBinaryHeaderCodec>(binding.m_component);
        else if (binding.m_slot == "dictionary.string.entry")
            config.m_pStringEntryComponent = resolve<CStreamStringCodec>(binding.m_component);
        else if (binding.m_slot == "dictionary.string.count")
            config.m_pStringCountComponent = resolve<CStreamIndexCodec>(binding.m_component);
        else if (binding.m_slot == "dictionary.class.string")
            config.m_pClassStringComponent = resolve<CStreamStringCodec>(binding.m_component);
        else if (binding.m_slot == "dictionary.class.index")
            config.m_pClassIndexComponent = resolve<CStreamIndexCodec>(binding.m_component);
        else if (binding.m_slot == "dictionary.string.source") {
            auto source_ptr = resolve<CExternalStringDictionaryProvider>(binding.m_component);
            if (!*source_ptr)
                throw CError("empty external string dictionary provider");
            config.m_externalStrings = [source_ptr](const CContext& c) { return (*source_ptr)(c); };
        } else if (binding.m_slot == "dictionary.class.source") {
            auto source_ptr = resolve<CExternalClassDictionaryProvider>(binding.m_component);
            if (!*source_ptr)
                throw CError("empty external class dictionary provider");
            config.m_externalClasses = [source_ptr](const CContext& c) { return (*source_ptr)(c); };
        } else if (binding.m_slot == "dictionary.string.digest")
            config.m_pStringDictionaryDigest = resolve<CStreamDigest>(binding.m_component);
        else if (binding.m_slot == "schema.digest.dictionary")
            config.m_pClassDictionaryDigest = resolve<CStreamDigest>(binding.m_component);
        else if (binding.m_slot == "schema.digest.dynamic")
            config.m_pDynamicVocabularyDigest = resolve<CStreamDigest>(binding.m_component);
        else if (binding.m_slot == "schema.digest.class") {
            config.m_pClassDescriptionDigest = resolve<CStreamDigest>(binding.m_component);
            if (config.m_schemas != BinarySchemaSource::EMBEDDED &&
                std::find(config.m_sections.begin(), config.m_sections.end(),
                          BinarySection::CLASSES) == config.m_sections.end())
                config.m_sections.insert(config.m_sections.begin(), BinarySection::CLASSES);
        } else
            throw CError("unsupported binary binding: " + binding.m_slot);
    }

public:
    /** Register a trusted factory for an exact native reflected definition class.
     * The first callback lists all named dependencies. The second constructs
     * an immutable component using only those dependencies. Both must be pure
     * with respect to registry/declaration state; do not retain callback inputs.
     * Register custom native classes before decoding their declarations.
     * Registration never replaces a previously allowed class.
     */
    template <class Definition, class Interface>
    void addDefinitionFactory(
        std::function<std::vector<std::string>(const Definition&)> dependencies,
        std::function<std::shared_ptr<const Interface>(const Definition&,
                                                       const CDefinitionDependencies&)>
            construct) {
        static_assert(std::is_base_of_v<CPhysicalComponentDefinition, Definition>);
        if (!dependencies || !construct)
            throw CError("null physical component definition factory");
        CDefinitionFactory factory{
            [dependencies =
                 std::move(dependencies)](const CPhysicalComponentDefinition& definition) {
                return dependencies(static_cast<const Definition&>(definition));
            },
            [construct =
                 std::move(construct)](const CPhysicalComponentDefinition& definition,
                                       const CDefinitionDependencies& available) -> Component {
                auto component_ptr =
                    construct(static_cast<const Definition&>(definition), available);
                if (!component_ptr)
                    throw CError("null physical component from definition factory");
                return Component(std::move(component_ptr));
            }};
        if (!m_definitionFactories.emplace(&Definition::staticClassInfo(), std::move(factory))
                 .second)
            throw CError("duplicate physical component definition factory");
    }

    CPhysicalComponentRegistry() {
        addDefinitionFactory<CPhysicalFixedIntegerDefinition, CStreamIntegerCodec>(
            [](const CPhysicalFixedIntegerDefinition&) { return std::vector<std::string>{}; },
            [](const CPhysicalFixedIntegerDefinition& definition, const CDefinitionDependencies&) {
                return fixed_width_integer(definition.m_bytes, definition.m_order);
            });
        addDefinitionFactory<CPhysicalBooleanDefinition, CStreamBooleanCodec>(
            [](const CPhysicalBooleanDefinition& definition) {
                return std::vector<std::string>{definition.m_integer};
            },
            [](const CPhysicalBooleanDefinition& definition,
               const CDefinitionDependencies& available) {
                return integer_boolean(available.get<CStreamIntegerCodec>(definition.m_integer),
                                       definition.m_bytes, definition.m_falseBits,
                                       definition.m_trueBits);
            });
        addDefinitionFactory<CPhysicalBase64FieldDefinition, CStreamFieldCodec>(
            [](const CPhysicalBase64FieldDefinition& definition) {
                return std::vector<std::string>{definition.m_outer};
            },
            [](const CPhysicalBase64FieldDefinition& definition,
               const CDefinitionDependencies& available) {
                return base64_field(available.get<CStreamFieldCodec>(definition.m_outer));
            });
        addDefinitionFactory<CPhysicalFramedIntegerDefinition, CStreamIntegerCodec>(
            [](const CPhysicalFramedIntegerDefinition& definition) {
                return std::vector<std::string>{definition.m_integer, definition.m_frame};
            },
            [](const CPhysicalFramedIntegerDefinition& definition,
               const CDefinitionDependencies& available) {
                return framed_integer(available.get<CStreamIntegerCodec>(definition.m_integer),
                                      available.get<CStreamFieldCodec>(definition.m_frame));
            });
        addDefinitionFactory<CPhysicalFixedIndexDefinition, CStreamIndexCodec>(
            [](const CPhysicalFixedIndexDefinition&) { return std::vector<std::string>{}; },
            [](const CPhysicalFixedIndexDefinition& definition, const CDefinitionDependencies&) {
                switch (definition.m_order) {
                case StreamByteOrder::LITTLE_ENDIAN_ORDER:
                    return little_endian_index32();
                case StreamByteOrder::BIG_ENDIAN_ORDER:
                    return network_index32();
                }
                throw CError("invalid physical index byte order");
            });
        addDefinitionFactory<CPhysicalDelimitedFieldDefinition, CStreamFieldCodec>(
            [](const CPhysicalDelimitedFieldDefinition&) { return std::vector<std::string>{}; },
            [](const CPhysicalDelimitedFieldDefinition& definition,
               const CDefinitionDependencies&) {
                auto byte = [](std::uint32_t value) {
                    if (value > 255)
                        throw CError("invalid physical delimiter or mapping byte");
                    return static_cast<char>(static_cast<unsigned char>(value));
                };
                auto optional_byte = [&](std::int32_t value) -> std::optional<char> {
                    if (value == -1)
                        return std::nullopt;
                    if (value < 0)
                        throw CError("invalid optional physical delimiter byte");
                    return byte(static_cast<std::uint32_t>(value));
                };
                if (definition.m_mappings.size() > 256)
                    throw CError("too many physical escape mappings");
                CFieldDelimiterOptions options{optional_byte(definition.m_open),
                                               byte(definition.m_close),
                                               optional_byte(definition.m_escape),
                                               {}};
                for (const auto& mapping : definition.m_mappings) {
                    checkRecord(mapping);
                    options.m_mappings.push_back({byte(mapping.m_decoded), byte(mapping.m_code)});
                }
                return delimited_field(options);
            });
        addDefinitionFactory<CPhysicalFramedIndexDefinition, CStreamIndexCodec>(
            [](const CPhysicalFramedIndexDefinition& definition) {
                return std::vector<std::string>{definition.m_index, definition.m_frame};
            },
            [](const CPhysicalFramedIndexDefinition& definition,
               const CDefinitionDependencies& available) {
                return framed_index(available.get<CStreamIndexCodec>(definition.m_index),
                                    available.get<CStreamFieldCodec>(definition.m_frame));
            });
        addDefinitionFactory<CPhysicalLengthStringDefinition, CStreamStringCodec>(
            [](const CPhysicalLengthStringDefinition& definition) {
                return std::vector<std::string>{definition.m_length};
            },
            [](const CPhysicalLengthStringDefinition& definition,
               const CDefinitionDependencies& available) {
                return length_prefixed_string(
                    available.get<CStreamIndexCodec>(definition.m_length));
            });
        addDefinitionFactory<CPhysicalLengthFieldDefinition, CStreamFieldCodec>(
            [](const CPhysicalLengthFieldDefinition& definition) {
                return std::vector<std::string>{definition.m_length};
            },
            [](const CPhysicalLengthFieldDefinition& definition,
               const CDefinitionDependencies& available) {
                return length_framed_field(available.get<CStreamIndexCodec>(definition.m_length));
            });
        addDefinitionFactory<CPhysicalCountedCollectionDefinition, CStreamCollectionCodec>(
            [](const CPhysicalCountedCollectionDefinition& definition) {
                return std::vector<std::string>{definition.m_count};
            },
            [](const CPhysicalCountedCollectionDefinition& definition,
               const CDefinitionDependencies& available) {
                return counted_collection(available.get<CStreamIndexCodec>(definition.m_count));
            });
        addDefinitionFactory<CPhysicalBase128IntegerDefinition, CStreamIntegerCodec>(
            [](const CPhysicalBase128IntegerDefinition&) { return std::vector<std::string>{}; },
            [](const CPhysicalBase128IntegerDefinition& definition,
               const CDefinitionDependencies&) { return base128_integer(definition.m_order); });
        addDefinitionFactory<CPhysicalBase128IndexDefinition, CStreamIndexCodec>(
            [](const CPhysicalBase128IndexDefinition&) { return std::vector<std::string>{}; },
            [](const CPhysicalBase128IndexDefinition& definition, const CDefinitionDependencies&) {
                return base128_index(definition.m_order);
            });
        addDefinitionFactory<CPhysicalUnicodeScalarIndexDefinition, CStreamIndexCodec>(
            [](const CPhysicalUnicodeScalarIndexDefinition&) { return std::vector<std::string>{}; },
            [](const CPhysicalUnicodeScalarIndexDefinition& definition,
               const CDefinitionDependencies&) {
                return unicode_scalar_index(definition.m_encoding);
            });
        addDefinitionFactory<CPhysicalUnicodeStringDefinition, CStreamStringCodec>(
            [](const CPhysicalUnicodeStringDefinition& definition) {
                return std::vector<std::string>{definition.m_length};
            },
            [](const CPhysicalUnicodeStringDefinition& definition,
               const CDefinitionDependencies& available) {
                return unicode_length_string(available.get<CStreamIndexCodec>(definition.m_length),
                                             definition.m_encoding, definition.m_unit);
            });
        addDefinitionFactory<CPhysicalIndentedFieldDefinition, CStreamFieldCodec>(
            [](const CPhysicalIndentedFieldDefinition&) { return std::vector<std::string>{}; },
            [](const CPhysicalIndentedFieldDefinition& definition, const CDefinitionDependencies&) {
                return indented_field(definition.m_indent);
            });
        addDefinitionFactory<CPhysicalFramedStringDefinition, CStreamStringCodec>(
            [](const CPhysicalFramedStringDefinition& definition) {
                return std::vector<std::string>{definition.m_frame};
            },
            [](const CPhysicalFramedStringDefinition& definition,
               const CDefinitionDependencies& available) {
                return framed_string(available.get<CStreamFieldCodec>(definition.m_frame));
            });
        addDefinitionFactory<CPhysicalTextSyntaxDefinition, CTextSyntax>(
            [](const CPhysicalTextSyntaxDefinition&) { return std::vector<std::string>{}; },
            [](const CPhysicalTextSyntaxDefinition& definition,
               const CDefinitionDependencies& available) {
                if (definition.m_indentation.size() > available.maxString())
                    throw CError("physical Text indentation limit exceeded");
                auto syntax_ptr = std::make_shared<CTextSyntax>();
                if (definition.m_bSwapEnclosures) {
                    std::swap(syntax_ptr->m_objectOpen, syntax_ptr->m_collectionOpen);
                    std::swap(syntax_ptr->m_objectClose, syntax_ptr->m_collectionClose);
                }
                syntax_ptr->m_assignment = definition.m_bColonAssignment ? ':' : '=';
                syntax_ptr->m_separator = definition.m_bCommaSeparator ? ',' : ';';
                syntax_ptr->m_indentation = definition.m_indentation;
                syntax_ptr->validate();
                return syntax_ptr;
            });
        addDefinitionFactory<CPhysicalBinaryLayoutDefinition, CBinaryLayoutPolicy>(
            [](const CPhysicalBinaryLayoutDefinition&) { return std::vector<std::string>{}; },
            [](const CPhysicalBinaryLayoutDefinition& definition,
               const CDefinitionDependencies& available) {
                if (definition.m_magic.size() > available.maxString() ||
                    definition.m_sections.size() > 3 ||
                    definition.m_sections.size() > available.maxCollection() ||
                    definition.m_classVersions.size() > available.maxCollection())
                    throw CError("physical Binary layout limit exceeded");
                auto layout_ptr = std::make_shared<CBinaryLayoutPolicy>(CBinaryLayoutPolicy{
                    definition.m_magic,
                    {definition.m_sections.begin(), definition.m_sections.end()},
                    definition.m_strings,
                    definition.m_stringOffsets,
                    definition.m_references,
                    definition.m_schemas,
                    definition.m_framing,
                    definition.m_evolution,
                    {}});
                for (const auto& entry : definition.m_classVersions) {
                    checkRecord(entry);
                    if (entry.m_name.empty() || entry.m_name.size() > available.maxString() ||
                        !layout_ptr->m_classVersions.emplace(entry.m_name, entry.m_version).second)
                        throw CError("invalid or duplicate physical class version name");
                }
                return layout_ptr;
            });
        addDefinitionFactory<CPhysicalIndexedResourceDefinition, CStreamSectionComponent>(
            [](const CPhysicalIndexedResourceDefinition& definition) {
                return std::vector<std::string>{definition.m_digest, definition.m_source};
            },
            [](const CPhysicalIndexedResourceDefinition& definition,
               const CDefinitionDependencies& available) {
                return indexed_resource_mapping_section(
                    definition.m_name, definition.m_catalog,
                    available.get<CStreamDigest>(definition.m_digest),
                    *available.get<ResourceMappingProvider>(definition.m_source));
            });
        insert("lo6rs.string.quoted.v1", quoted_string());
        insert("lo6rs.string.terminated.v1", terminated_string());
        insert("lo6rs.string.dictionary.v1", dictionary_string());
        insert("lo6rs.string.length32.v1", length_prefixed_string(little_endian_index32()));
        insert("lo6rs.string.length-varuint.v1", length_prefixed_string(varuint_index()));
        insert("lo6rs.string.hex-quoted.v1", hex_text_string(quoted_string()));
        insert("lo6rs.integer.decimal.v1", decimal_integer());
        insert("lo6rs.integer.delimited-decimal.v1", delimited_decimal_integer());
        insert("lo6rs.integer.fixed-le.v1", little_endian_integer());
        insert("lo6rs.integer.zigzag.v1", zigzag_integer());
        insert<CStreamIndexCodec>("lo6rs.index.fixed32.v1", little_endian_index32());
        insert<CStreamIndexCodec>("lo6rs.index.varuint.v1", varuint_index());
        insert<CStreamIndexCodec>("lo6rs.index.network32.v1", network_index32());
        insert<CStreamIndexCodec>("lo6rs.index.decimal.v1", decimal_index());
        insert("lo6rs.field.positional.v1", positional_field());
        insert("lo6rs.field.length32.v1", length_framed_field(little_endian_index32()));
        insert("lo6rs.field.length-varuint.v1", length_framed_field(varuint_index()));
        insert("lo6rs.field.quoted.v1", quoted_field());
        const auto base64_ptr = base64_field(quoted_field());
        insert("lo6rs.field.base64-quoted.v1", base64_ptr);
        insert("lo6rs.integer.base64-le.v1", framed_integer(little_endian_integer(), base64_ptr));
        insert("lo6rs.string.base64-quoted.v1", framed_string(base64_ptr));
        insert("lo6rs.collection.counted32.v1", counted_collection(little_endian_index32()));
        insert("lo6rs.collection.counted-varuint.v1", counted_collection(varuint_index()));
        insert("lo6rs.collection.text.v1", text_collection());
        insert("lo6rs.collection.compact-text.v1", text_collection(TextCollectionLayout::COMPACT));
        insert("lo6rs.graph.table.v1", table_graph_envelope());
        insert("lo6rs.graph.framed-varuint.v1",
               framed_graph_envelope(varuint_index(), length_framed_field(varuint_index())));
        insert("lo6rs.header.binary.v1", default_binary_header());
        insert("lo6rs.crc32-iso-hdlc.v1", crc32_digest());
    }
    /// Register an application-owned component under its own stable namespace.
    template <class Interface>
    void addComponent(std::string id, std::shared_ptr<const Interface> component_ptr) {
        if (id.starts_with("lo6rs."))
            throw CError("reserved physical component namespace");
        insert(std::move(id), std::move(component_ptr));
    }
    /// Resolve the declaration, then reuse the existing executable compiler.
    /// No mutable registry state is retained by the returned format.
    CCompiledDocumentFormat compile(const CPhysicalProfile& profile,
                                    const CContext& limits = {}) const {
        checkRecord(profile);
        if (profile.m_version != 1)
            throw CError("unsupported physical profile declaration version");
        auto check_string = [&](std::string_view value) {
            if (value.size() > limits.m_maxString)
                throw CError("physical profile string limit exceeded");
        };
        for (auto size : {profile.m_bindings.size(), profile.m_extraSections.size(),
                          profile.m_sectionOrder.size()})
            if (size > limits.m_maxCollection)
                throw CError("physical profile collection limit exceeded");
        check_string(profile.m_base);
        auto config = base(profile.m_base);
        auto* binary_ptr = std::get_if<CBinaryConfiguration>(&config.m_profile);
        memory::UnorderedSet<std::string> seen;
        for (const auto& binding : profile.m_bindings) {
            checkRecord(binding);
            check_string(binding.m_slot);
            check_string(binding.m_component);
            if (!seen.insert(binding.m_slot).second)
                throw CError("duplicate physical profile binding: " + binding.m_slot);
            if (binding.m_slot == "binary.layout") {
                if (!binary_ptr)
                    throw CError("Binary layout requires a Binary base");
                resolve<CBinaryLayoutPolicy>(binding.m_component)->apply(*binary_ptr);
            }
        }
        if (profile.m_binaryRevision || !profile.m_extraSections.empty() ||
            !profile.m_sectionOrder.empty()) {
            if (!binary_ptr || binary_ptr->m_magic.empty())
                throw CError("section settings require sectioned Binary");
            if (profile.m_binaryRevision)
                binary_ptr->m_revision = profile.m_binaryRevision;
            for (const auto& id : profile.m_extraSections) {
                check_string(id);
                binary_ptr->m_extraSections.push_back(resolve<CStreamSectionComponent>(id));
            }
            for (const auto& name : profile.m_sectionOrder) {
                check_string(name);
                binary_ptr->m_sectionOrder.push_back(name);
            }
        }
        if (binary_ptr && seen.contains("binary.layout") && !binary_ptr->m_magic.empty() &&
            binary_ptr->m_revision <= 1)
            throw CError("explicit Binary layout requires a distinct sectioned revision");
        for (const auto& binding : profile.m_bindings) {
            if (binding.m_slot == "binary.layout")
                continue;
            if (binary_ptr)
                bindBinary(*binary_ptr, binding);
            else
                bindStream(std::get<CStreamConfiguration>(config.m_profile), binding);
        }
        return CCompiledDocumentFormat(std::move(config));
    }
    /** Prepare a profile with local parameterized components. Preparation uses
     * a private registry copy; neither success nor failure changes the host
     * registry or any previously prepared plan. Only explicitly supported
     * definition classes may construct executable components.
     */
    CCompiledDocumentFormat compile(const CParameterizedPhysicalProfile& declaration,
                                    const CContext& limits = {}) const {
        checkRecord(declaration);
        if (declaration.m_version != 1)
            throw CError("unsupported parameterized physical profile version");
        if (declaration.m_definitions.size() > limits.m_maxCollection)
            throw CError("physical component definition collection limit exceeded");
        // Validate all identities before resolving references. The graph is
        // processed iteratively so a malformed chain cannot recurse on the stack.
        struct CNode {
            const CPhysicalComponentDefinition* m_pDefinition;
            const CDefinitionFactory* m_pFactory;
            std::vector<std::string> m_dependencies;
            std::vector<std::size_t> m_dependents;
            std::size_t m_pending = 0;
            std::size_t m_depth = 1;
        };
        std::vector<CNode> nodes;
        memory::Map<std::string, std::size_t> identities;
        nodes.reserve(declaration.m_definitions.size());
        for (const auto& definition_ptr : declaration.m_definitions) {
            if (!definition_ptr)
                throw CError("null physical component definition");
            checkRecord(*definition_ptr);
            const auto& id = definition_ptr->m_id;
            if (id.size() > limits.m_maxString)
                throw CError("physical component definition identity limit exceeded");
            validateId(id);
            if (id.starts_with("lo6rs.") || m_components.contains(id) ||
                !identities.emplace(id, nodes.size()).second)
                throw CError("reserved or duplicate physical component definition identity");
            const auto factory = m_definitionFactories.find(&definition_ptr->classInfo());
            if (factory == m_definitionFactories.end())
                throw CError("unsupported physical component definition class");
            nodes.push_back({definition_ptr.get(), &factory->second, {}, {}});
        }
        std::vector<std::size_t> ready;
        ready.reserve(nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            auto& node = nodes[i];
            node.m_dependencies = node.m_pFactory->m_dependencies(*node.m_pDefinition);
            if (node.m_dependencies.size() > limits.m_maxCollection)
                throw CError("physical component dependency collection limit exceeded");
            for (const auto& id : node.m_dependencies) {
                if (id.size() > limits.m_maxString)
                    throw CError("physical component dependency identity limit exceeded");
                validateId(id);
                const auto found = identities.find(id);
                if (found != identities.end()) {
                    nodes[found->second].m_dependents.push_back(i);
                    ++node.m_pending;
                } else if (!m_components.contains(id)) {
                    throw CError("unknown physical component dependency: " + id);
                }
            }
            if (!node.m_pending)
                ready.push_back(i);
        }
        // Finish dependency and depth validation before constructing any components.
        for (std::size_t i = 0; i < ready.size(); ++i) {
            const auto& node = nodes[ready[i]];
            if (node.m_depth > limits.m_maxDepth)
                throw CError("physical component dependency depth limit exceeded");
            for (const auto dependent : node.m_dependents) {
                auto& child = nodes[dependent];
                child.m_depth = std::max(child.m_depth, node.m_depth + 1);
                if (!--child.m_pending)
                    ready.push_back(dependent);
            }
        }
        if (ready.size() != nodes.size())
            throw CError("cyclic physical component dependencies");
        auto local = *this;
        for (const auto i : ready) {
            const auto& node = nodes[i];
            const CDefinitionDependencies available(local, node.m_dependencies, limits);
            auto component = node.m_pFactory->m_construct(*node.m_pDefinition, available);
            local.m_components.emplace(node.m_pDefinition->m_id, std::move(component));
        }
        return local.compile(declaration.m_profile, limits);
    }
};
} // namespace lo6rs::serialization
