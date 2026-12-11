#include "fixture.hpp"

void opaque_layout() {
    const auto& f = format<CText>();
    // Hand-authored recovery body: retain the original CRLF, field order,
    // escaped key, separator, and indentation. New fields use normal Text
    // indentation; undo restores the exact original layout.
    const std::string unusual =
        "\"Leaf\" {\r\n\t\"Value\"=1;\r\n \t\"Ex\\\"tra\" \t= \t[3; 4;] \t;\r\n}\n";
    CContext layout_recovery;
    layout_recovery.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    auto layout_leaf_ptr = std::dynamic_pointer_cast<CLeaf>(read(unusual, layout_recovery));
    LO6RS_TEST_CHECK(layout_leaf_ptr && layout_leaf_ptr->m_value == 1);
    LO6RS_TEST_CHECK(layout_leaf_ptr->genericProperties().size() == 1);
    std::ostringstream unusual_out;
    write_tree(unusual_out, *layout_leaf_ptr, f, layout_recovery);
    LO6RS_TEST_CHECK(unusual_out.str() == unusual);
    CLeaf copied = *layout_leaf_ptr;
    std::ostringstream copy_layout;
    write_tree(copy_layout, copied, f, layout_recovery);
    LO6RS_TEST_CHECK(copy_layout.str() == unusual);
    editor::CSession layout_editor;
    layout_editor.select(*layout_leaf_ptr);
    layout_editor.addGenericText("New", "8");
    auto added_layout = unusual;
    added_layout.insert(added_layout.rfind("\r\n}"), "\n    \"New\" = 8;");
    std::ostringstream added_out;
    write_tree(added_out, *layout_leaf_ptr, f, layout_recovery);
    LO6RS_TEST_CHECK(added_out.str() == added_layout);
    LO6RS_TEST_CHECK(layout_editor.undo());
    std::ostringstream undo_layout;
    write_tree(undo_layout, *layout_leaf_ptr, f, layout_recovery);
    LO6RS_TEST_CHECK(undo_layout.str() == unusual);
    auto injected_ptr = std::make_unique<CGenericData>(*layout_leaf_ptr->genericData());
    injected_ptr->m_layout->m_fields.at("Ex\"tra").m_prefix = "bad";
    layout_leaf_ptr->replaceGenericData(std::move(injected_ptr));
    std::ostringstream invalid_layout;
    LO6RS_TEST_THROWS(write_tree(invalid_layout, *layout_leaf_ptr, f, layout_recovery));
}
