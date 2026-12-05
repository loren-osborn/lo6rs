#include "fixture.hpp"

void roundtrip() {
    auto& f = format<MergeText>();
    // Old counted data must have an explicit, independently selectable tag.
    auto& legacy = format<CLegacyText>();
    CHECK(legacy.m_id == "legacy-text" && !legacy.m_pSequenceHasItem && !legacy.m_pInlineGraph);
    std::stringstream counted;
    write_dispatch(static_cast<ConfiguredFormats*>(nullptr), legacy, counted,
                   std::vector<int>{3, 4}, {});
    CHECK(counted.str() == "[2;3;4;]");
    CHECK(read_dispatch<std::vector<int>>(static_cast<ConfiguredFormats*>(nullptr), legacy, counted,
                                          {}) == std::vector<int>({3, 4}));
    std::istringstream truncated("[2;3;]");
    THROWS(read_dispatch<std::vector<int>>(static_cast<ConfiguredFormats*>(nullptr), legacy,
                                           truncated, {}));
    std::istringstream uncounted("[3;4;]");
    THROWS(read_dispatch<std::vector<int>>(static_cast<ConfiguredFormats*>(nullptr), legacy,
                                           uncounted, {}));
    auto root = make_root();
    std::ostringstream out;
    write_tree(out, root, f);
    CHECK(out.str() == expected);
    CNonseekable buffer(expected);
    std::istream in(&buffer);
    auto copy = std::dynamic_pointer_cast<CRoot>(read_tree(in, f));
    CHECK(copy && copy->children.size() == 3 && copy->values == root.values);
    CHECK(copy->children[0]->value == 1 && dynamic_cast<COther&>(*copy->children[1]).label == "a" &&
          !copy->children[2]);
    std::ostringstream again;
    write_tree(again, *copy, f);
    CHECK(again.str() == expected);
    for (auto codec : {&format<CBinary>(), &format<CWire>()}) {
        std::stringstream bytes;
        write_tree(bytes, root, *codec);
        auto restored = std::dynamic_pointer_cast<CRoot>(read_tree(bytes, *codec));
        CHECK(restored && restored->children.size() == 3 && restored->values == root.values);
        CHECK(dynamic_cast<COther&>(*restored->children[1]).label == "a");
    }
}

void independent_edits() {
    const auto& f = format<MergeText>();
    // Independent branches of a tree document edit a property and insert
    // an element. Neither requires rewriting a count or assigning IDs.
    auto edit_branch = std::dynamic_pointer_cast<CRoot>(read(expected));
    edit_branch->children[0]->value = 8;
    auto edited = expected;
    edited.replace(edited.find("\"Value\" = 1;"), 12, "\"Value\" = 8;");
    std::ostringstream edited_out;
    write_tree(edited_out, *edit_branch, f);
    CHECK(edited_out.str() == edited);
    auto insert_branch = std::dynamic_pointer_cast<CRoot>(read(expected));
    auto added = std::make_shared<CLeaf>();
    added->value = 9;
    insert_branch->children.insert(insert_branch->children.begin() + 2, added);
    const std::string insertion = "        \"Leaf\" {\n            \"Value\" = 9;\n        };\n";
    auto inserted = expected;
    inserted.insert(inserted.find("        \"\";"), insertion);
    std::ostringstream inserted_out;
    write_tree(inserted_out, *insert_branch, f);
    CHECK(inserted_out.str() == inserted);
    auto merged = edited;
    merged.insert(merged.find("        \"\";"), insertion);
    auto combined = std::dynamic_pointer_cast<CRoot>(read(merged));
    CHECK(combined && combined->children.size() == 4);
    CHECK(combined->children[0]->value == 8 && combined->children[2]->value == 9);
    std::ostringstream combined_out;
    write_tree(combined_out, *combined, f);
    CHECK(combined_out.str() == merged);
}
