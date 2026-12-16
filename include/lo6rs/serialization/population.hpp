/** @file
 * @brief Recovery populations, inline storage discovery and immutable definition snapshots.
 */
#pragma once
#include <lo6rs/serialization/recovered_metadata.hpp>
#include <lo6rs/serialization/field_selection.hpp>

#include <lo6rs/serialization/asset_evidence.hpp>

namespace lo6rs::serialization::detail {
/// Builds shared immutable recovery definitions from final native storage.
/// Its access to private object state is limited to recovery population discovery.
class CUnknownPopulationBuilder {
    // Native inline values may have been moved or copied by staged setters.
    // Walk final reflected storage, never pointers to temporary codec values.
    static bool containsInline(const CType& type, std::size_t depth) {
        if (!depth)
            return false;
        if (type.kind() == TypeKind::OBJECT)
            return true;
        if (type.kind() == TypeKind::VARIANT) {
            for (std::size_t i = 0; i < type.alternativeCount(); ++i)
                if (containsInline(*type.alternativeType(i), depth - 1))
                    return true;
            return false;
        }
        if (type.kind() == TypeKind::ASSOCIATIVE)
            return depth > 2 && containsInline(*type.mappedType(), depth - 2);
        if (type.kind() != TypeKind::ARRAY && type.kind() != TypeKind::SEQUENCE &&
            type.kind() != TypeKind::OPTIONAL)
            return false;
        auto element_ptr = type.elementType();
        return element_ptr && containsInline(*element_ptr, depth - 1);
    }
    using PopulationNodes = memory::Vector<CObject*>;
    using PopulationSeen = memory::UnorderedSet<const CObject*>;
    static void collectValue(const CType& type, void* address_ptr, const CContext& c,
                             std::size_t depth, PopulationNodes& nodes, PopulationSeen& seen) {
        if (!containsInline(type, depth))
            return;
        if (type.kind() == TypeKind::OBJECT) {
            // The address originates in a mutable reflected property or element.
            auto* object_ptr = const_cast<CObject*>(type.objectTarget(address_ptr));
            if (object_ptr && seen.insert(object_ptr).second) {
                nodes.push_back(object_ptr);
                collectFields(*object_ptr, c, depth - 1, nodes, seen);
            }
            return;
        }
        if (type.kind() == TypeKind::VARIANT) {
            const auto* alternative_ptr = type.alternativeType(type.alternativeIndex(address_ptr));
            collectValue(*alternative_ptr, type.alternativeAddress(address_ptr), c, depth - 1,
                         nodes, seen);
            return;
        }
        if (type.kind() == TypeKind::ASSOCIATIVE) {
            type.visitMappedValues(address_ptr, [&](void* value_ptr) {
                collectValue(*type.mappedType(), value_ptr, c, depth - 2, nodes, seen);
            });
            return;
        }
        auto n = type.elementCount(address_ptr);
        for (std::size_t i = 0; i < n; ++i)
            collectValue(*type.elementType(), type.elementAddress(address_ptr, i), c, depth - 1,
                         nodes, seen);
    }
    static void collectFields(CObject& object, const CContext& c, std::size_t depth,
                              PopulationNodes& nodes, PopulationSeen& seen) {
        if (!depth)
            return;
        auto data_ptr = object.genericData();
        for (auto& field : detail::fields(object.GetClassInfo(), c)) {
            // Custom adapters need not represent a native member. Omitted fields
            // of a placeholder are defaults, not instances from the document.
            if (!field.m_pProperty || (data_ptr && data_ptr->m_unknownClassName &&
                                       std::find(data_ptr->m_order.begin(), data_ptr->m_order.end(),
                                                 field.m_name) == data_ptr->m_order.end()))
                continue;
            auto& type = field.type();
            if (containsInline(type, depth))
                collectValue(type, field.m_pProperty->address(object), c, depth, nodes, seen);
        }
        if (object.m_pDynamic)
            for (auto& entry : static_cast<CDynamicPropertyBag&>(*object.m_pDynamic).m_entries)
                collectValue(entry.m_value.type(), const_cast<void*>(entry.m_value.address()), c,
                             depth, nodes, seen);
    }
    static CObject* rootPointer(CObject* node_ptr) noexcept {
        return node_ptr;
    }
    static CObject* rootPointer(const std::shared_ptr<CObject>& node) noexcept {
        return node.get();
    }

    struct CPopulation {
        std::shared_ptr<CUnknownPropertySet> m_pDefinitions;
        std::shared_ptr<const CUnknownClass> m_pUnknown;
        memory::UnorderedMap<std::string_view, std::size_t> m_fields;
        memory::Vector<CGenericData*> m_members;
        memory::Vector<memory::Vector<CGenericProperty*>> m_samples;
    };
    using Populations = memory::Vector<CPopulation>;
    using ClassDefinitions = memory::Vector<std::shared_ptr<const CUnknownClass>>;
    using PropertyDefinitions = memory::Vector<std::shared_ptr<const CUnknownPropertySet>>;

