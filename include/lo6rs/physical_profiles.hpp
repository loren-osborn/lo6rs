/** @file
 * @brief Portable physical profile declarations and allowlisted component selection.
 */
#pragma once
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/physical/declarations.hpp>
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
            return m_limits.limits().m_maxString;
        }
        std::size_t maxCollection() const noexcept {
            return m_limits.limits().m_maxCollection;
        }
        /// Resolve an explicitly declared dependency in the required family.
        template <class Interface>
        [[nodiscard]] CResult<std::shared_ptr<const Interface>> tryGet(std::string_view id) const {
            CCallStackDebugContext ctx;
            if (std::find(m_ids.begin(), m_ids.end(), id) == m_ids.end())
                LO6RS_FAIL(ctx, CError("undeclared physical component dependency: " +
                                       std::string(id)));
            return m_registry.tryResolve<Interface>(id);
        }
#if LO6RS_HAS_EXCEPTIONS
        template <class Interface> std::shared_ptr<const Interface> get(std::string_view id) const {
            return detail::legacy_result_value(tryGet<Interface>(id));
        }
#endif
    };

private:
    struct CDefinitionFactory {
        std::function<std::vector<std::string>(const CPhysicalComponentDefinition&)> m_dependencies;
        std::function<Component(const CPhysicalComponentDefinition&,
                                const CDefinitionDependencies&)>
            m_construct;
    };
    memory::Map<CClassReference, CDefinitionFactory, CClassReferenceLess> m_definitionFactories;

    static CResult<std::monostate> tryValidateId(std::string_view id) {
        CCallStackDebugContext ctx;
        if (id.empty() || !std::all_of(id.begin(), id.end(), [](char ch) {
                return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                       (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == '_';
            }))
            LO6RS_FAIL(ctx, CError("invalid physical component identity"));
        return std::monostate{};
    }
    template <class Interface>
    CResult<std::monostate> tryInsert(std::string id, std::shared_ptr<const Interface> component_ptr) {
        if (auto valid = tryValidateId(id); valid.encounteredError())
            return valid;
        CCallStackDebugContext ctx;
        if (!component_ptr ||
            !m_components.emplace(std::move(id), Component(std::move(component_ptr))).second)
            LO6RS_FAIL(ctx, CError("null or duplicate physical component"));
        return std::monostate{};
    }
    template <class Interface>
    void insert(std::string id, std::shared_ptr<const Interface> component_ptr) {
        (void)detail::legacy_result_value(tryInsert(std::move(id), std::move(component_ptr)));
    }
    template <class Interface> std::shared_ptr<const Interface> resolve(std::string_view id) const {
        return detail::legacy_result_value(tryResolve<Interface>(id));
    }
    static CResult<CDocumentConfiguration> baseImpl(std::string_view name, CCallStackDebugContext& ctx) {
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
            return CDocumentConfiguration{std::move(configuration)};
        }
        LO6RS_FAIL(ctx, CError("unknown physical profile base: " + std::string(name)));
    }
    static CResult<std::monostate> checkRecordImpl(const CObject& record,
                                                  CCallStackDebugContext& ctx) {
        if (record.genericData() || !record.dynamicProperties().empty())
            LO6RS_FAIL(ctx, CError("physical profile records cannot contain supplemental fields"));
        return std::monostate{};
    }
    static void checkRecord(const CObject& record) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(checkRecordImpl(record, ctx));
    }
    // Both executable profile families use the same string and integer layer.
    template <class Interface>
    CResult<std::monostate> bindComponent(std::shared_ptr<const Interface>& destination,
                                         std::string_view id) const {
        auto component = tryResolve<Interface>(id);
        if (component.encounteredError())
            return CResult<std::monostate>::propagateFailure(component);
        destination = component.value();
        return std::monostate{};
    }
    CResult<bool> bindValueImpl(CStreamValueConfiguration& values,
                                const CPhysicalBinding& binding, CCallStackDebugContext& ctx) const {
        const auto& slot = binding.m_slot;
        if (slot == "integer") {
            if (auto status = bindComponent(values.m_pIntegers, binding.m_component); status.encounteredError())
                return CResult<bool>::propagateFailure(status);
        } else if (slot == "floating.bits") {
            if (auto status = bindComponent(values.m_pFloatingBits, binding.m_component); status.encounteredError())
                return CResult<bool>::propagateFailure(status);
        } else if (slot == "boolean") {
            if (auto status = bindComponent(values.m_pBooleans, binding.m_component); status.encounteredError())
                return CResult<bool>::propagateFailure(status);
        } else if (slot == "string") {
            if (auto status = bindComponent(values.m_pStrings, binding.m_component); status.encounteredError())
                return CResult<bool>::propagateFailure(status);
        } else {
            constexpr std::array<std::string_view, 5> roles{
                "string.value", "string.class", "string.schema", "string.enum", "string.resource"};
            const auto found = std::find(roles.begin(), roles.end(), slot);
            if (found == roles.end())
                return false;
            auto component = tryResolve<CStreamStringCodec>(binding.m_component);
            if (component.encounteredError())
                return CResult<bool>::propagateFailure(component);
            auto status = values.bindStringImpl(static_cast<StreamStringRole>(found - roles.begin()),
                                                component.value(), ctx);
            if (status.encounteredError())
                return CResult<bool>::propagateFailure(status);
        }
        return true;
    }
    CResult<std::monostate> bindStreamImpl(CStreamConfiguration& config,
                                           const CPhysicalBinding& binding, CCallStackDebugContext& ctx) const {
        auto value = bindValueImpl(config.m_values, binding, ctx);
        if (value.encounteredError())
            return CResult<std::monostate>::propagateFailure(value);
        if (value.value())
            return std::monostate{};
        if (binding.m_slot == "collection")
            return bindComponent(config.m_pCollections, binding.m_component);
        else if (binding.m_slot == "graph")
            return bindComponent(config.m_pGraphEnvelope, binding.m_component);
        else if (binding.m_slot == "text.syntax") {
            auto syntax = tryResolve<CTextSyntax>(binding.m_component);
            if (syntax.encounteredError())
                return CResult<std::monostate>::propagateFailure(syntax);
            config.m_textSyntax = *syntax.value();
            return std::monostate{};
        }
        LO6RS_FAIL(ctx, CError("unsupported stream binding: " + binding.m_slot));
    }
    CResult<std::monostate> bindBinaryImpl(CBinaryConfiguration& config,
                                           const CPhysicalBinding& binding, CCallStackDebugContext& ctx) const {
        // Make an explicit value configuration only if a value slot is set.
        // A default declaration must retain the original revision-1 plan.
        if (binding.m_slot == "integer" || binding.m_slot == "floating.bits" ||
            binding.m_slot == "boolean" || binding.m_slot == "string" ||
            binding.m_slot.starts_with("string.")) {
            if (!config.m_valueComponents) {
                auto prepared = binary_detail::value_configuration_impl(config, ctx);
                if (prepared.encounteredError())
                    return CResult<std::monostate>::propagateFailure(prepared);
                auto values = ::lo6rs::detail::take_fresh_success(std::move(prepared));
                // All four built-in base profiles inherit the default string
                // for every role. Preserve that relationship on replacement.
                values.m_roles.fill(nullptr);
                config.m_valueComponents = std::move(values);
            }
            auto value = bindValueImpl(*config.m_valueComponents, binding, ctx);
            if (value.encounteredError())
                return CResult<std::monostate>::propagateFailure(value);
            if (value.value())
                return std::monostate{};
        }
        if (binding.m_slot == "index")
            return bindComponent(config.m_pIndexComponent, binding.m_component);
        else if (binding.m_slot == "count")
            return bindComponent(config.m_pCountComponent, binding.m_component);
        else if (binding.m_slot == "field")
            return bindComponent(config.m_pFieldComponent, binding.m_component);
        else if (binding.m_slot == "collection")
            return bindComponent(config.m_pCollectionComponent, binding.m_component);
        else if (binding.m_slot == "graph")
            return bindComponent(config.m_pGraphEnvelope, binding.m_component);
        else if (binding.m_slot == "header")
            return bindComponent(config.m_pHeaderComponent, binding.m_component);
        else if (binding.m_slot == "dictionary.string.entry")
            return bindComponent(config.m_pStringEntryComponent, binding.m_component);
        else if (binding.m_slot == "dictionary.string.count")
            return bindComponent(config.m_pStringCountComponent, binding.m_component);
        else if (binding.m_slot == "dictionary.class.string")
            return bindComponent(config.m_pClassStringComponent, binding.m_component);
        else if (binding.m_slot == "dictionary.class.index")
            return bindComponent(config.m_pClassIndexComponent, binding.m_component);
        else if (binding.m_slot == "dictionary.string.source") {
            auto source = tryResolve<CExternalStringDictionaryProvider>(binding.m_component);
            if (source.encounteredError())
                return CResult<std::monostate>::propagateFailure(source);
            auto source_ptr = source.value();
            if (!*source_ptr)
                LO6RS_FAIL(ctx, CError("empty external string dictionary provider"));
            config.m_externalStrings = [source_ptr](const CContext& c) { return (*source_ptr)(c); };
        } else if (binding.m_slot == "dictionary.class.source") {
            auto source = tryResolve<CExternalClassDictionaryProvider>(binding.m_component);
            if (source.encounteredError())
                return CResult<std::monostate>::propagateFailure(source);
            auto source_ptr = source.value();
            if (!*source_ptr)
                LO6RS_FAIL(ctx, CError("empty external class dictionary provider"));
            config.m_externalClasses = [source_ptr](const CContext& c) { return (*source_ptr)(c); };
        } else if (binding.m_slot == "dictionary.string.digest")
            return bindComponent(config.m_pStringDictionaryDigest, binding.m_component);
        else if (binding.m_slot == "schema.digest.dictionary")
            return bindComponent(config.m_pClassDictionaryDigest, binding.m_component);
        else if (binding.m_slot == "schema.digest.dynamic")
            return bindComponent(config.m_pDynamicVocabularyDigest, binding.m_component);
        else if (binding.m_slot == "schema.digest.class") {
            auto status = bindComponent(config.m_pClassDescriptionDigest, binding.m_component);
            if (status.encounteredError())
                return status;
            if (config.m_schemas != BinarySchemaSource::EMBEDDED &&
                std::find(config.m_sections.begin(), config.m_sections.end(),
                          BinarySection::CLASSES) == config.m_sections.end())
                config.m_sections.insert(config.m_sections.begin(), BinarySection::CLASSES);
        } else
            LO6RS_FAIL(ctx, CError("unsupported binary binding: " + binding.m_slot));
        return std::monostate{};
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
            throw CLegacyException("null physical component definition factory");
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
                    throw CLegacyException("null physical component from definition factory");
                return Component(std::move(component_ptr));
            }};
        if (!m_definitionFactories
                 .emplace(CClassReference(&Definition::GetStaticClassInfo), std::move(factory))
                 .second)
            throw CLegacyException("duplicate physical component definition factory");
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
                throw CLegacyException("invalid physical index byte order");
            });
        addDefinitionFactory<CPhysicalDelimitedFieldDefinition, CStreamFieldCodec>(
            [](const CPhysicalDelimitedFieldDefinition&) { return std::vector<std::string>{}; },
            [](const CPhysicalDelimitedFieldDefinition& definition,
               const CDefinitionDependencies&) {
                auto byte = [](std::uint32_t value) {
                    if (value > 255)
                        throw CLegacyException("invalid physical delimiter or mapping byte");
                    return static_cast<char>(static_cast<unsigned char>(value));
                };
                auto optional_byte = [&](std::int32_t value) -> std::optional<char> {
                    if (value == -1)
                        return std::nullopt;
                    if (value < 0)
                        throw CLegacyException("invalid optional physical delimiter byte");
                    return byte(static_cast<std::uint32_t>(value));
                };
                if (definition.m_mappings.size() > 256)
                    throw CLegacyException("too many physical escape mappings");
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
                    throw CLegacyException("physical Text indentation limit exceeded");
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
                    throw CLegacyException("physical Binary layout limit exceeded");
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
                        throw CLegacyException("invalid or duplicate physical class version name");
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
    /// Resolve a registered component without changing the registry on failure.
    template <class Interface>
    [[nodiscard]] CResult<std::shared_ptr<const Interface>> tryResolve(std::string_view id) const {
        CCallStackDebugContext ctx;
        auto found = m_components.find(std::string(id));
        if (found == m_components.end())
            LO6RS_FAIL(ctx, CError("unknown physical component: " + std::string(id)));
        auto result_ptr = std::get_if<std::shared_ptr<const Interface>>(&found->second);
        if (!result_ptr)
            LO6RS_FAIL(ctx, CError("wrong physical component family: " + std::string(id)));
        return *result_ptr;
    }
    /// Register an application-owned component under its own stable namespace.
    template <class Interface>
    [[nodiscard]] CResult<std::monostate>
    tryAddComponent(std::string id, std::shared_ptr<const Interface> component_ptr) {
        CCallStackDebugContext ctx;
        if (id.starts_with("lo6rs."))
            LO6RS_FAIL(ctx, CError("reserved physical component namespace"));
        return tryInsert(std::move(id), std::move(component_ptr));
    }
    template <class Interface>
    void addComponent(std::string id, std::shared_ptr<const Interface> component_ptr) {
        (void)detail::legacy_result_value(tryAddComponent(std::move(id), std::move(component_ptr)));
    }
    /// Validate the declaration's structure, limits and base without invoking
    /// component factories or applying executable layout policies.
    [[nodiscard]] static CResult<CDocumentConfiguration>
    tryPrepareBase(const CPhysicalProfile& profile, const CContext& limits = {}) {
        using Result = CResult<CDocumentConfiguration>;
        CCallStackDebugContext ctx;
        if (auto valid = checkRecordImpl(profile, ctx); valid.encounteredError())
            return Result::propagateFailure(valid);
        if (profile.m_version != 1)
            LO6RS_FAIL(ctx, CError("unsupported physical profile declaration version"));
        auto valid_string = [&](std::string_view value) {
            return value.size() <= limits.limits().m_maxString;
        };
        for (auto size : {profile.m_bindings.size(), profile.m_extraSections.size(),
                          profile.m_sectionOrder.size()})
            if (size > limits.limits().m_maxCollection)
                LO6RS_FAIL(ctx, CError("physical profile collection limit exceeded"));
        if (!valid_string(profile.m_base))
            LO6RS_FAIL(ctx, CError("physical profile string limit exceeded"));
        auto config = baseImpl(profile.m_base, ctx);
        if (config.encounteredError())
            return config;
        const bool binary_bool = std::holds_alternative<CBinaryConfiguration>(config.value().m_profile);
        memory::UnorderedSet<std::string> seen;
        for (const auto& binding : profile.m_bindings) {
            if (auto valid = checkRecordImpl(binding, ctx); valid.encounteredError())
                return Result::propagateFailure(valid);
            if (!valid_string(binding.m_slot) || !valid_string(binding.m_component))
                LO6RS_FAIL(ctx, CError("physical profile string limit exceeded"));
            if (!seen.insert(binding.m_slot).second)
                LO6RS_FAIL(ctx, CError("duplicate physical profile binding: " + binding.m_slot));
            if (binding.m_slot == "binary.layout" && !binary_bool)
                LO6RS_FAIL(ctx, CError("Binary layout requires a Binary base"));
        }
        for (const auto& id : profile.m_extraSections)
            if (!valid_string(id))
                LO6RS_FAIL(ctx, CError("physical profile string limit exceeded"));
        for (const auto& name : profile.m_sectionOrder)
            if (!valid_string(name))
                LO6RS_FAIL(ctx, CError("physical profile string limit exceeded"));
        return config;
    }
    /// Resolve all slots and immutable layout choices without invoking the
    /// executable document compiler or external dictionary providers.
    [[nodiscard]] CResult<CDocumentConfiguration>
    tryConfigureProfile(const CPhysicalProfile& profile, const CContext& limits = {}) const {
        using Result = CResult<CDocumentConfiguration>;
        CCallStackDebugContext ctx;
        auto prepared = tryPrepareBase(profile, limits);
        if (prepared.encounteredError())
            return prepared;
        auto config = ::lo6rs::detail::take_fresh_success(std::move(prepared));
        auto* binary_ptr = std::get_if<CBinaryConfiguration>(&config.m_profile);
        bool explicit_layout_bool = false;
        for (const auto& binding : profile.m_bindings) {
            if (binding.m_slot == "binary.layout") {
                explicit_layout_bool = true;
                auto layout = tryResolve<CBinaryLayoutPolicy>(binding.m_component);
                if (layout.encounteredError())
                    return Result::propagateFailure(layout);
                layout.value()->apply(*binary_ptr);
            }
        }
        if (profile.m_binaryRevision || !profile.m_extraSections.empty() ||
            !profile.m_sectionOrder.empty()) {
            if (!binary_ptr || binary_ptr->m_magic.empty())
                LO6RS_FAIL(ctx, CError("section settings require sectioned Binary"));
            if (profile.m_binaryRevision)
                binary_ptr->m_revision = profile.m_binaryRevision;
            for (const auto& id : profile.m_extraSections) {
                auto section = tryResolve<CStreamSectionComponent>(id);
                if (section.encounteredError())
                    return Result::propagateFailure(section);
                binary_ptr->m_extraSections.push_back(section.value());
            }
            for (const auto& name : profile.m_sectionOrder) {
                binary_ptr->m_sectionOrder.push_back(name);
            }
        }
        if (binary_ptr && explicit_layout_bool && !binary_ptr->m_magic.empty() &&
            binary_ptr->m_revision <= 1)
            LO6RS_FAIL(ctx, CError("explicit Binary layout requires a distinct sectioned revision"));
        for (const auto& binding : profile.m_bindings) {
            if (binding.m_slot == "binary.layout")
                continue;
            auto status = binary_ptr ? bindBinaryImpl(*binary_ptr, binding, ctx)
                                     : bindStreamImpl(std::get<CStreamConfiguration>(config.m_profile),
                                                      binding, ctx);
            if (status.encounteredError())
                return Result::propagateFailure(status);
        }
        return config;
    }
    /// Compile an already validated component configuration.
    CPreparedSerializationPlan compile(const CPhysicalProfile& profile,
                                       const CContext& limits = {}) const {
        return CPreparedSerializationPlan(detail::legacy_result_value(tryConfigureProfile(profile, limits)));
    }
private:
    struct CDefinitionNode {
        const CPhysicalComponentDefinition* m_pDefinition;
        const CDefinitionFactory* m_pFactory;
        std::vector<std::string> m_dependencies;
        std::vector<std::size_t> m_dependents;
        std::size_t m_pending = 0;
        std::size_t m_depth = 1;
    };
    struct CDefinitionPlan {
        std::vector<CDefinitionNode> m_nodes;
        std::vector<std::size_t> m_order;
    };
    CResult<CDefinitionPlan> planDefinitions(const CParameterizedPhysicalProfile& declaration,
                                              const CContext& limits) const {
        using Result = CResult<CDefinitionPlan>;
        CCallStackDebugContext ctx;
        if (declaration.genericData() || !declaration.dynamicProperties().empty())
            LO6RS_FAIL(ctx, CError("physical profile records cannot contain supplemental fields"));
        if (declaration.m_version != 1)
            LO6RS_FAIL(ctx, CError("unsupported parameterized physical profile version"));
        if (declaration.m_definitions.size() > limits.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("physical component definition collection limit exceeded"));
        // Validate all identities before resolving references. The graph is
        // processed iteratively so a malformed chain cannot recurse on the stack.
        CDefinitionPlan plan;
        auto& nodes = plan.m_nodes;
        memory::Map<std::string, std::size_t> identities;
        nodes.reserve(declaration.m_definitions.size());
        for (const auto& definition_ptr : declaration.m_definitions) {
            if (!definition_ptr)
                LO6RS_FAIL(ctx, CError("null physical component definition"));
            if (definition_ptr->genericData() || !definition_ptr->dynamicProperties().empty())
                LO6RS_FAIL(ctx, CError("physical profile records cannot contain supplemental fields"));
            const auto& id = definition_ptr->m_id;
            if (id.size() > limits.limits().m_maxString)
                LO6RS_FAIL(ctx, CError("physical component definition identity limit exceeded"));
            if (auto valid = tryValidateId(id); valid.encounteredError())
                return Result::propagateFailure(valid);
            if (id.starts_with("lo6rs.") || m_components.contains(id) ||
                !identities.emplace(id, nodes.size()).second)
                LO6RS_FAIL(ctx, CError("reserved or duplicate physical component definition identity"));
            const auto factory = m_definitionFactories.find(&definition_ptr->GetClassInfo());
            if (factory == m_definitionFactories.end())
                LO6RS_FAIL(ctx, CError("unsupported physical component definition class"));
            nodes.push_back({definition_ptr.get(), &factory->second, {}, {}});
        }
        auto& ready = plan.m_order;
        ready.reserve(nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            auto& node = nodes[i];
            node.m_dependencies = node.m_pFactory->m_dependencies(*node.m_pDefinition);
            if (node.m_dependencies.size() > limits.limits().m_maxCollection)
                LO6RS_FAIL(ctx, CError("physical component dependency collection limit exceeded"));
            for (const auto& id : node.m_dependencies) {
                if (id.size() > limits.limits().m_maxString)
                    LO6RS_FAIL(ctx, CError("physical component dependency identity limit exceeded"));
                if (auto valid = tryValidateId(id); valid.encounteredError())
                    return Result::propagateFailure(valid);
                const auto found = identities.find(id);
                if (found != identities.end()) {
                    nodes[found->second].m_dependents.push_back(i);
                    ++node.m_pending;
                } else if (!m_components.contains(id)) {
                    LO6RS_FAIL(ctx, CError("unknown physical component dependency: " + id));
                }
            }
            if (!node.m_pending)
                ready.push_back(i);
        }
        // Finish dependency and depth validation before constructing any components.
        for (std::size_t i = 0; i < ready.size(); ++i) {
            const auto& node = nodes[ready[i]];
            if (node.m_depth > limits.limits().m_maxDepth)
                LO6RS_FAIL(ctx, CError("physical component dependency depth limit exceeded"));
            for (const auto dependent : node.m_dependents) {
                auto& child = nodes[dependent];
                child.m_depth = std::max(child.m_depth, node.m_depth + 1);
                if (!--child.m_pending)
                    ready.push_back(dependent);
            }
        }
        if (ready.size() != nodes.size())
            LO6RS_FAIL(ctx, CError("cyclic physical component dependencies"));
        return plan;
    }

public:
    /// Check dependency order and limits without constructing or publishing components.
    /// Dependency enumerators are trusted callbacks and may still raise application errors.
    [[nodiscard]] CResult<std::monostate>
    tryValidateDefinitions(const CParameterizedPhysicalProfile& declaration,
                           const CContext& limits = {}) const {
        const auto plan = planDefinitions(declaration, limits);
        if (plan.encounteredError())
            return CResult<std::monostate>::propagateFailure(plan);
        return std::monostate{};
    }
    /** Prepare a profile with local parameterized components. Preparation uses
     * a private registry copy; neither success nor failure changes the host
     * registry or any previously prepared plan. Only explicitly supported
     * definition classes may construct executable components.
     */
    CPreparedSerializationPlan compile(const CParameterizedPhysicalProfile& declaration,
                                       const CContext& limits = {}) const {
        const auto plan = detail::legacy_result_value(planDefinitions(declaration, limits));
        const auto& nodes = plan.m_nodes;
        const auto& ready = plan.m_order;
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
