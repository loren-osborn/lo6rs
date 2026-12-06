#include "fixture.hpp"

void roundtrip() {
    auto& f = format<MergeText>();
    // Old counted data must have an explicit, independently selectable tag.
    auto& legacy = format<CLegacyText>();
    LO6RS_TEST_CHECK(legacy.m_id == "legacy-text" && !legacy.m_pSequenceHasItem &&
                     !legacy.m_pInlineGraph);
    std::stringstream counted;
    write_dispatch(static_cast<ConfiguredFormats*>(nullptr), legacy, counted,
                   std::vector<int>{3, 4}, {});
    LO6RS_TEST_CHECK(counted.str() == "[2;3;4;]");
    LO6RS_TEST_CHECK(read_dispatch<std::vector<int>>(static_cast<ConfiguredFormats*>(nullptr),
                                                     legacy, counted,
                                                     {}) == std::vector<int>({3, 4}));
    std::istringstream truncated("[2;3;]");
    LO6RS_TEST_THROWS(read_dispatch<std::vector<int>>(static_cast<ConfiguredFormats*>(nullptr),
                                                      legacy, truncated, {}));
    std::istringstream uncounted("[3;4;]");
    LO6RS_TEST_THROWS(read_dispatch<std::vector<int>>(static_cast<ConfiguredFormats*>(nullptr),
                                                      legacy, uncounted, {}));
    auto root = make_root();
    std::ostringstream out;
    write_tree(out, root, f);
    LO6RS_TEST_CHECK(out.str() == EXPECTED);
    CNonseekable buffer(EXPECTED);
    std::istream in(&buffer);
    auto copy_ptr = std::dynamic_pointer_cast<CRoot>(read_tree(in, f));
    LO6RS_TEST_CHECK(copy_ptr && copy_ptr->m_children.size() == 3 &&
                     copy_ptr->m_values == root.m_values);
    LO6RS_TEST_CHECK(copy_ptr->m_children[0]->m_value == 1 &&
                     dynamic_cast<COther&>(*copy_ptr->m_children[1]).m_label == "a" &&
                     !copy_ptr->m_children[2]);
    std::ostringstream again;
    write_tree(again, *copy_ptr, f);
    LO6RS_TEST_CHECK(again.str() == EXPECTED);
    for (auto codec_ptr : {&format<CBinary>(), &format<CWire>()}) {
        std::stringstream bytes;
        write_tree(bytes, root, *codec_ptr);
        auto restored_ptr = std::dynamic_pointer_cast<CRoot>(read_tree(bytes, *codec_ptr));
        LO6RS_TEST_CHECK(restored_ptr && restored_ptr->m_children.size() == 3 &&
                         restored_ptr->m_values == root.m_values);
        LO6RS_TEST_CHECK(dynamic_cast<COther&>(*restored_ptr->m_children[1]).m_label == "a");
    }
}

void independent_edits() {
    const auto& f = format<MergeText>();
    // Independent branches of a tree document edit a property and insert
    // an element. Neither requires rewriting a count or assigning IDs.
    auto edit_branch_ptr = std::dynamic_pointer_cast<CRoot>(read(EXPECTED));
    edit_branch_ptr->m_children[0]->m_value = 8;
    auto edited = EXPECTED;
    edited.replace(edited.find("\"Value\" = 1;"), 12, "\"Value\" = 8;");
    std::ostringstream edited_out;
    write_tree(edited_out, *edit_branch_ptr, f);
    LO6RS_TEST_CHECK(edited_out.str() == edited);
    auto insert_branch_ptr = std::dynamic_pointer_cast<CRoot>(read(EXPECTED));
    auto added_ptr = std::make_shared<CLeaf>();
    added_ptr->m_value = 9;
    insert_branch_ptr->m_children.insert(insert_branch_ptr->m_children.begin() + 2, added_ptr);
    const std::string insertion = "        \"Leaf\" {\n            \"Value\" = 9;\n        };\n";
    auto inserted = EXPECTED;
    inserted.insert(inserted.find("        \"\";"), insertion);
    std::ostringstream inserted_out;
    write_tree(inserted_out, *insert_branch_ptr, f);
    LO6RS_TEST_CHECK(inserted_out.str() == inserted);
    auto merged = edited;
    merged.insert(merged.find("        \"\";"), insertion);
    auto combined_ptr = std::dynamic_pointer_cast<CRoot>(read(merged));
    LO6RS_TEST_CHECK(combined_ptr && combined_ptr->m_children.size() == 4);
    LO6RS_TEST_CHECK(combined_ptr->m_children[0]->m_value == 8 &&
                     combined_ptr->m_children[2]->m_value == 9);
    std::ostringstream combined_out;
    write_tree(combined_out, *combined_ptr, f);
    LO6RS_TEST_CHECK(combined_out.str() == merged);
}
