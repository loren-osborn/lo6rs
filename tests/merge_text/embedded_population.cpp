#include "fixture.hpp"

void embedded_population(const std::string& known_forest, const CContext& known_recovery,
                         const TypePtr& floating) {
    const auto& f = format<CText>();
    const auto& legacy = format<CLegacyText>();
    // Embedded values move through staged native assignments; population
    // evidence must be attached to their final locations, not scratch values.
    CEmbeddedRoot embedded;
    embedded.m_single.m_value = 41;
    embedded.m_nested.resize(3);
    embedded.m_nested[0].emplace().m_value = 42;
    embedded.m_nested[2].emplace().m_value = 43;
    auto add_extra = [](std::string bytes) {
        for (auto [value, extra] : {std::pair{41, "12"}, std::pair{42, "2.5"}}) {
            const auto field = "\"Value\" = " + std::to_string(value) + ";";
            const auto at = bytes.find(field);
            LO6RS_TEST_CHECK(at != std::string::npos);
            bytes.insert(at + field.size(), " \"Extra\" = " + std::string(extra) + ";");
        }
        return bytes;
    };
    auto check_embedded = [&](CEmbeddedRoot& result, std::size_t count = 4) {
        LO6RS_TEST_CHECK(result.m_single.genericData());
        LO6RS_TEST_CHECK(result.m_nested[0]->genericData());
        auto definitions_ptr = result.m_single.genericData()->m_pUnknownDefinitions;
        LO6RS_TEST_CHECK(definitions_ptr &&
                         definitions_ptr ==
                             result.m_nested[0]->genericData()->m_pUnknownDefinitions);
        LO6RS_TEST_CHECK(definitions_ptr->m_instanceCount == count);
        auto inferred_extra_ptr = definitions_ptr->find("Extra");
        LO6RS_TEST_CHECK(inferred_extra_ptr && inferred_extra_ptr->m_observedInstances == 2 &&
                         inferred_extra_ptr->m_pSuggestedType == floating);
        LO6RS_TEST_CHECK(result.m_single.genericProperties()[0].m_pPromoted->get<double>() == 12);
        LO6RS_TEST_CHECK(result.m_nested[0]->genericProperties()[0].m_pPromoted->get<double>() ==
                         2.5);
        LO6RS_TEST_CHECK(!result.m_nested[1] && !result.m_nested[2]->genericData());
        LO6RS_TEST_CHECK(!result.m_omitted.genericData());
    };
    std::ostringstream embedded_output;
    write_tree(embedded_output, embedded, f);
    auto embedded_bytes = add_extra(embedded_output.str());
    LO6RS_TEST_THROWS(read(embedded_bytes));
    auto embedded_result_ptr =
        std::dynamic_pointer_cast<CEmbeddedRoot>(read(embedded_bytes, known_recovery));
    LO6RS_TEST_CHECK(embedded_result_ptr);
    check_embedded(*embedded_result_ptr);
    // Direct reflected reads must aggregate the same final locations, not
    // create unrelated definitions while decoding temporary nested values.
    std::ostringstream direct_output;
    write_object(direct_output, embedded, f);
    const auto direct_bytes = add_extra(direct_output.str());
    CEmbeddedRoot direct;
    std::istringstream direct_input(direct_bytes);
    read_object(direct_input, direct, f, known_recovery);
    check_embedded(direct);
    auto direct_definitions_ptr = direct.m_single.genericData()->m_pUnknownDefinitions;
    std::ostringstream direct_before;
    write_object(direct_before, direct, f, known_recovery);
    auto callback_failure = known_recovery;
    callback_failure.policy().m_unknownPropertyCandidates = [](const auto&, const auto&,
                                                      const auto&) -> memory::Vector<TypePtr> {
        throw std::runtime_error("candidate policy failure");
    };
    auto changed_bytes = direct_bytes;
    auto changed = changed_bytes.find("41;");
    LO6RS_TEST_CHECK(changed != std::string::npos);
    changed_bytes.replace(changed, 3, "91;");
    std::istringstream invalid_direct(changed_bytes);
    LO6RS_TEST_THROWS(read_object(invalid_direct, direct, f, callback_failure));
    LO6RS_TEST_CHECK(direct.m_single.m_value == 41);
    LO6RS_TEST_CHECK(direct.m_single.genericData()->m_pUnknownDefinitions ==
                     direct_definitions_ptr);
    check_embedded(direct);
    std::ostringstream direct_after;
    write_object(direct_after, direct, f, known_recovery);
    LO6RS_TEST_CHECK(direct_after.str() == direct_before.str());
    std::ostringstream graph_output;
    write_graph(graph_output, embedded, f);
    std::istringstream graph_input(add_extra(graph_output.str()));
    auto embedded_graph = read_graph(graph_input, f, known_recovery);
    check_embedded(dynamic_cast<CEmbeddedRoot&>(embedded_graph.at(0)));
    std::ostringstream legacy_embedded_output;
    write_graph(legacy_embedded_output, embedded, legacy);
    std::istringstream legacy_embedded_input(add_extra(legacy_embedded_output.str()));
    auto legacy_embedded_graph = read_graph(legacy_embedded_input, legacy, known_recovery);
    check_embedded(dynamic_cast<CEmbeddedRoot&>(legacy_embedded_graph.at(0)));
    auto partial = known_recovery;
    partial.select(CEmbeddedRoot::staticClassInfo(), "partial");
    std::ostringstream partial_output;
    write_tree(partial_output, embedded, f, partial);
    auto partial_root_ptr =
        std::dynamic_pointer_cast<CEmbeddedRoot>(read(add_extra(partial_output.str()), partial));
    LO6RS_TEST_CHECK(partial_root_ptr);
    check_embedded(*partial_root_ptr, 3);
    // Separate owning and inline occurrences of the same class belong to
    // one population. Their original lexical values survive typed undo.
    auto mixed_forest = known_forest + embedded_bytes;
    std::istringstream mixed_input(mixed_forest);
    auto mixed = read_tree_section(mixed_input, mixed_forest.size(), f, known_recovery);
    auto& inline_root = dynamic_cast<CEmbeddedRoot&>(*mixed.back());
    auto shared_definitions_ptr = inline_root.m_single.genericData()->m_pUnknownDefinitions;
    LO6RS_TEST_CHECK(shared_definitions_ptr == mixed.front()->genericData()->m_pUnknownDefinitions);
    LO6RS_TEST_CHECK(shared_definitions_ptr->m_instanceCount == 7);
    LO6RS_TEST_CHECK(shared_definitions_ptr->find("Extra")->m_observedInstances == 4);
    auto original_value = inline_root.m_single.genericProperties().front();
    editor::CSession inline_editor;
    inline_editor.select(inline_root.m_single);
    inline_editor.editPromoted("Extra", 3.5);
    LO6RS_TEST_CHECK(inline_root.m_single.genericProperties().front().m_pPromoted->get<double>() ==
                     3.5);
    LO6RS_TEST_CHECK(inline_editor.undo());
    LO6RS_TEST_CHECK(inline_root.m_single.genericProperties().front() == original_value);
    CEmbeddedRoot inline_copy = inline_root;
    LO6RS_TEST_CHECK(inline_copy.m_single.genericData()->m_pUnknownDefinitions ==
                     shared_definitions_ptr);
    inline_editor.select(inline_copy.m_single);
    inline_editor.editPromoted("Extra", 4.5);
    LO6RS_TEST_CHECK(inline_root.m_single.genericProperties().front().m_pPromoted->get<double>() ==
                     12);
}
