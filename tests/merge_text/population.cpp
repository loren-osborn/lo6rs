#include "fixture.hpp"

void population() {
    const auto& f = format<MergeText>();
    const auto missing = missing_document();
    const auto forest = unknown_root + missing;
    auto hinted = preserve_classes();
    hinted.unknown_base_for = [](std::string_view name) -> const CClassInfo* {
        return name == "Missing" ? &Leaf::static_class_info() : nullptr;
    };
    // Population evidence spans all owning roots and descendants, including
    // unresolved instances that have no opaque fields of their own.
    auto inferred = hinted;
    inferred.promote_unknown_properties = true;
    auto text_type = string_type();
    inferred.unknown_property_candidates = [=](const CUnknownPropertySet&,
                                               const CUnknownProperty&, const Format&) {
        return memory::Vector<TypePtr>{text_type};
    };
    std::istringstream population_input(forest);
    auto population = read_tree_section(population_input, forest.size(), f, inferred);
    auto* first = population[0]->generic_data();
    auto nested = std::dynamic_pointer_cast<Root>(population[1])->children[1];
    auto* second = nested->generic_data();
    CHECK(first && second && first->unknown_class && first->unknown_definitions);
    CHECK(first->unknown_class == second->unknown_class);
    CHECK(first->unknown_definitions == second->unknown_definitions);
    CHECK(first->unknown_definitions->instance_count == 2);
    auto label = first->unknown_definitions->find("Label");
    CHECK(label && label->observed_instances == 1 && label->suggested_type == text_type);
    CHECK(second->properties.front().promoted->get<std::string>() == "a");
    CHECK(first->properties.empty());
    const CObject* population_views[] = {population[0].get(), population[1].get()};
    CHECK(encode_tree_section(population_views, f, inferred) == forest);
    editor::Session session;
    session.select(*nested);
    session.edit_promoted("Label", std::string("changed"));
    CHECK(nested->generic_properties()[0].promoted->get<std::string>() == "changed");
    CHECK(session.undo());
    CHECK(encode_tree_section(population_views, f, inferred) == forest);
    auto rejected = inferred;
    rejected.unknown_property_candidates = [](const CUnknownPropertySet&,
                                              const CUnknownProperty&, const Format&) {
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
    known_recovery.unknown_fields = UnknownFieldPolicy::preserve;
    auto integer = integer_type<int>();
    auto floating = float_type<double>();
    known_recovery.unknown_property_candidates = [=](const CUnknownPropertySet&,
                                                     const CUnknownProperty&, const Format&) {
        return memory::Vector<TypePtr>{integer, floating};
    };
    std::istringstream known_input(known_forest);
    auto known_roots = read_tree_section(known_input, known_forest.size(), f, known_recovery);
    auto* known_first = known_roots[0]->generic_data();
    auto* known_second = known_roots[1]->generic_data();
    CHECK(known_first && known_second && !known_first->unknown_class);
    CHECK(known_first->unknown_definitions == known_second->unknown_definitions);
    CHECK(known_first->unknown_definitions->instance_count == 3);
    auto extra = known_first->unknown_definitions->find("Extra");
    CHECK(extra && extra->observed_instances == 2 && extra->suggested_type == floating);
    CHECK(known_first->properties.front().promoted->get<double>() == 12);
    CHECK(known_second->properties.front().promoted->get<double>() == 2.5);
    CHECK(!known_roots[2]->generic_data());
    const CObject* known_views[] = {known_roots[0].get(), known_roots[1].get(),
                                    known_roots[2].get()};
    CHECK(encode_tree_section(known_views, f, known_recovery) == known_forest);
    embedded_population(known_forest, known_recovery, floating);
    auto suggestion_only = known_recovery;
    suggestion_only.promote_unknown_properties = false;
    std::istringstream suggested_input(known_forest);
    auto suggested =
        read_tree_section(suggested_input, known_forest.size(), f, suggestion_only);
    CHECK(suggested[0]->generic_data()->unknown_definitions->find("Extra")->suggested_type ==
          floating);
    CHECK(!suggested[0]->generic_properties().front().promoted);
    auto single = read(missing, inferred);
    auto single_child = std::dynamic_pointer_cast<Root>(single)->children[1];
    CHECK(single_child->generic_data()->unknown_class->name() == "Missing");
    CHECK(single_child->generic_properties().front().promoted->get<std::string>() == "a");
}
