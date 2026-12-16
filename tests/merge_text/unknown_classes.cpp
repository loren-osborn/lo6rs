#include "fixture.hpp"

void unknown_classes() {
    const auto& f = format<CText>();
    auto wrong = EXPECTED;
    wrong.replace(wrong.find("\"Leaf\""), 6, "\"Root\"");
    LO6RS_TEST_THROWS(read(wrong));
    auto missing = missing_document();
    LO6RS_TEST_THROWS(read(missing));
    auto preserve = preserve_classes();
    auto recovered_ptr = std::dynamic_pointer_cast<CRoot>(read(missing, preserve));
    LO6RS_TEST_CHECK(recovered_ptr && recovered_ptr->m_children.size() == 3);
    auto unknown_ptr = std::dynamic_pointer_cast<CUnknownLeaf>(recovered_ptr->m_children[1]);
    LO6RS_TEST_CHECK(unknown_ptr && unknown_ptr->m_value == 2);
    LO6RS_TEST_CHECK(unknown_ptr->genericData()->m_unknownClassName == "Missing" &&
                     unknown_ptr->genericData()->m_unknownBase.get() ==
                         &CLeaf::GetStaticClassInfo());
    LO6RS_TEST_CHECK(unknown_ptr->genericProperties().size() == 1 &&
                     unknown_ptr->genericProperties()[0].m_key == "Label");
    std::ostringstream recovered_out;
    write_tree(recovered_out, *recovered_ptr, f, preserve);
    LO6RS_TEST_CHECK(recovered_out.str() == missing);
    std::ostringstream strict_out;
    LO6RS_TEST_THROWS(write_tree(strict_out, *recovered_ptr, f));
    LO6RS_TEST_CHECK(strict_out.str().empty());
    std::ostringstream wrong_format;
    LO6RS_TEST_THROWS(write_tree(wrong_format, *recovered_ptr, format<CBinary>(), preserve));
    LO6RS_TEST_CHECK(wrong_format.str().empty());
    CContext historical;
    historical.select(COther::GetStaticClassInfo(), "historical");
    auto authoritative_ptr =
        std::dynamic_pointer_cast<CRoot>(read(recovered_out.str(), historical));
    LO6RS_TEST_CHECK(dynamic_cast<COther&>(*authoritative_ptr->m_children[1]).m_label == "a");
    CContext reject_unknown = preserve;
    reject_unknown.policy().m_allowGraphClass = [](const CClassInfo&) { return true; };
    LO6RS_TEST_THROWS(read(missing, reject_unknown));
    reject_unknown.policy().m_allowUnknownGraphClass = [](std::string_view name,
                                                          const CClassInfo& base) {
        return name == "Missing" && &base == &CLeaf::GetStaticClassInfo();
    };
    LO6RS_TEST_CHECK(read(missing, reject_unknown));
    reject_unknown.policy().m_allowUnknownGraphClass = [](std::string_view, const CClassInfo&) {
        return false;
    };
    LO6RS_TEST_THROWS(read(missing, reject_unknown));
    std::ostringstream denied_unknown;
    LO6RS_TEST_THROWS(write_tree(denied_unknown, *recovered_ptr, f, reject_unknown));
    LO6RS_TEST_CHECK(denied_unknown.str().empty());
    LO6RS_TEST_THROWS(read(missing.substr(0, missing.find("\"Label\"") + 12), preserve));
    LO6RS_TEST_THROWS(read(wrong, preserve));
    const auto forest = UNKNOWN_ROOT + missing;
    std::istringstream ambiguous(forest);
    auto narrowed = read_tree_section(ambiguous, forest.size(), f, preserve);
    LO6RS_TEST_CHECK(narrowed.size() == 2 &&
                     dynamic_cast<CUnknownLeaf&>(*narrowed[0]).m_value == 4);
}

