#include "fixture.hpp"

void population() {
    const auto& f = format<MergeText>();
    const auto missing = missing_document();
    const auto forest = unknown_root + missing;
    auto hinted = preserve_classes();
    hinted.m_unknownBaseFor = [](std::string_view name) -> const CClassInfo* {
        return name == "Missing" ? &CLeaf::staticClassInfo() : nullptr;
    };
    // Population evidence spans all owning roots and descendants, including
    // unresolved instances that have no opaque fields of their own.
    auto inferred = hinted;
    inferred.m_bPromoteUnknownProperties = true;
    auto text_type = string_type();
    inferred.m_unknownPropertyCandidates = [=](const CUnknownPropertySet&, const CUnknownProperty&,
                                               const CFormat&) {
        return memory::Vector<TypePtr>{text_type};
    };
    std::istringstream population_input(forest);
    auto population = read_tree_section(population_input, forest.size(), f, inferred);
    auto* first = population[0]->genericData();
    auto nested = std::dynamic_pointer_cast<CRoot>(population[1])->children[1];
    auto* second = nested->genericData();
    CHECK(first && second && first->m_pUnknownClass && first->m_pUnknownDefinitions);
    CHECK(first->m_pUnknownClass == second->m_pUnknownClass);
    CHECK(first->m_pUnknownDefinitions == second->m_pUnknownDefinitions);
    CHECK(first->m_pUnknownDefinitions->m_instanceCount == 2);
    auto label = first->m_pUnknownDefinitions->find("Label");
    CHECK(label && label->m_observedInstances == 1 && label->m_pSuggestedType == text_type);
    CHECK(second->m_properties.front().m_pPromoted->get<std::string>() == "a");
    CHECK(first->m_properties.empty());
    const CObject* population_views[] = {population[0].get(), population[1].get()};
    CHECK(encode_tree_section(population_views, f, inferred) == forest);
    editor::CSession session;
    session.select(*nested);
    session.editPromoted("Label", std::string("changed"));
    CHECK(nested->genericProperties()[0].m_pPromoted->get<std::string>() == "changed");
    CHECK(session.undo());
    CHECK(encode_tree_section(population_views, f, inferred) == forest);
    auto rejected = inferred;
    rejected.m_unknownPropertyCandidates = [](const CUnknownPropertySet&, const CUnknownProperty&,
                                              const CFormat&) {
        return memory::Vector<TypePtr>{nullptr};
    };
    std::istringstream rejected_population(forest);
    THROWS(read_tree_section(rejected_population, forest.size(), f, rejected));
    // Known classes use their authoritative class identity as the population
    // key. Absence contributes to the denominator, not a default sample.
    const std::string known_forest = "\"Leaf\" {\n    \"Value\" = 1;\n    \"Extra\" = 12;\n}\n"
                                     "\"Leaf\" {\n    \"Value\" = 2;\n    \"Extra\" = 2.5;\n}\n"
                                     "\"Leaf\" {\n    \"Value\" = 3;\n}\n";
    auto known_recovery = inferred;
    known_recovery.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    auto integer = integer_type<int>();
    auto floating = float_type<double>();
    known_recovery.m_unknownPropertyCandidates = [=](const CUnknownPropertySet&,
                                                     const CUnknownProperty&, const CFormat&) {
        return memory::Vector<TypePtr>{integer, floating};
    };
    std::istringstream known_input(known_forest);
    auto known_roots = read_tree_section(known_input, known_forest.size(), f, known_recovery);
    auto* known_first = known_roots[0]->genericData();
    auto* known_second = known_roots[1]->genericData();
    CHECK(known_first && known_second && !known_first->m_pUnknownClass);
    CHECK(known_first->m_pUnknownDefinitions == known_second->m_pUnknownDefinitions);
    CHECK(known_first->m_pUnknownDefinitions->m_instanceCount == 3);
    auto extra = known_first->m_pUnknownDefinitions->find("Extra");
    CHECK(extra && extra->m_observedInstances == 2 && extra->m_pSuggestedType == floating);
    CHECK(known_first->m_properties.front().m_pPromoted->get<double>() == 12);
    CHECK(known_second->m_properties.front().m_pPromoted->get<double>() == 2.5);
    CHECK(!known_roots[2]->genericData());
    const CObject* known_views[] = {known_roots[0].get(), known_roots[1].get(),
                                    known_roots[2].get()};
    CHECK(encode_tree_section(known_views, f, known_recovery) == known_forest);
    embedded_population(known_forest, known_recovery, floating);
    auto suggestion_only = known_recovery;
    suggestion_only.m_bPromoteUnknownProperties = false;
    std::istringstream suggested_input(known_forest);
    auto suggested = read_tree_section(suggested_input, known_forest.size(), f, suggestion_only);
    CHECK(suggested[0]->genericData()->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType ==
          floating);
    CHECK(!suggested[0]->genericProperties().front().m_pPromoted);
    auto single = read(missing, inferred);
    auto single_child = std::dynamic_pointer_cast<CRoot>(single)->children[1];
    CHECK(single_child->genericData()->m_pUnknownClass->name() == "Missing");
    CHECK(single_child->genericProperties().front().m_pPromoted->get<std::string>() == "a");
}
