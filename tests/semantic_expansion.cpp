#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <iostream>

namespace lo6rs_test_semantic_expansion {

using namespace lo6rs;
using namespace lo6rs::serialization;
using namespace lo6rs::localization;

#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)

struct CShapeRecord : CObject {
    CLine2<int> m_line{{1, 2}, {3, 4}};
    CRect<int> m_rectangle{{-1, -2}, {5, 6}};
    std::vector<CPoint2<int>> m_polygon{{1, 1}, {2, 2}, {3, 3}};
    CLocalizedString m_label{"Open", "menu"};
    LO6RS_DECLARE_CLASS(CShapeRecord, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CShapeRecord, "ShapeRecord", "Shape Record")
LO6RS_PROPERTY_NAMED(m_line, "line", "Line", line_type(integer_type<int>(-10, 10)));
LO6RS_PROPERTY_NAMED(m_rectangle, "rectangle", "Rectangle", rect_type(integer_type<int>(-10, 10)));
LO6RS_PROPERTY_NAMED(m_polygon, "polygon", "Polygon", polygon_type(integer_type<int>(-10, 10)));
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", localized_string_type());
LO6RS_END_CLASS()

void check_shape(const CShapeRecord& original, const CObject& object) {
    const auto& restored = dynamic_cast<const CShapeRecord&>(object);
    LO6RS_TEST_CHECK(restored.m_line == original.m_line);
    LO6RS_TEST_CHECK(restored.m_rectangle == original.m_rectangle);
    LO6RS_TEST_CHECK(restored.m_polygon == original.m_polygon);
    LO6RS_TEST_CHECK(restored.m_label == original.m_label);
}

int run() {
    try {
        auto coordinate_ptr = integer_type<int>(-10, 10, 1);
        auto point_ptr = point_type(coordinate_ptr);
        auto line_ptr = line_type(coordinate_ptr);
        auto rect_ptr = rect_type(coordinate_ptr);
        auto polygon_ptr = polygon_type(coordinate_ptr);
        LO6RS_TEST_CHECK(point_ptr->semanticKind() == SemanticKind::POINT);
        LO6RS_TEST_CHECK(line_ptr->semanticKind() == SemanticKind::LINE);
        LO6RS_TEST_CHECK(rect_ptr->semanticKind() == SemanticKind::RECTANGLE);
        LO6RS_TEST_CHECK(rgba8_type()->semanticKind() == SemanticKind::COLOR);
        LO6RS_TEST_CHECK(polygon_ptr->semanticKind() == SemanticKind::POLYGON);
        LO6RS_TEST_CHECK(!polygon_ptr->equals(*sequence_type(point_ptr)));
        LO6RS_TEST_CHECK(!sequence_type(point_ptr)->equals(*polygon_ptr));
        LO6RS_TEST_CHECK(polygon_ptr->equals(*polygon_type(coordinate_ptr)));
        LO6RS_TEST_CHECK(line_ptr->fixedExtent() == 2 &&
                         line_ptr->elementType()->equals(*point_ptr));
        LO6RS_TEST_CHECK(memory::any_cast<CLine2<int>>(line_ptr->defaultValue()) ==
                         (CLine2<int>{{1, 1}, {1, 1}}));
        LO6RS_TEST_THROWS(rect_ptr->compose({CPoint2<int>{1, 2}, CPoint2<int>{11, 0}}));
        LO6RS_TEST_CHECK(localized_string_type()->semanticKind() == SemanticKind::LOCALIZED_STRING);
        LO6RS_TEST_CHECK(string_type()->semanticKind() == SemanticKind::NONE);
        LO6RS_TEST_CHECK(!localized_string_type()->equals(*value_type<CLocalizedString>()));
        CShapeRecord original;
        for (auto format_ptr : formats()) {
            std::stringstream bytes;
            write_tree(bytes, original, *format_ptr);
            auto restored_ptr = read_tree(bytes, *format_ptr);
            check_shape(original, *restored_ptr);
        }
        CCompiledBinaryFormat binary(CBinaryConfiguration::dictionary());
        std::stringstream bytes;
        binary.writeTree(bytes, original);
        auto restored_ptr = binary.readTreeStrict(bytes);
        check_shape(original, *restored_ptr);
        editor::CSession editor;
        editor.select(original);
        editor.editPath("rectangle", {1, 0}, 7);
        LO6RS_TEST_CHECK(original.m_rectangle.m_second.m_x == 7 && editor.undo());
        LO6RS_TEST_CHECK(original.m_rectangle.m_second.m_x == 5);
        std::cout << "semantic expansion: pass\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_semantic_expansion

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_semantic_expansion::run();
}
#endif