void narrowing() {
    const auto& f = format<CText>();
    auto preserve = preserve_classes();
    const auto missing = missing_document();
    const auto forest = UNKNOWN_ROOT + missing;
    const std::string iterative = R"("Narrow Root" {
    "Broad Leaf" = "Future Leaf" {
        "Value" = 9;
    };
    "Broad Branch" = "Future Branch" {
        "Link" = "Future Leaf" {
            "Value" = 8;
        };
    };
    "Narrow Branch" = "Future Branch" {
        "Link" = "";
    };
})";
    CContext narrowing = preserve;
    narrowing.policy().m_allowUnknownGraphClass = [](std::string_view name,
                                                     const CClassInfo& base) {
        return (name == "Future Leaf" && &base == &CLeaf::GetStaticClassInfo()) ||
               (name == "Future Branch" && &base == &CBranch::GetStaticClassInfo());
    };
    memory::UnorderedMap<std::string, int> loads;
    narrowing.policy().m_loadGraphClass = [&](std::string_view name, const CFormat&) {
        ++loads[std::string(name)];
    };
    CNonseekable iterative_input(iterative + "TAIL");
    std::istream iterative_stream(&iterative_input);
    auto iterative_root_ptr =
        std::dynamic_pointer_cast<CNarrowRoot>(read_tree(iterative_stream, f, narrowing));
    LO6RS_TEST_CHECK(iterative_root_ptr &&
                     dynamic_cast<CUnknownLeaf&>(*iterative_root_ptr->m_pBroadLeaf).m_value == 9);
    auto& branch = dynamic_cast<CUnknownBranch&>(*iterative_root_ptr->m_pBroadBranch);
    LO6RS_TEST_CHECK(dynamic_cast<CUnknownLeaf&>(*branch.m_pLink).m_value == 8);
    LO6RS_TEST_CHECK(branch.m_pLink->genericData()->m_pUnknownClass ==
                     iterative_root_ptr->m_pBroadLeaf->genericData()->m_pUnknownClass);
    LO6RS_TEST_CHECK(branch.m_pLink->genericData()->m_pUnknownDefinitions->m_instanceCount == 2);
    LO6RS_TEST_CHECK(dynamic_cast<CUnknownBranch*>(iterative_root_ptr->m_pNarrowBranch.get()));
    LO6RS_TEST_CHECK(std::string(std::istreambuf_iterator<char>(iterative_stream), {}) == "TAIL");
    LO6RS_TEST_CHECK(loads.size() == 2 && loads.at("Future Leaf") == 1 &&
                     loads.at("Future Branch") == 1);
    std::ostringstream iterative_out;
    write_tree(iterative_out, *iterative_root_ptr, f, narrowing);
    LO6RS_TEST_CHECK(iterative_out.str() == iterative + "\n");
    CContext truncated_discovery = preserve;
    truncated_discovery.limits().m_maxGraphBytes = iterative.size() - 1;
    LO6RS_TEST_THROWS(read(iterative, truncated_discovery));
    auto opaque = iterative;
    auto leaf_end = opaque.find(";", opaque.find("Value"));
    opaque.insert(leaf_end + 1, "\n        \"Opaque\" = \"Future opaque\" {\"Value\" = 7;};");
    auto opaque_root_ptr = std::dynamic_pointer_cast<CNarrowRoot>(read(opaque, narrowing));
    LO6RS_TEST_CHECK(opaque_root_ptr->m_pBroadLeaf->genericProperties().size() == 1);
    LO6RS_TEST_CHECK(!loads.contains("Future opaque"));
    auto conflict = iterative;
    auto leaf_at = conflict.find("Future Leaf", conflict.find("Link"));
    conflict.replace(leaf_at, std::string_view("Future Leaf").size(), "Future Branch");
    LO6RS_TEST_THROWS(read(conflict, preserve));
    auto rejected_hint = preserve;
    rejected_hint.policy().m_unknownBaseFor = [](std::string_view name) -> const CClassInfo* {
        return name == "Future Leaf" ? &CObject::GetStaticClassInfo() : nullptr;
    };
    LO6RS_TEST_THROWS(read(iterative, rejected_hint));
    CContext hinted = preserve;
    hinted.policy().m_unknownBaseFor = [](std::string_view name) -> const CClassInfo* {
        return name == "Missing" ? &CLeaf::GetStaticClassInfo() : nullptr;
    };
    std::istringstream hinted_forest(forest);
    auto roots = read_tree_section(hinted_forest, forest.size(), f, hinted);
    LO6RS_TEST_CHECK(roots.size() == 2 && dynamic_cast<CUnknownLeaf&>(*roots[0]).m_value == 4);
    const CObject* root_views[] = {roots[0].get(), roots[1].get()};
    LO6RS_TEST_CHECK(encode_tree_section(root_views, f, hinted) == forest);
    // Reversing the roots permits a later less-specific constraint.
    const auto reversed = missing + UNKNOWN_ROOT;
    std::istringstream reversed_input(reversed);
    auto reversed_roots = read_tree_section(reversed_input, reversed.size(), f, preserve);
    LO6RS_TEST_CHECK(reversed_roots.size() == 2 &&
                     dynamic_cast<CUnknownLeaf&>(*reversed_roots[1]).m_value == 4);
    CContext root_hint = preserve;
    root_hint.policy().m_unknownRootBase = CClassReference(&CLeaf::GetStaticClassInfo);
    LO6RS_TEST_CHECK(std::dynamic_pointer_cast<CUnknownLeaf>(read(UNKNOWN_ROOT, root_hint)));
    root_hint.policy().m_unknownRootBase = CClassReference(&COther::GetStaticClassInfo);
    LO6RS_TEST_CHECK(std::dynamic_pointer_cast<COther>(read(UNKNOWN_ROOT, root_hint)));
}
