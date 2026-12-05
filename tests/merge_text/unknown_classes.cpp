#include "fixture.hpp"

void unknownClasses() {
    const auto& f = format<MergeText>();
    auto wrong = expected;
    wrong.replace(wrong.find("\"Leaf\""), 6, "\"Root\"");
    THROWS(read(wrong));
    auto missing = missing_document();
    THROWS(read(missing));
    auto preserve = preserve_classes();
    auto recovered = std::dynamic_pointer_cast<CRoot>(read(missing, preserve));
    CHECK(recovered && recovered->children.size() == 3);
    auto unknown = std::dynamic_pointer_cast<CUnknownLeaf>(recovered->children[1]);
    CHECK(unknown && unknown->value == 2);
    CHECK(unknown->genericData()->m_unknownClassName == "Missing" &&
          unknown->genericData()->m_pUnknownBase == &CLeaf::staticClassInfo());
    CHECK(unknown->genericProperties().size() == 1 &&
          unknown->genericProperties()[0].m_key == "Label");
    std::ostringstream recovered_out;
    write_tree(recovered_out, *recovered, f, preserve);
    CHECK(recovered_out.str() == missing);
    std::ostringstream strict_out;
    THROWS(write_tree(strict_out, *recovered, f));
    CHECK(strict_out.str().empty());
    std::ostringstream wrong_format;
    THROWS(write_tree(wrong_format, *recovered, format<CBinary>(), preserve));
    CHECK(wrong_format.str().empty());
    CContext historical;
    historical.select(COther::staticClassInfo(), "historical");
    auto authoritative = std::dynamic_pointer_cast<CRoot>(read(recovered_out.str(), historical));
    CHECK(dynamic_cast<COther&>(*authoritative->children[1]).label == "a");
    CContext reject_unknown = preserve;
    reject_unknown.m_allowGraphClass = [](const CClassInfo&) { return true; };
    THROWS(read(missing, reject_unknown));
    reject_unknown.m_allowUnknownGraphClass = [](std::string_view name, const CClassInfo& base) {
        return name == "Missing" && &base == &CLeaf::staticClassInfo();
    };
    CHECK(read(missing, reject_unknown));
    reject_unknown.m_allowUnknownGraphClass = [](std::string_view, const CClassInfo&) {
        return false;
    };
    THROWS(read(missing, reject_unknown));
    std::ostringstream denied_unknown;
    THROWS(write_tree(denied_unknown, *recovered, f, reject_unknown));
    CHECK(denied_unknown.str().empty());
    THROWS(read(missing.substr(0, missing.find("\"Label\"") + 12), preserve));
    THROWS(read(wrong, preserve));
    const auto forest = unknown_root + missing;
    std::istringstream ambiguous(forest);
    auto narrowed = read_tree_section(ambiguous, forest.size(), f, preserve);
    CHECK(narrowed.size() == 2 && dynamic_cast<CUnknownLeaf&>(*narrowed[0]).value == 4);
}

void narrowing() {
    const auto& f = format<MergeText>();
    auto preserve = preserve_classes();
    const auto missing = missing_document();
    const auto forest = unknown_root + missing;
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
    narrowing.m_allowUnknownGraphClass = [](std::string_view name, const CClassInfo& base) {
        return (name == "Future Leaf" && &base == &CLeaf::staticClassInfo()) ||
               (name == "Future Branch" && &base == &CBranch::staticClassInfo());
    };
    memory::UnorderedMap<std::string, int> loads;
    narrowing.m_loadGraphClass = [&](std::string_view name, const CFormat&) {
        ++loads[std::string(name)];
    };
    CNonseekable iterative_input(iterative + "TAIL");
    std::istream iterative_stream(&iterative_input);
    auto iterative_root =
        std::dynamic_pointer_cast<CNarrowRoot>(read_tree(iterative_stream, f, narrowing));
    CHECK(iterative_root && dynamic_cast<CUnknownLeaf&>(*iterative_root->broad_leaf).value == 9);
    auto& branch = dynamic_cast<CUnknownBranch&>(*iterative_root->broad_branch);
    CHECK(dynamic_cast<CUnknownLeaf&>(*branch.link).value == 8);
    CHECK(branch.link->genericData()->m_pUnknownClass ==
          iterative_root->broad_leaf->genericData()->m_pUnknownClass);
    CHECK(branch.link->genericData()->m_pUnknownDefinitions->m_instanceCount == 2);
    CHECK(dynamic_cast<CUnknownBranch*>(iterative_root->narrow_branch.get()));
    CHECK(std::string(std::istreambuf_iterator<char>(iterative_stream), {}) == "TAIL");
    CHECK(loads.size() == 2 && loads.at("Future Leaf") == 1 && loads.at("Future Branch") == 1);
    std::ostringstream iterative_out;
    write_tree(iterative_out, *iterative_root, f, narrowing);
    CHECK(iterative_out.str() == iterative + "\n");
    CContext truncated_discovery = preserve;
    truncated_discovery.m_maxGraphBytes = iterative.size() - 1;
    THROWS(read(iterative, truncated_discovery));
    auto opaque = iterative;
    auto leaf_end = opaque.find(";", opaque.find("Value"));
    opaque.insert(leaf_end + 1, "\n        \"Opaque\" = \"Future opaque\" {\"Value\" = 7;};");
    auto opaque_root = std::dynamic_pointer_cast<CNarrowRoot>(read(opaque, narrowing));
    CHECK(opaque_root->broad_leaf->genericProperties().size() == 1);
    CHECK(!loads.contains("Future opaque"));
    auto conflict = iterative;
    auto leaf_at = conflict.find("Future Leaf", conflict.find("Link"));
    conflict.replace(leaf_at, std::string_view("Future Leaf").size(), "Future Branch");
    THROWS(read(conflict, preserve));
    auto rejected_hint = preserve;
    rejected_hint.m_unknownBaseFor = [](std::string_view name) -> const CClassInfo* {
        return name == "Future Leaf" ? &CObject::staticClassInfo() : nullptr;
    };
    THROWS(read(iterative, rejected_hint));
    CContext hinted = preserve;
    hinted.m_unknownBaseFor = [](std::string_view name) -> const CClassInfo* {
        return name == "Missing" ? &CLeaf::staticClassInfo() : nullptr;
    };
    std::istringstream hinted_forest(forest);
    auto roots = read_tree_section(hinted_forest, forest.size(), f, hinted);
    CHECK(roots.size() == 2 && dynamic_cast<CUnknownLeaf&>(*roots[0]).value == 4);
    const CObject* root_views[] = {roots[0].get(), roots[1].get()};
    CHECK(encode_tree_section(root_views, f, hinted) == forest);
    // Reversing the roots permits a later less-specific constraint.
    const auto reversed = missing + unknown_root;
    std::istringstream reversed_input(reversed);
    auto reversed_roots = read_tree_section(reversed_input, reversed.size(), f, preserve);
    CHECK(reversed_roots.size() == 2 && dynamic_cast<CUnknownLeaf&>(*reversed_roots[1]).value == 4);
    CContext root_hint = preserve;
    root_hint.m_pUnknownRootBase = &CLeaf::staticClassInfo();
    CHECK(std::dynamic_pointer_cast<CUnknownLeaf>(read(unknown_root, root_hint)));
    root_hint.m_pUnknownRootBase = &COther::staticClassInfo();
    CHECK(std::dynamic_pointer_cast<COther>(read(unknown_root, root_hint)));
}
