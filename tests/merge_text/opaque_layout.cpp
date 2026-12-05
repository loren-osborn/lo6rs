#include "fixture.hpp"

void opaque_layout() {
    const auto& f = format<MergeText>();
    // Hand-authored recovery body: retain the original CRLF, field order,
    // escaped key, separator, and indentation. New fields use normal Text
    // indentation; undo restores the exact original layout.
    const std::string unusual =
        "\"Leaf\" {\r\n\t\"Value\"=1;\r\n \t\"Ex\\\"tra\" \t= \t[3; 4;] \t;\r\n}\n";
    CContext layout_recovery;
    layout_recovery.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    auto layout_leaf = std::dynamic_pointer_cast<CLeaf>(read(unusual, layout_recovery));
    CHECK(layout_leaf && layout_leaf->value == 1);
    CHECK(layout_leaf->genericProperties().size() == 1);
    std::ostringstream unusual_out;
    write_tree(unusual_out, *layout_leaf, f, layout_recovery);
    CHECK(unusual_out.str() == unusual);
    CLeaf copied = *layout_leaf;
    std::ostringstream copy_layout;
    write_tree(copy_layout, copied, f, layout_recovery);
    CHECK(copy_layout.str() == unusual);
    editor::CSession layout_editor;
    layout_editor.select(*layout_leaf);
    layout_editor.addGenericText("New", "8");
    auto added_layout = unusual;
    added_layout.insert(added_layout.rfind("\r\n}"), "\n    \"New\" = 8;");
    std::ostringstream added_out;
    write_tree(added_out, *layout_leaf, f, layout_recovery);
    CHECK(added_out.str() == added_layout);
    CHECK(layout_editor.undo());
    std::ostringstream undo_layout;
    write_tree(undo_layout, *layout_leaf, f, layout_recovery);
    CHECK(undo_layout.str() == unusual);
    auto injected = std::make_unique<CGenericData>(*layout_leaf->genericData());
    injected->m_layout->m_fields.at("Ex\"tra").m_prefix = "bad";
    layout_leaf->replaceGenericData(std::move(injected));
    std::ostringstream invalid_layout;
    THROWS(write_tree(invalid_layout, *layout_leaf, f, layout_recovery));
}
