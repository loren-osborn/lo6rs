/** @file
 * @brief Portable physical profile declarations and allowlisted component selection.
 */
#pragma once
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/framed_values.hpp>
#include <lo6rs/stream/numeric.hpp>
#include <lo6rs/serialization.hpp>
#include <lo6rs/reflection/macros.hpp>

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
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalComponentDefinition", "Physical Component Definition"},
            &CObject::staticClassInfo());
        cls_ptr->setFactory<CPhysicalComponentDefinition>();
        cls_ptr->addProperty({"id", "Identity"}, &CPhysicalComponentDefinition::m_id, string_type());
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CPhysicalFixedIntegerDefinition::staticClassInfo() {
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CPhysicalFixedIntegerDefinition", "Fixed Integer Definition"},
            &CPhysicalComponentDefinition::staticClassInfo());
        cls_ptr->setFactory<CPhysicalFixedIntegerDefinition>();
        cls_ptr->addProperty({"bytes", "Physical Bytes"}, &CPhysicalFixedIntegerDefinition::m_bytes,
                             integer_type<std::uint32_t>());
        cls_ptr->addProperty({"order", "Byte Order"}, &CPhysicalFixedIntegerDefinition::m_order,
                             enum_type<StreamByteOrder>(
                                 {{StreamByteOrder::LITTLE_ENDIAN_ORDER, {"little", "Little Endian"}},
                                  {StreamByteOrder::BIG_ENDIAN_ORDER, {"big", "Big Endian"}}}));
        lo6rs::detail::register_native_class(*cls_ptr, true);
        return cls_ptr;
    }();
    return *info_ptr;
}
inline const CClassInfo& CParameterizedPhysicalProfile::staticClassInfo() {
    (void)CPhysicalProfile::staticClassInfo();
    (void)CPhysicalFixedIntegerDefinition::staticClassInfo();
    static const auto info_ptr = [] {
        auto cls_ptr = std::make_unique<CClassInfo>(
            CName{"lo6rs::serialization::CParameterizedPhysicalProfile", "Parameterized Physical Profile"},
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
        std::shared_ptr<const CStreamSectionComponent>>;
    memory::Map<std::string, Component> m_components;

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
        if (name == "lo6rs.packed.v1")
            return CDocumentConfiguration::packed();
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
        else
            throw CError("unsupported stream binding: " + binding.m_slot);
    }
    void bindBinary(CBinaryConfiguration& config, const CPhysicalBinding& binding) const {
        // Make an explicit value configuration only if a value slot is set.
        // A default declaration must retain the original revision-1 plan.
        if (binding.m_slot == "integer" || binding.m_slot == "string" ||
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
        else
            throw CError("unsupported binary binding: " + binding.m_slot);
    }

public:
    CPhysicalComponentRegistry() {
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
        memory::UnorderedSet<std::string> seen;
        for (const auto& binding : profile.m_bindings) {
            checkRecord(binding);
            check_string(binding.m_slot);
            check_string(binding.m_component);
            if (!seen.insert(binding.m_slot).second)
                throw CError("duplicate physical profile binding: " + binding.m_slot);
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
        auto local = *this;
        for (const auto& definition_ptr : declaration.m_definitions) {
            if (!definition_ptr)
                throw CError("null physical component definition");
            checkRecord(*definition_ptr);
            if (definition_ptr->m_id.size() > limits.m_maxString)
                throw CError("physical component definition identity limit exceeded");
            if (&definition_ptr->classInfo() != &CPhysicalFixedIntegerDefinition::staticClassInfo())
                throw CError("unsupported physical component definition class");
            const auto& integer = static_cast<const CPhysicalFixedIntegerDefinition&>(*definition_ptr);
            local.addComponent<CStreamIntegerCodec>(integer.m_id,
                                                    fixed_width_integer(integer.m_bytes, integer.m_order));
        }
        return local.compile(declaration.m_profile, limits);
    }
};
} // namespace lo6rs::serialization
