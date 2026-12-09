#include <lo6rs/legacy_geometry.hpp>
#include <lo6rs/lo6rs.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
using CoordinateType = std::int32_t;
using Point = CPoint<CoordinateType>;
using Line = CLine<CoordinateType>;
using Rectangle = CRectangle<CoordinateType>;
using Polygon = CPolygon<CoordinateType>;
using NativePoint = CPoint2<CoordinateType>;

struct CGeometryDocument : CObject {
    Point m_point;
    Line m_line;
    Rectangle m_rect;
    Polygon m_polygon;
    CColor m_color;
    std::optional<Point> m_optional;
    std::vector<Point> m_points;
    std::string m_label = "initial";
    LO6RS_DECLARE_CLASS(CGeometryDocument, CObject);
};
LO6RS_BEGIN_CLASS(CGeometryDocument, "Geometry Document")
LO6RS_PROPERTY(m_point, "Point", object_type<Point>());
LO6RS_PROPERTY(m_line, "Line", object_type<Line>());
LO6RS_PROPERTY(m_rect, "Rectangle", object_type<Rectangle>());
LO6RS_PROPERTY(m_polygon, "Polygon", object_type<Polygon>());
LO6RS_PROPERTY(m_color, "Color", object_type<CColor>());
LO6RS_PROPERTY(m_optional, "Optional", optional_type(object_type<Point>()));
LO6RS_PROPERTY(m_points, "Points", sequence_type<Point>(object_type<Point>()));
LO6RS_PROPERTY(m_label, "Label", string_type());
LO6RS_PROFILE_NAMED("legacy", "Legacy native geometry", "LegacyGeometryDocument", "Legacy Geometry Document",
    {legacy_geometry_field("Point", &CGeometryDocument::m_point, point_type(integer_type<CoordinateType>(-10, 10))),
     legacy_geometry_field("Line", &CGeometryDocument::m_line, line_type(integer_type<CoordinateType>(-10, 10))),
     legacy_geometry_field("Rectangle", &CGeometryDocument::m_rect, rect_type(integer_type<CoordinateType>(0, 10))),
     legacy_geometry_field("Polygon", &CGeometryDocument::m_polygon, polygon_type(integer_type<CoordinateType>(0, 10))),
     legacy_geometry_field("Color", &CGeometryDocument::m_color, rgba8_type()),
     legacy_geometry_field("Optional", &CGeometryDocument::m_optional, optional_type(point_type(integer_type<CoordinateType>(0, 10)))),
     legacy_geometry_field("Points", &CGeometryDocument::m_points, sequence_type<NativePoint>(point_type(integer_type<CoordinateType>(-10, 10)))),
     {"m_label", "Label"}});
LO6RS_END_CLASS()

