#include "fixture.hpp"

void opaque_layout() {
    const auto& f = format<MergeText>();
    // Hand-authored recovery body: retain the original CRLF, field order,
    // escaped key, separator, and indentation. New fields use normal Text
    // indentation; undo restores the exact original layout.
    const std::string unusual =
        "\"Leaf\" {\r\n\t\"Value\"=1;\r\n \t\"Ex\\\"tra\" \t= \t[3; 4;] \t;\r\n}\n";
    Context layout_recovery;
    layout_recovery.unknown_fields = UnknownFieldPolicy::PRESERVE;
    auto layout_leaf = std::dynamic_pointer_cast<Leaf>(read(unusual, layout_recovery));
    CHECK(layout_leaf && layout_leaf->value == 1);
    CHECK(layout_leaf->generic_properties().size() == 1);
    std::ostringstream unusual_out;
    write_tree(unusual_out, *layout_leaf, f, layout_recovery);
    CHECK(unusual_out.str() == unusual);
    Leaf copied = *layout_leaf;
    std::ostringstream copy_layout;
    write_tree(copy_layout, copied, f, layout_recovery);
    CHECK(copy_layout.str() == unusual);
    editor::Session layout_editor;
    layout_editor.select(*layout_leaf);
    layout_editor.add_generic_text("New", "8");
    auto added_layout = unusual;
    added_layout.insert(added_layout.rfind("\r\n}"), "\n    \"New\" = 8;");
    std::ostringstream added_out;
    write_tree(added_out, *layout_leaf, f, layout_recovery);
    CHECK(added_out.str() == added_layout);
    CHECK(layout_editor.undo());
    std::ostringstream undo_layout;
    write_tree(undo_layout, *layout_leaf, f, layout_recovery);
    CHECK(undo_layout.str() == unusual);
    auto injected = std::make_unique<CGenericData>(*layout_leaf->generic_data());
    injected->layout->fields.at("Ex\"tra").prefix = "bad";
    layout_leaf->replace_generic_data(std::move(injected));
    std::ostringstream invalid_layout;
    THROWS(write_tree(invalid_layout, *layout_leaf, f, layout_recovery));
}
