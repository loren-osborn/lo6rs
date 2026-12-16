/** @file
 * @brief Reflected physical profile declarations and their persistent schemas.
 */
#pragma once
#include <lo6rs/binary/policies.hpp>
#include <lo6rs/reflection.hpp>
#include <lo6rs/serialization/inline_objects.hpp>
#include <lo6rs/stream/numeric.hpp>
#include <lo6rs/stream/unicode.hpp>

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
inline const CClassInfo& CPhysicalBinding::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr, CName{"lo6rs::serialization::CPhysicalBinding", "Physical Component Binding"},
        &CObject::GetStaticClassInfo, &CPhysicalBinding::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalBinding>();
    cls_ptr->addProperty({"slot", "Slot"}, &CPhysicalBinding::m_slot, string_type());
    cls_ptr->addProperty({"component", "Component"}, &CPhysicalBinding::m_component, string_type());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalProfile::GetStaticClassInfo() {
    (void)CPhysicalBinding::GetStaticClassInfo();
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr, CName{"lo6rs::serialization::CPhysicalProfile", "Physical Profile"},
        &CObject::GetStaticClassInfo, &CPhysicalProfile::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalProfile>();
    cls_ptr->addProperty({"version", "Version"}, &CPhysicalProfile::m_version,
                         integer_type<std::uint32_t>());
    cls_ptr->addProperty({"base", "Base"}, &CPhysicalProfile::m_base, string_type());
    cls_ptr->addProperty({"binaryRevision", "Binary Revision"}, &CPhysicalProfile::m_binaryRevision,
                         integer_type<std::uint32_t>());
    cls_ptr->addProperty({"bindings", "Bindings"}, &CPhysicalProfile::m_bindings,
                         sequence_type(object_type<CPhysicalBinding>()));
    cls_ptr->addProperty({"extraSections", "Extra Sections"}, &CPhysicalProfile::m_extraSections,
                         sequence_type(string_type()));
    cls_ptr->addProperty({"sectionOrder", "Section Order"}, &CPhysicalProfile::m_sectionOrder,
                         sequence_type(string_type()));
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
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
inline const CClassInfo& CPhysicalComponentDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalComponentDefinition",
              "Physical Component Definition"},
        &CObject::GetStaticClassInfo, &CPhysicalComponentDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalComponentDefinition>();
    cls_ptr->addProperty({"id", "Identity"}, &CPhysicalComponentDefinition::m_id, string_type());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalFixedIntegerDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalFixedIntegerDefinition", "Fixed Integer Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalFixedIntegerDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalFixedIntegerDefinition>();
    cls_ptr->addProperty({"bytes", "Physical Bytes"}, &CPhysicalFixedIntegerDefinition::m_bytes,
                         integer_type<std::uint32_t>());
    cls_ptr->addProperty({"order", "Byte Order"}, &CPhysicalFixedIntegerDefinition::m_order,
                         enum_type<StreamByteOrder>(
                             {{StreamByteOrder::LITTLE_ENDIAN_ORDER, {"little", "Little Endian"}},
                              {StreamByteOrder::BIG_ENDIAN_ORDER, {"big", "Big Endian"}}}));
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalBooleanDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr, CName{"lo6rs::serialization::CPhysicalBooleanDefinition", "Boolean Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalBooleanDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalBooleanDefinition>();
    cls_ptr->addProperty({"integer", "Integer Component"}, &CPhysicalBooleanDefinition::m_integer,
                         string_type());
    cls_ptr->addProperty({"bytes", "Semantic Bytes"}, &CPhysicalBooleanDefinition::m_bytes,
                         integer_type<std::uint32_t>());
    cls_ptr->addProperty({"falseBits", "False Pattern"}, &CPhysicalBooleanDefinition::m_falseBits,
                         integer_type<std::uint64_t>());
    cls_ptr->addProperty({"trueBits", "True Pattern"}, &CPhysicalBooleanDefinition::m_trueBits,
                         integer_type<std::uint64_t>());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalBase64FieldDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalBase64FieldDefinition", "Base64 Field Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalBase64FieldDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalBase64FieldDefinition>();
    cls_ptr->addProperty({"outer", "Outer Field"}, &CPhysicalBase64FieldDefinition::m_outer,
                         string_type());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalFramedIntegerDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalFramedIntegerDefinition",
              "Framed Integer Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalFramedIntegerDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalFramedIntegerDefinition>();
    cls_ptr->addProperty({"integer", "Integer Codec"}, &CPhysicalFramedIntegerDefinition::m_integer,
                         string_type());
    cls_ptr->addProperty({"frame", "Field Frame"}, &CPhysicalFramedIntegerDefinition::m_frame,
                         string_type());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalFixedIndexDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalFixedIndexDefinition", "Fixed Index Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalFixedIndexDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalFixedIndexDefinition>();
    cls_ptr->addProperty({"order", "Byte Order"}, &CPhysicalFixedIndexDefinition::m_order,
                         enum_type<StreamByteOrder>(
                             {{StreamByteOrder::LITTLE_ENDIAN_ORDER, {"little", "Little Endian"}},
                              {StreamByteOrder::BIG_ENDIAN_ORDER, {"big", "Big Endian"}}}));
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalEscapeMapping::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr, CName{"lo6rs::serialization::CPhysicalEscapeMapping", "Escape Mapping"},
        &CObject::GetStaticClassInfo, &CPhysicalEscapeMapping::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalEscapeMapping>();
    cls_ptr->addProperty({"decoded", "Decoded Byte"}, &CPhysicalEscapeMapping::m_decoded,
                         integer_type<std::uint32_t>());
    cls_ptr->addProperty({"code", "Escape Code"}, &CPhysicalEscapeMapping::m_code,
                         integer_type<std::uint32_t>());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalDelimitedFieldDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalDelimitedFieldDefinition",
              "Delimited Field Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalDelimitedFieldDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalDelimitedFieldDefinition>();
    cls_ptr->addProperty({"open", "Opening Byte (-1 absent)"},
                         &CPhysicalDelimitedFieldDefinition::m_open, integer_type<std::int32_t>());
    cls_ptr->addProperty({"close", "Closing Byte"}, &CPhysicalDelimitedFieldDefinition::m_close,
                         integer_type<std::uint32_t>());
    cls_ptr->addProperty({"escape", "Escape Byte (-1 absent)"},
                         &CPhysicalDelimitedFieldDefinition::m_escape,
                         integer_type<std::int32_t>());
    cls_ptr->addProperty({"mappings", "Escape Mappings"},
                         &CPhysicalDelimitedFieldDefinition::m_mappings,
                         sequence_type(object_type<CPhysicalEscapeMapping>()));
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalFramedIndexDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalFramedIndexDefinition", "Framed Index Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalFramedIndexDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalFramedIndexDefinition>();
    cls_ptr->addProperty({"index", "Index Codec"}, &CPhysicalFramedIndexDefinition::m_index,
                         string_type());
    cls_ptr->addProperty({"frame", "Field Frame"}, &CPhysicalFramedIndexDefinition::m_frame,
                         string_type());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalLengthStringDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalLengthStringDefinition", "Length String Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalLengthStringDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalLengthStringDefinition>();
    cls_ptr->addProperty({"length", "Length Codec"}, &CPhysicalLengthStringDefinition::m_length,
                         string_type());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalLengthFieldDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalLengthFieldDefinition", "Length Field Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalLengthFieldDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalLengthFieldDefinition>();
    cls_ptr->addProperty({"length", "Length Codec"}, &CPhysicalLengthFieldDefinition::m_length,
                         string_type());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalCountedCollectionDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalCountedCollectionDefinition",
              "Counted Collection Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalCountedCollectionDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalCountedCollectionDefinition>();
    cls_ptr->addProperty({"count", "Count Codec"}, &CPhysicalCountedCollectionDefinition::m_count,
                         string_type());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalIndexedResourceDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalIndexedResourceDefinition",
              "Indexed Resource Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalIndexedResourceDefinition::GetStaticClassInfo);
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
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalBase128IntegerDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalBase128IntegerDefinition",
              "Base-128 Integer Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalBase128IntegerDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalBase128IntegerDefinition>();
    cls_ptr->addProperty({"order", "Order"}, &CPhysicalBase128IntegerDefinition::m_order,
                         enum_type<StreamByteOrder>(
                             {{StreamByteOrder::LITTLE_ENDIAN_ORDER, {"little", "Little Endian"}},
                              {StreamByteOrder::BIG_ENDIAN_ORDER, {"big", "Big Endian"}}}));
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalBase128IndexDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalBase128IndexDefinition", "Base-128 Index Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalBase128IndexDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalBase128IndexDefinition>();
    cls_ptr->addProperty({"order", "Order"}, &CPhysicalBase128IndexDefinition::m_order,
                         enum_type<StreamByteOrder>(
                             {{StreamByteOrder::LITTLE_ENDIAN_ORDER, {"little", "Little Endian"}},
                              {StreamByteOrder::BIG_ENDIAN_ORDER, {"big", "Big Endian"}}}));
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalUnicodeScalarIndexDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalUnicodeScalarIndexDefinition",
              "Unicode Scalar Index Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalUnicodeScalarIndexDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalUnicodeScalarIndexDefinition>();
    cls_ptr->addProperty({"encoding", "Encoding"},
                         &CPhysicalUnicodeScalarIndexDefinition::m_encoding,
                         enum_type<StreamCharacterEncoding>(
                             {{StreamCharacterEncoding::UTF8, {"utf8", "UTF-8"}},
                              {StreamCharacterEncoding::UTF16_LE, {"utf16le", "UTF-16 LE"}},
                              {StreamCharacterEncoding::UTF16_BE, {"utf16be", "UTF-16 BE"}}}));
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalUnicodeStringDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalUnicodeStringDefinition",
              "Unicode String Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalUnicodeStringDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalUnicodeStringDefinition>();
    cls_ptr->addProperty({"length", "Length Codec"}, &CPhysicalUnicodeStringDefinition::m_length,
                         string_type());
    cls_ptr->addProperty({"encoding", "Encoding"}, &CPhysicalUnicodeStringDefinition::m_encoding,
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
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalIndentedFieldDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalIndentedFieldDefinition",
              "Indented Field Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalIndentedFieldDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalIndentedFieldDefinition>();
    cls_ptr->addProperty({"indent", "Indentation"}, &CPhysicalIndentedFieldDefinition::m_indent,
                         string_type());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalFramedStringDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalFramedStringDefinition", "Framed String Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalFramedStringDefinition::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalFramedStringDefinition>();
    cls_ptr->addProperty({"frame", "Field Frame"}, &CPhysicalFramedStringDefinition::m_frame,
                         string_type());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalTextSyntaxDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalTextSyntaxDefinition", "Text Syntax Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalTextSyntaxDefinition::GetStaticClassInfo);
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
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalClassVersion::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr, CName{"lo6rs::serialization::CPhysicalClassVersion", "External Class Version"},
        &CObject::GetStaticClassInfo, &CPhysicalClassVersion::GetStaticClassInfo);
    cls_ptr->setFactory<CPhysicalClassVersion>();
    cls_ptr->addProperty({"name", "Class Name"}, &CPhysicalClassVersion::m_name, string_type());
    cls_ptr->addProperty({"version", "Version"}, &CPhysicalClassVersion::m_version,
                         integer_type<std::uint32_t>());
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CPhysicalBinaryLayoutDefinition::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CPhysicalBinaryLayoutDefinition", "Binary Layout Definition"},
        &CPhysicalComponentDefinition::GetStaticClassInfo,
        &CPhysicalBinaryLayoutDefinition::GetStaticClassInfo);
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
    cls_ptr->addProperty(
        {"schemas", "Schema Source"}, &CPhysicalBinaryLayoutDefinition::m_schemas,
        enum_type<BinarySchemaSource>(
            {{BinarySchemaSource::EXTERNAL, {"external", "External"}},
             {BinarySchemaSource::VERSIONED_EXTERNAL, {"versionedExternal", "Versioned External"}},
             {BinarySchemaSource::EMBEDDED, {"embedded", "Embedded"}}}));
    cls_ptr->addProperty(
        {"framing", "Field Framing"}, &CPhysicalBinaryLayoutDefinition::m_framing,
        enum_type<BinaryFieldFraming>(
            {{BinaryFieldFraming::POSITIONAL, {"positional", "Positional"}},
             {BinaryFieldFraming::LENGTH_PREFIXED, {"lengthPrefixed", "Length Prefixed"}}}));
    cls_ptr->addProperty({"evolution", "Schema Evolution"},
                         &CPhysicalBinaryLayoutDefinition::m_evolution,
                         enum_type<BinarySchemaEvolution>(
                             {{BinarySchemaEvolution::EXACT, {"exact", "Exact"}},
                              {BinarySchemaEvolution::COMPATIBLE, {"compatible", "Compatible"}}}));
    cls_ptr->addProperty({"classVersions", "External Class Versions"},
                         &CPhysicalBinaryLayoutDefinition::m_classVersions,
                         sequence_type(object_type<CPhysicalClassVersion>()));
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline const CClassInfo& CParameterizedPhysicalProfile::GetStaticClassInfo() {
    (void)CPhysicalProfile::GetStaticClassInfo();
    (void)CPhysicalFixedIntegerDefinition::GetStaticClassInfo();
    (void)CPhysicalBooleanDefinition::GetStaticClassInfo();
    (void)CPhysicalBase64FieldDefinition::GetStaticClassInfo();
    (void)CPhysicalFramedIntegerDefinition::GetStaticClassInfo();
    (void)CPhysicalFixedIndexDefinition::GetStaticClassInfo();
    (void)CPhysicalEscapeMapping::GetStaticClassInfo();
    (void)CPhysicalDelimitedFieldDefinition::GetStaticClassInfo();
    (void)CPhysicalFramedIndexDefinition::GetStaticClassInfo();
    (void)CPhysicalLengthStringDefinition::GetStaticClassInfo();
    (void)CPhysicalLengthFieldDefinition::GetStaticClassInfo();
    (void)CPhysicalCountedCollectionDefinition::GetStaticClassInfo();
    (void)CPhysicalIndexedResourceDefinition::GetStaticClassInfo();
    (void)CPhysicalBase128IntegerDefinition::GetStaticClassInfo();
    (void)CPhysicalBase128IndexDefinition::GetStaticClassInfo();
    (void)CPhysicalUnicodeScalarIndexDefinition::GetStaticClassInfo();
    (void)CPhysicalUnicodeStringDefinition::GetStaticClassInfo();
    (void)CPhysicalIndentedFieldDefinition::GetStaticClassInfo();
    (void)CPhysicalFramedStringDefinition::GetStaticClassInfo();
    (void)CPhysicalTextSyntaxDefinition::GetStaticClassInfo();
    (void)CPhysicalClassVersion::GetStaticClassInfo();
    (void)CPhysicalBinaryLayoutDefinition::GetStaticClassInfo();
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto cls_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CParameterizedPhysicalProfile",
              "Parameterized Physical Profile"},
        &CObject::GetStaticClassInfo, &CParameterizedPhysicalProfile::GetStaticClassInfo);
    cls_ptr->setFactory<CParameterizedPhysicalProfile>();
    cls_ptr->addProperty({"version", "Version"}, &CParameterizedPhysicalProfile::m_version,
                         integer_type<std::uint32_t>());
    cls_ptr->addProperty({"profile", "Profile"}, &CParameterizedPhysicalProfile::m_profile,
                         object_type<CPhysicalProfile>());
    cls_ptr->addProperty({"definitions", "Component Definitions"},
                         &CParameterizedPhysicalProfile::m_definitions,
                         sequence_type(shared_object_type<CPhysicalComponentDefinition>()));
    lo6rs::detail::register_native_class(*cls_ptr, true);
    owner_ptr = std::move(cls_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
} // namespace lo6rs::serialization