namespace {
#define CHECK(...) do { if (!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while (false)
template <class Action> void rejects(Action action) {
    try { action(); } catch (const std::exception&) { return; }
    throw std::runtime_error("expected legacy compatibility rejection");
}
std::string fixture(std::string name) {
    auto path = std::filesystem::path(__FILE__).parent_path() / "fixtures" / "legacy-geometry" / name;
    std::ifstream in(path, std::ios::binary);
    CHECK(in.is_open());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
void check_values(const CGeometryDocument& value) {
    CHECK(value.m_point == Point(-3, 4));
    CHECK(value.m_line == Line({-3, 4}, {1, -2}));
    CHECK(value.m_rect == Rectangle({1, 2}, {9, 10}));
    CHECK(value.m_polygon == Polygon({{0, 0}, {9, 1}, {3, 8}}));
    CHECK(value.m_color == CColor(1, 128, 255, 42));
    CHECK(value.m_optional == Point(7, 8));
    CHECK(value.m_points == std::vector<Point>({{-1, 2}, {3, -4}}));
    CHECK(value.m_label == "legacy geometry");
}
const std::array plans{
    std::pair{"text", CDocumentConfiguration::text()},
    std::pair{"packed", CDocumentConfiguration::packed()},
    std::pair{"wire", CDocumentConfiguration::wire()},
    std::pair{"dictionary", CDocumentConfiguration::binary()}};
CContext legacy_context() {
    CContext context;
    context.select(CGeometryDocument::staticClassInfo(), "legacy");
    return context;
}
void direct_documents() {
    const auto context = legacy_context();
    for (const auto& [name, configuration] : plans) {
        CCompiledDocumentFormat plan(configuration);
        const auto bytes = fixture(std::string(name) + "-object.fixture");
        CGeometryDocument target;
        std::istringstream input(bytes + "!");
        plan.readObject(input, bytes.size(), target, context);
        CHECK(input.get() == '!');
        check_values(target);
        CHECK(plan.encodeObject(target, context) == bytes);
        // The native schema remains ordinary reflected geometry, not an array-shaped CType.
        CHECK(target.classInfo().property("m_point").type().referencedClass() == &Point::staticClassInfo());
        CHECK(target.classInfo().property("m_polygon").type().referencedClass() == &Polygon::staticClassInfo());
        // Strict native/legacy schema selection is explicit, not an attempted fallback.
        std::istringstream wrong(bytes);
        rejects([&] { plan.readObject(wrong, bytes.size(), target); });
        check_values(target);
        for (std::size_t n = 0; n < bytes.size(); ++n) {
            CGeometryDocument unchanged;
            unchanged.m_point = {8, 9};
            std::istringstream truncated(bytes.substr(0, n));
            rejects([&] { plan.readObject(truncated, bytes.size(), unchanged, context); });
            CHECK(unchanged.m_point == Point(8, 9) && unchanged.m_label == "initial");
            CHECK(unchanged.m_polygon.m_vertices.size() == 0 && !unchanged.m_optional);
        }
        target.m_rect.m_second.m_x = 11;
        rejects([&] { (void)plan.encodeObject(target, context); });
    }
}
void tree_and_graph_documents() {
    const auto context = legacy_context();
    for (const auto& [name, configuration] : plans) {
        CCompiledDocumentFormat plan(configuration);
        const auto tree_bytes = fixture(std::string(name) + "-tree.fixture");
        const auto graph_bytes = fixture(std::string(name) + "-graph.fixture");
        std::istringstream tree_input(tree_bytes + "!");
        auto tree_ptr = plan.readTree(tree_input, context, CGeometryDocument::staticClassInfo());
        if (std::string_view(name) == "text")
            tree_input >> std::ws;
        CHECK(tree_input.get() == '!');
        CHECK(&tree_ptr->classInfo() == &CGeometryDocument::staticClassInfo());
        check_values(dynamic_cast<const CGeometryDocument&>(*tree_ptr));
        std::ostringstream tree_output;
        plan.writeTree(tree_output, *tree_ptr, context);
        CHECK(tree_output.str() == tree_bytes);
        std::istringstream graph_input(graph_bytes + "!");
        auto graph = plan.readGraph(graph_input, context);
        if (std::string_view(name) == "text")
            graph_input >> std::ws;
        CHECK(graph_input.get() == '!');
        CHECK(&graph.root().classInfo() == &CGeometryDocument::staticClassInfo());
        check_values(dynamic_cast<const CGeometryDocument&>(graph.root()));
        std::ostringstream graph_output;
        plan.writeGraph(graph_output, graph, context);
        CHECK(graph_output.str() == graph_bytes);
        // The historical alias belongs only to the selected profile.
        std::istringstream wrong(tree_bytes);
        rejects([&] { (void)plan.readTree(wrong); });
        std::istringstream wrong_graph(graph_bytes);
        rejects([&] { (void)plan.readGraph(wrong_graph); });
        // Decode one complete definition and reject truncated roots.
        std::istringstream truncated_tree(tree_bytes.substr(0, tree_bytes.size() / 2));
        rejects([&] { (void)plan.readTree(truncated_tree, context); });
        std::istringstream truncated_graph(graph_bytes.substr(0, graph_bytes.size() / 2));
        rejects([&] { (void)plan.readGraph(truncated_graph, context); });
    }
}
} // namespace
int main() {
    try {
        direct_documents();
        tree_and_graph_documents();
        std::cout << "legacy geometry: PASS\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