    static Populations collectPopulations(const PopulationNodes& m_nodes, bool infer_bool,
                                          bool asset_bool,
                                          const memory::Vector<memory::String>& required_property,
                                          PropertyDefinitions& m_unknown_property_sets) {
        memory::Vector<CPopulation> populations;
        memory::UnorderedMap<std::string_view, std::size_t> unresolved;
        memory::UnorderedMap<const CClassInfo*, std::size_t> authoritative;
        // Establish populations only for classes with retained recovery evidence.
        // The key views refer to stable per-instance values, not the growing catalog.
        for (auto& node : m_nodes) {
            auto data_ptr = node->m_pGeneric.get();
            if (!data_ptr)
                continue;
            const auto* native_ptr = data_ptr->m_unknownClassName ? data_ptr->m_unknownBase.get()
                                                                  : &node->GetClassInfo();
            auto [index, inserted] = [&]() -> std::pair<std::size_t, bool> {
                if (data_ptr->m_unknownClassName) {
                    auto [it, fresh] =
                        unresolved.emplace(*data_ptr->m_unknownClassName, populations.size());
                    return {it->second, fresh};
                }
                auto [it, fresh] = authoritative.emplace(native_ptr, populations.size());
                return {it->second, fresh};
            }();
            if (inserted) {
                auto definitions_ptr = memory::make_shared<CUnknownPropertySet>();
                definitions_ptr->m_className =
                    data_ptr->m_unknownClassName
                        ? std::string_view(*data_ptr->m_unknownClassName)
                        : std::string_view(native_ptr->name().m_programmatic);
                definitions_ptr->m_nativeClass = data_ptr->m_unknownClassName
                                                     ? data_ptr->m_unknownBase
                                                     : CClassReference(native_ptr);
                definitions_ptr->m_bUnresolvedClass = data_ptr->m_unknownClassName.has_value();
                definitions_ptr->m_format = data_ptr->m_format;
                populations.push_back({definitions_ptr, nullptr, {}, {}, {}});
                m_unknown_property_sets.push_back(definitions_ptr);
            }
            auto& population = populations[index];
            auto& definitions = *population.m_pDefinitions;
            if (definitions.m_nativeClass.get() != native_ptr ||
                definitions.m_format != data_ptr->m_format)
                throw CLegacyException("inconsistent unknown class population: " +
                                       std::string(definitions.m_className));
            for (auto& property : data_ptr->m_properties) {
                auto [it, fresh] =
                    population.m_fields.emplace(property.m_key, definitions.m_properties.size());
                if (fresh) {
                    definitions.m_properties.push_back({property.m_key, 0, required_property, {}});
                    if (infer_bool)
                        population.m_samples.emplace_back();
                }
                auto& description = definitions.m_properties[it->second];
                ++description.m_observedInstances;
                if (asset_bool)
                    observe_field(description, property);
                if (infer_bool)
                    population.m_samples[it->second].push_back(&property);
            }
            if (definitions.m_bUnresolvedClass)
                ++definitions.m_instanceCount;
            population.m_members.push_back(data_ptr);
        }
        // Include authoritative instances with no opaque fields in denominators,
        // without allocating empty GenericData or altering their serialization.
        for (auto& node : m_nodes)
            if (!node->m_pGeneric || !node->m_pGeneric->m_unknownClassName)
                if (auto it = authoritative.find(&node->GetClassInfo()); it != authoritative.end())
                    ++populations[it->second].m_pDefinitions->m_instanceCount;
        return populations;
    }
    static void attachMetadata(Populations& populations, const CFormat& f, const CContext& c,
                               const memory::Vector<memory::String>& required_class,
                               ClassDefinitions& m_unknown_classes) {
        // A format may have captured its descriptor metadata separately from
        // object bodies. Retain raw samples and validate the known keys without
        // publishing authoritative definitions or inventing absent defaults.
        auto metadata_budget = c.limits().m_maxGraphBytes;
        for (auto& population : populations) {
            auto& definition = *population.m_pDefinitions;
            if (definition.m_bUnresolvedClass) {
                auto captured = recover_metadata(definition, nullptr, f, c, metadata_budget);
                auto missing = required_class;
                account_metadata(missing, captured);
                population.m_pUnknown = legacy_result_value(CUnknownClass::tryCreate(
                    population.m_pDefinitions, std::move(missing), std::move(captured)));
                m_unknown_classes.push_back(population.m_pUnknown);
            }
            for (auto& property : definition.m_properties) {
                property.m_metadata =
                    recover_metadata(definition, &property, f, c, metadata_budget);
                account_metadata(property.m_missingRequiredMetadata, property.m_metadata);
            }
        }
    }
    static void proveProperty(CUnknownPropertySet& definitions, CUnknownProperty& property,
                              const memory::Vector<CGenericProperty*>& samples, const CFormat& f,
                              const CContext& c, const CContext& probe) {
        if (std::any_of(samples.begin(), samples.end(), [](const auto* sample_ptr) {
                return sample_ptr->m_pOverrideNative != nullptr;
            }))
            return;
        auto candidates = c.policy().m_unknownPropertyCandidates(definitions, property, f);
        if (candidates.size() > c.limits().m_maxCollection)
            throw CLegacyException("unknown property candidate limit exceeded");
        for (auto& type : candidates)
            if (!type || !value_candidate(*type, c.limits().m_maxDepth))
                throw std::invalid_argument("invalid unknown property type candidate");
        for (auto& type : candidates) {
            memory::Vector<std::shared_ptr<const CFallbackValue>> staged;
            if (c.policy().m_bPromoteUnknownProperties)
                staged.reserve(samples.size());
            bool matches_bool = true;
            for (auto* sample_ptr : samples) {
                auto value_ptr = decode_candidate(type, sample_ptr->m_value, f, probe);
                if (!value_ptr) {
                    matches_bool = false;
                    break;
                }
                if (c.policy().m_bPromoteUnknownProperties)
                    staged.push_back(std::move(value_ptr));
            }
            if (!matches_bool)
                continue;
            if (c.policy().m_bPromoteUnknownProperties) {
                // All samples were staged and proved before publishing any.
                for (std::size_t j = 0; j < samples.size(); ++j)
                    samples[j]->m_pPromoted = std::move(staged[j]);
            }
            property.m_pSuggestedType = type;
            break;
        }
    }
    static void inferProperties(Populations& populations, const CFormat& f, const CContext& c) {
        // Probe values without graph identities, resolvers or definition loaders.
        auto probe = detail::value_probe_context(c);
        for (auto& population : populations) {
            auto& definitions = *population.m_pDefinitions;
            for (std::size_t i = 0; i < definitions.m_properties.size(); ++i)
                proveProperty(definitions, definitions.m_properties[i], population.m_samples[i], f,
                              c, probe);
        }
    }
    static void publishDefinitions(const Populations& populations) {
        // Publish only complete snapshots. The reconstructed population has not escaped its reader.
        for (auto& population : populations)
            for (auto* data_ptr : population.m_members) {
                data_ptr->m_pUnknownDefinitions = population.m_pDefinitions;
                data_ptr->m_pUnknownClass = population.m_pUnknown;
            }
    }

public:
    template <class Roots>
    static void
    finalize(const Roots& owned, const CFormat& f, const CContext& c,
             memory::Vector<std::shared_ptr<const CUnknownClass>>& m_unknown_classes,
             memory::Vector<std::shared_ptr<const CUnknownPropertySet>>& m_unknown_property_sets) {
        if (c.unknownClasses() != UnknownClassPolicy::PRESERVE &&
            c.unknownFields() != UnknownFieldPolicy::PRESERVE &&
            c.unknownFields() != UnknownFieldPolicy::DELEGATE &&
            std::none_of(owned.begin(), owned.end(),
                         [](const auto& node) { return rootPointer(node)->genericData(); }))
            return;
        PopulationNodes m_nodes;
        PopulationSeen seen;
        for (auto& node : owned)
            if (seen.insert(rootPointer(node)).second)
                m_nodes.push_back(rootPointer(node));
        for (auto& node : owned)
            collectFields(*rootPointer(node), c, c.limits().m_maxDepth, m_nodes, seen);
        if (std::none_of(m_nodes.begin(), m_nodes.end(),
                         [](const auto& node) { return node->genericData(); }))
            return;
        const bool infer_bool = c.policy().m_unknownPropertyCandidates &&
                                f.m_pCompleteGenericValue && f.m_pCandidateValueEquivalent;
        memory::Vector<memory::String> required_class, required_property;
        for (auto& definition : metadata_schema().definitions()) {
            if (!definition.m_bRequired)
                continue;
            if (metadata_applies(definition.m_target, MetadataTarget::CLASS_DEFINITION))
                required_class.push_back(definition.m_name.m_programmatic);
            if (metadata_applies(definition.m_target, MetadataTarget::PROPERTY))
                required_property.push_back(definition.m_name.m_programmatic);
        }
        auto populations =
            collectPopulations(m_nodes, infer_bool, bool(c.knowledge().m_pAssetContext),
                               required_property, m_unknown_property_sets);
        attachMetadata(populations, f, c, required_class, m_unknown_classes);
        if (infer_bool)
            inferProperties(populations, f, c);
        if (c.knowledge().m_pAssetContext && infer_bool) {
            for (auto& population : populations) {
                for (std::size_t i = 0; i < population.m_pDefinitions->m_properties.size(); ++i) {
                    auto& property = population.m_pDefinitions->m_properties[i];
                    property.m_alternateTypes.clear();
                    property.m_bOpaqueObserved = false;
                    for (const auto* sample_ptr : population.m_samples[i])
                        observe_field(property, *sample_ptr);
                }
            }
        }
        for (const auto& population : populations)
            c.retainObservation(population.m_pDefinitions);
        publishDefinitions(populations);
    }
};
} // namespace lo6rs::serialization::detail
