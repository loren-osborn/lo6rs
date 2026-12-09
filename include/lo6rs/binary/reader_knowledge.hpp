/** @file
 * @brief Static reader knowledge for a validated Binary section plan.
 */
#pragma once
#include <lo6rs/binary/plan.hpp>
#include <lo6rs/stream/knowledge.hpp>

namespace lo6rs::serialization::binary_detail {
/// Describe prerequisites and evidence without creating document session state.
inline CKnowledgePlan reader_knowledge(const CBinaryConfiguration& configuration,
                                       const CSectionLayout& layout) {
    const auto exact = [](KnowledgeKind kind, std::string scope) {
        return CKnowledgeFact{{kind, std::move(scope)}, KnowledgeFidelity::EXACT};
    };
    const auto schema = exact(KnowledgeKind::CLASS_SCHEMA, "document classes");
    const auto keys = exact(KnowledgeKind::ORDERED_KEYS, "document classes");
    std::vector<CKnowledgeStep> steps;
    for (const auto index : layout.m_plan.readOrder()) {
        const auto& section = layout.m_plan.sections()[index];
        CKnowledgeStep step;
        step.m_id = section.m_name;
        for (const auto& dependency : section.m_readDependencies)
            step.m_requires.push_back(exact(KnowledgeKind::SECTION_STATE, dependency));
        step.m_provides.push_back(exact(KnowledgeKind::SECTION_STATE, section.m_name));
        if (section.m_name == "strings") {
            const auto strings = exact(KnowledgeKind::STRING_DICTIONARY, "document strings");
            if (configuration.m_externalStrings) {
                step.m_requires.push_back(strings);
                step.m_verifies.push_back(strings.m_key);
            } else
                step.m_provides.push_back(strings);
        } else if (section.m_name == "classes") {
            if (configuration.m_schemas == BinarySchemaSource::EMBEDDED) {
                if (configuration.m_externalClasses)
                    step.m_requires.push_back(schema);
                else
                    step.m_provides.push_back(schema);
                step.m_provides.push_back(keys);
                const auto vocabulary =
                    exact(KnowledgeKind::DYNAMIC_VOCABULARY, "document dynamic types");
                step.m_provides.push_back(vocabulary);
                if (configuration.m_pDynamicVocabularyDigest)
                    step.m_verifies.push_back(vocabulary.m_key);
                if (configuration.m_pClassDictionaryDigest)
                    step.m_verifies.push_back(schema.m_key);
                if (configuration.m_pClassDescriptionDigest)
                    step.m_verifies.push_back(
                        {KnowledgeKind::CLASS_SCHEMA, "individual document classes"});
            } else {
                step.m_identifies.push_back(
                    {KnowledgeKind::CLASS_SCHEMA, "individual document classes"});
            }
        } else if (section.m_name == "objects") {
            // Actual reconstruction starts after all section states have
            // been decoded, including unrelated custom sections.
            for (const auto& prerequisite : layout.m_plan.sections()) {
                if (prerequisite.m_name != "objects" &&
                    std::find(section.m_readDependencies.begin(),
                              section.m_readDependencies.end(),
                              prerequisite.m_name) == section.m_readDependencies.end())
                    step.m_requires.push_back(
                        exact(KnowledgeKind::SECTION_STATE, prerequisite.m_name));
            }
            step.m_requires.push_back(schema);
            // External class descriptions contain the ordered property layout.
            if (configuration.m_schemas != BinarySchemaSource::EMBEDDED)
                step.m_provides.push_back(keys);
            else
                step.m_requires.push_back(keys);
            // A version comparison checks only the version token, not the
            // content of the class description.
            if (configuration.m_schemas == BinarySchemaSource::VERSIONED_EXTERNAL)
                step.m_verifies.push_back({KnowledgeKind::CLASS_VERSION, "document classes"});
            if (configuration.m_schemas != BinarySchemaSource::EMBEDDED &&
                configuration.m_pClassDescriptionDigest)
                step.m_verifies.push_back(
                    {KnowledgeKind::CLASS_SCHEMA, "individual document classes"});
        }
        const auto slot = layout.m_slots[index];
        if (slot >= 3) {
            const auto knowledge = configuration.m_extraSections[slot - 3]->readerKnowledge();
            step.m_requires.insert(step.m_requires.end(), knowledge.m_requires.begin(),
                                   knowledge.m_requires.end());
            step.m_provides.insert(step.m_provides.end(), knowledge.m_provides.begin(),
                                   knowledge.m_provides.end());
            step.m_identifies = knowledge.m_identifies;
            step.m_verifies = knowledge.m_verifies;
        }
        steps.push_back(std::move(step));
    }
    return CKnowledgePlan(std::move(steps));
}
} // namespace lo6rs::serialization::binary_detail
