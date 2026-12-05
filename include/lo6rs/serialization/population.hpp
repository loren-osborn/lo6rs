/** @file
 * @brief Recovery populations, inline storage discovery and immutable definition snapshots.
 */
#pragma once
#include <lo6rs/serialization/recovered_metadata.hpp>
#include <lo6rs/serialization/field_selection.hpp>

namespace lo6rs::serialization::detail {
/// Builds shared immutable recovery definitions from final native storage.
/// Its access to private object state is limited to recovery population discovery.
class CUnknownPopulationBuilder {
    // Native inline values may have been moved or copied by staged setters.
    // Walk final reflected storage, never pointers to temporary codec values.
    static bool contains_inline(const CType& type, std::size_t depth) {
        if (!depth)
            return false;
        if (type.kind() == TypeKind::OBJECT)
            return true;
        if (type.kind() == TypeKind::ASSOCIATIVE)
            return depth > 2 && contains_inline(*type.mappedType(), depth - 2);
        if (type.kind() != TypeKind::ARRAY && type.kind() != TypeKind::SEQUENCE &&
            type.kind() != TypeKind::OPTIONAL)
            return false;
        auto pElement = type.elementType();
        return pElement && contains_inline(*pElement, depth - 1);
    }
    using PopulationNodes = memory::Vector<CObject*>;
    using PopulationSeen = memory::UnorderedSet<const CObject*>;
    static void collect_value(const CType& type, void* address, const CContext& c, std::size_t depth,
                              PopulationNodes& nodes, PopulationSeen& seen) {
        if (!contains_inline(type, depth))
            return;
        if (type.kind() == TypeKind::OBJECT) {
            // The address originates in a mutable reflected property or element.
            auto* pObject = const_cast<CObject*>(type.objectTarget(address));
            if (pObject && seen.insert(pObject).second) {
                nodes.push_back(pObject);
                collect_fields(*pObject, c, depth - 1, nodes, seen);
            }
            return;
        }
        if (type.kind() == TypeKind::ASSOCIATIVE) {
            type.visitMappedValues(address, [&](void* pValue) {
                collect_value(*type.mappedType(), pValue, c, depth - 2, nodes, seen);
            });
            return;
        }
        auto n = type.elementCount(address);
        for (std::size_t i = 0; i < n; ++i)
            collect_value(*type.elementType(), type.elementAddress(address, i), c, depth - 1,
                          nodes, seen);
    }
    static void collect_fields(CObject& object, const CContext& c, std::size_t depth,
                               PopulationNodes& nodes, PopulationSeen& seen) {
        if (!depth)
            return;
        auto pData = object.genericData();
        for (auto& field : detail::fields(object.classInfo(), c)) {
            // Custom adapters need not represent a native member. Omitted fields
            // of a placeholder are defaults, not instances from the document.
            if (!field.property || (pData && pData->unknown_class_name &&
                                    std::find(pData->order.begin(), pData->order.end(), field.name) ==
                                        pData->order.end()))
                continue;
            auto& type = field.property->type();
            if (contains_inline(type, depth))
                collect_value(type, field.property->address(object), c, depth, nodes, seen);
        }
        if (object.m_pDynamic)
            for (auto& entry : object.m_pDynamic->m_entries)
                collect_value(entry.value.type(), const_cast<void*>(entry.value.address()), c,
                              depth, nodes, seen);
    }
    static CObject* root_pointer(CObject* pNode) noexcept {
        return pNode;
    }
    static CObject* root_pointer(const std::shared_ptr<CObject>& node) noexcept {
        return node.get();
    }

    struct CPopulation {
        std::shared_ptr<CUnknownPropertySet> definitions;
        std::shared_ptr<const CUnknownClass> unknown;
        memory::UnorderedMap<std::string_view, std::size_t> fields;
        memory::Vector<CGenericData*> members;
        memory::Vector<memory::Vector<CGenericProperty*>> samples;
    };
    using Populations = memory::Vector<CPopulation>;
    using ClassDefinitions = memory::Vector<std::shared_ptr<const CUnknownClass>>;
    using PropertyDefinitions = memory::Vector<std::shared_ptr<const CUnknownPropertySet>>;

