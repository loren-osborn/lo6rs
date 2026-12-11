#include "fixture.hpp"

void population() {
    const auto& f = format<CText>();
    const auto missing = missing_document();
    const auto forest = UNKNOWN_ROOT + missing;
    auto hinted = preserve_classes();
    hinted.policy().m_unknownBaseFor = [](std::string_view name) -> const CClassInfo* {
        return name == "Missing" ? &CLeaf::staticClassInfo() : nullptr;
    };
    // Population evidence spans all owning roots and descendants, including
    // unresolved instances that have no opaque fields of their own.
    auto inferred = hinted;
    inferred.policy().m_bPromoteUnknownProperties = true;
    auto text_type_ptr = string_type();
    inferred.policy().m_unknownPropertyCandidates = [=](const CUnknownPropertySet&, const CUnknownProperty&,
                                               const CFormat&) {
        return memory::Vector<TypePtr>{text_type_ptr};
    };
    std::istringstream population_input(forest);
    auto population = read_tree_section(population_input, forest.size(), f, inferred);
    auto* first_ptr = population[0]->genericData();
    auto nested_ptr = std::dynamic_pointer_cast<CRoot>(population[1])->m_children[1];
    auto* second_ptr = nested_ptr->genericData();
    LO6RS_TEST_CHECK(first_ptr && second_ptr && first_ptr->m_pUnknownClass &&
                     first_ptr->m_pUnknownDefinitions);
    LO6RS_TEST_CHECK(first_ptr->m_pUnknownClass == second_ptr->m_pUnknownClass);
    LO6RS_TEST_CHECK(first_ptr->m_pUnknownDefinitions == second_ptr->m_pUnknownDefinitions);
    LO6RS_TEST_CHECK(first_ptr->m_pUnknownDefinitions->m_instanceCount == 2);
    auto label_ptr = first_ptr->m_pUnknownDefinitions->find("Label");
    LO6RS_TEST_CHECK(label_ptr && label_ptr->m_observedInstances == 1 &&
                     label_ptr->m_pSuggestedType == text_type_ptr);
    LO6RS_TEST_CHECK(second_ptr->m_properties.front().m_pPromoted->get<std::string>() == "a");
    LO6RS_TEST_CHECK(first_ptr->m_properties.empty());
    const CObject* population_views[] = {population[0].get(), population[1].get()};
    LO6RS_TEST_CHECK(encode_tree_section(population_views, f, inferred) == forest);
    editor::CSession session;
    session.select(*nested_ptr);
    session.editPromoted("Label", std::string("changed"));
    LO6RS_TEST_CHECK(nested_ptr->genericProperties()[0].m_pPromoted->get<std::string>() ==
                     "changed");
    LO6RS_TEST_CHECK(session.undo());
    LO6RS_TEST_CHECK(encode_tree_section(population_views, f, inferred) == forest);
    auto rejected = inferred;
    rejected.policy().m_unknownPropertyCandidates = [](const CUnknownPropertySet&, const CUnknownProperty&,
                                              const CFormat&) {
        return memory::Vector<TypePtr>{nullptr};
    };
    std::istringstream rejected_population(forest);
    LO6RS_TEST_THROWS(read_tree_section(rejected_population, forest.size(), f, rejected));
    // Known classes use their authoritative class identity as the population
    // key. Absence contributes to the denominator, not a default sample.
    const std::string known_forest = "\"Leaf\" {\n    \"Value\" = 1;\n    \"Extra\" = 12;\n}\n"
                                     "\"Leaf\" {\n    \"Value\" = 2;\n    \"Extra\" = 2.5;\n}\n"
                                     "\"Leaf\" {\n    \"Value\" = 3;\n}\n";
    auto known_recovery = inferred;
    known_recovery.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    auto integer_ptr = integer_type<int>();
    auto floating_ptr = float_type<double>();
    known_recovery.policy().m_unknownPropertyCandidates = [=](const CUnknownPropertySet&,
                                                     const CUnknownProperty&, const CFormat&) {
        return memory::Vector<TypePtr>{integer_ptr, floating_ptr};
    };
    std::istringstream known_input(known_forest);
    auto known_roots = read_tree_section(known_input, known_forest.size(), f, known_recovery);
    auto* known_first_ptr = known_roots[0]->genericData();
    auto* known_second_ptr = known_roots[1]->genericData();
    LO6RS_TEST_CHECK(known_first_ptr && known_second_ptr && !known_first_ptr->m_pUnknownClass);
    LO6RS_TEST_CHECK(known_first_ptr->m_pUnknownDefinitions ==
                     known_second_ptr->m_pUnknownDefinitions);
    LO6RS_TEST_CHECK(known_first_ptr->m_pUnknownDefinitions->m_instanceCount == 3);
    auto extra_ptr = known_first_ptr->m_pUnknownDefinitions->find("Extra");
    LO6RS_TEST_CHECK(extra_ptr && extra_ptr->m_observedInstances == 2 &&
                     extra_ptr->m_pSuggestedType == floating_ptr);
    LO6RS_TEST_CHECK(known_first_ptr->m_properties.front().m_pPromoted->get<double>() == 12);
    LO6RS_TEST_CHECK(known_second_ptr->m_properties.front().m_pPromoted->get<double>() == 2.5);
    LO6RS_TEST_CHECK(!known_roots[2]->genericData());
    const CObject* known_views[] = {known_roots[0].get(), known_roots[1].get(),
                                    known_roots[2].get()};
    LO6RS_TEST_CHECK(encode_tree_section(known_views, f, known_recovery) == known_forest);
    embedded_population(known_forest, known_recovery, floating_ptr);
    auto suggestion_only = known_recovery;
    suggestion_only.policy().m_bPromoteUnknownProperties = false;
    std::istringstream suggested_input(known_forest);
    auto suggested = read_tree_section(suggested_input, known_forest.size(), f, suggestion_only);
    LO6RS_TEST_CHECK(
        suggested[0]->genericData()->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType ==
        floating_ptr);
    LO6RS_TEST_CHECK(!suggested[0]->genericProperties().front().m_pPromoted);
    auto single_ptr = read(missing, inferred);
    auto single_child_ptr = std::dynamic_pointer_cast<CRoot>(single_ptr)->m_children[1];
    LO6RS_TEST_CHECK(single_child_ptr->genericData()->m_pUnknownClass->name() == "Missing");
    LO6RS_TEST_CHECK(
        single_child_ptr->genericProperties().front().m_pPromoted->get<std::string>() == "a");
}