    static Populations collect_populations(const PopulationNodes& m_nodes, bool infer,
                                           const memory::Vector<memory::String>& required_property,
                                           PropertyDefinitions& m_unknown_property_sets) {
        memory::Vector<CPopulation> populations;
        memory::UnorderedMap<std::string_view, std::size_t> unresolved;
        memory::UnorderedMap<const CClassInfo*, std::size_t> authoritative;
        // Establish populations only for classes with retained recovery evidence.
        // The key views refer to stable per-instance values, not the growing catalog.
        for (auto& node : m_nodes) {
            auto pData = node->m_pGeneric.get();
            if (!pData)
                continue;
            const auto* pNative =
                pData->unknown_class_name ? pData->unknown_base : &node->classInfo();
            auto [index, inserted] = [&]() -> std::pair<std::size_t, bool> {
                if (pData->unknown_class_name) {
                    auto [it, fresh] =
                        unresolved.emplace(*pData->unknown_class_name, populations.size());
                    return {it->second, fresh};
                }
                auto [it, fresh] = authoritative.emplace(pNative, populations.size());
                return {it->second, fresh};
            }();
            if (inserted) {
                auto definitions = memory::make_shared<CUnknownPropertySet>();
                definitions->class_name = pData->unknown_class_name
                                              ? std::string_view(*pData->unknown_class_name)
                                              : std::string_view(pNative->name().programmatic);
                definitions->native_class = pNative;
                definitions->unresolved_class = pData->unknown_class_name.has_value();
                definitions->format = pData->format;
                populations.push_back({definitions, nullptr, {}, {}, {}});
                m_unknown_property_sets.push_back(definitions);
            }
            auto& population = populations[index];
            auto& definitions = *population.definitions;
            if (definitions.native_class != pNative || definitions.format != pData->format)
                throw CError("inconsistent unknown class population: " +
                            std::string(definitions.class_name));
            for (auto& property : pData->properties) {
                auto [it, fresh] =
                    population.fields.emplace(property.key, definitions.properties.size());
                if (fresh) {
                    definitions.properties.push_back({property.key, 0, required_property, {}});
                    if (infer)
                        population.samples.emplace_back();
                }
                ++definitions.properties[it->second].observed_instances;
                if (infer)
                    population.samples[it->second].push_back(&property);
            }
            if (definitions.unresolved_class)
                ++definitions.instance_count;
            population.members.push_back(pData);
        }
        // Include authoritative instances with no opaque fields in denominators,
        // without allocating empty GenericData or altering their serialization.
        for (auto& node : m_nodes)
            if (!node->m_pGeneric || !node->m_pGeneric->unknown_class_name)
                if (auto it = authoritative.find(&node->classInfo()); it != authoritative.end())
                    ++populations[it->second].definitions->instance_count;
        return populations;
    }
    static void attach_metadata(Populations& populations, const CFormat& f, const CContext& c,
                                const memory::Vector<memory::String>& required_class,
                                ClassDefinitions& m_unknown_classes) {
        // A format may have captured its descriptor metadata separately from
        // object bodies. Retain raw samples and validate the known keys without
        // publishing authoritative definitions or inventing absent defaults.
        auto metadata_budget = c.max_graph_bytes;
        for (auto& population : populations) {
            auto& definition = *population.definitions;
            if (definition.unresolved_class) {
                auto captured = recover_metadata(definition, nullptr, f, c, metadata_budget);
                auto missing = required_class;
                account_metadata(missing, captured);
                population.unknown = memory::make_shared<CUnknownClass>(
                    population.definitions, std::move(missing), std::move(captured));
                m_unknown_classes.push_back(population.unknown);
            }
            for (auto& property : definition.properties) {
                property.metadata = recover_metadata(definition, &property, f, c, metadata_budget);
                account_metadata(property.missing_required_metadata, property.metadata);
            }
        }
    }
    static void prove_property(CUnknownPropertySet& definitions, CUnknownProperty& property,
                               const memory::Vector<CGenericProperty*>& samples, const CFormat& f,
                               const CContext& c, const CContext& probe) {
        auto candidates = c.unknown_property_candidates(definitions, property, f);
        if (candidates.size() > c.max_collection)
            throw CError("unknown property candidate limit exceeded");
        for (auto& type : candidates)
            if (!type || !value_candidate(*type, c.max_depth))
                throw std::invalid_argument("invalid unknown property type candidate");
        for (auto& type : candidates) {
            memory::Vector<std::shared_ptr<const CRuntimeValue>> staged;
            if (c.promote_unknown_properties)
                staged.reserve(samples.size());
            bool matches = true;
            for (auto* pSample : samples) {
                auto value = decode_candidate(type, pSample->value, f, probe);
                if (!value) {
                    matches = false;
                    break;
                }
                if (c.promote_unknown_properties)
                    staged.push_back(std::move(value));
            }
            if (!matches)
                continue;
            if (c.promote_unknown_properties) {
                // All samples were staged and proved before publishing any.
                for (std::size_t j = 0; j < samples.size(); ++j)
                    samples[j]->promoted = std::move(staged[j]);
            }
            property.suggested_type = type;
            break;
        }
    }
    static void infer_properties(Populations& populations, const CFormat& f, const CContext& c) {
        // Probe values without graph identities, resolvers or definition loaders.
        auto probe = detail::value_probe_context(c);
        for (auto& population : populations) {
            auto& definitions = *population.definitions;
            for (std::size_t i = 0; i < definitions.properties.size(); ++i)
                prove_property(definitions, definitions.properties[i], population.samples[i], f, c,
                               probe);
        }
    }
    static void publish_definitions(const Populations& populations) {
        // Publish only complete snapshots. The reconstructed population has not escaped its reader.
        for (auto& population : populations)
            for (auto* pData : population.members) {
                pData->unknown_definitions = population.definitions;
                pData->unknown_class = population.unknown;
            }
    }

public:
    template <class Roots>
    static void
    finalize(const Roots& owned, const CFormat& f, const CContext& c,
             memory::Vector<std::shared_ptr<const CUnknownClass>>& m_unknown_classes,
             memory::Vector<std::shared_ptr<const CUnknownPropertySet>>& m_unknown_property_sets) {
        if (c.unknown_classes != UnknownClassPolicy::PRESERVE &&
            c.unknown_fields != UnknownFieldPolicy::PRESERVE &&
            c.unknown_fields != UnknownFieldPolicy::DELEGATE &&
            std::none_of(owned.begin(), owned.end(),
                         [](const auto& node) { return root_pointer(node)->genericData(); }))
            return;
        PopulationNodes m_nodes;
        PopulationSeen seen;
        for (auto& node : owned)
            if (seen.insert(root_pointer(node)).second)
                m_nodes.push_back(root_pointer(node));
        for (auto& node : owned)
            collect_fields(*root_pointer(node), c, c.max_depth, m_nodes, seen);
        if (std::none_of(m_nodes.begin(), m_nodes.end(),
                         [](const auto& node) { return node->genericData(); }))
            return;
        const bool infer = c.unknown_property_candidates && f.complete_generic_value &&
                           f.candidate_value_equivalent;
        memory::Vector<memory::String> required_class, required_property;
        for (auto& definition : metadata_schema().definitions()) {
            if (!definition.required)
                continue;
            if (metadata_applies(definition.target, MetadataTarget::CLASS_DEFINITION))
                required_class.push_back(definition.name.programmatic);
            if (metadata_applies(definition.target, MetadataTarget::PROPERTY))
                required_property.push_back(definition.name.programmatic);
        }
        auto populations =
            collect_populations(m_nodes, infer, required_property, m_unknown_property_sets);
        attach_metadata(populations, f, c, required_class, m_unknown_classes);
        if (infer)
            infer_properties(populations, f, c);
        publish_definitions(populations);
    }
};
} // namespace lo6rs::serialization::detail
