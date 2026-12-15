// Build against the frozen historical revision documented in README.md.
#include <lo6rs/lo6rs.hpp>
#include <fstream>
#include <filesystem>
using namespace lo6rs;
using namespace lo6rs::serialization;
struct CLegacyGeometryDocument : CObject {
    CPoint2<std::int32_t> m_point{-3, 4};
    CLine2<std::int32_t> m_line{{-3, 4}, {1, -2}};
    CRect<std::int32_t> m_rect{{1, 2}, {9, 10}};
    std::vector<CPoint2<std::int32_t>> m_polygon{{0, 0}, {9, 1}, {3, 8}};
    CRgba8 m_color{1, 128, 255, 42};
    std::optional<CPoint2<std::int32_t>> m_optional{CPoint2<std::int32_t>{7, 8}};
    std::vector<CPoint2<std::int32_t>> m_points{{-1, 2}, {3, -4}};
    std::string m_label = "legacy geometry";
    LO6RS_DECLARE_CLASS(CLegacyGeometryDocument, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CLegacyGeometryDocument, "LegacyGeometryDocument",
                        "Legacy Geometry Document")
LO6RS_PROPERTY(m_point, "Point", point_type(integer_type<std::int32_t>(-10, 10)));
LO6RS_PROPERTY(m_line, "Line", line_type(integer_type<std::int32_t>(-10, 10)));
LO6RS_PROPERTY(m_rect, "Rectangle", rect_type(integer_type<std::int32_t>(0, 10)));
LO6RS_PROPERTY(m_polygon, "Polygon", polygon_type(integer_type<std::int32_t>(0, 10)));
LO6RS_PROPERTY(m_color, "Color", rgba8_type());
LO6RS_PROPERTY(m_optional, "Optional",
               optional_type(point_type(integer_type<std::int32_t>(0, 10))));
LO6RS_PROPERTY(m_points, "Points",
               sequence_type<CPoint2<std::int32_t>>(point_type(integer_type<std::int32_t>(-10,
                                                                                          10))));
LO6RS_PROPERTY(m_label, "Label", string_type());
LO6RS_END_CLASS()
int main(int argc, char** argv) {
    if (argc != 2)
        return 1;
    const std::filesystem::path directory(argv[1]);
    auto save = [&](std::string filename, const std::string& bytes) {
        std::ofstream out(directory / filename, std::ios::binary);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!out)
            throw std::runtime_error("fixture write failed");
    };
    CLegacyGeometryDocument source;
    // Capture individual bodies from the original descriptors as well. These
    // deliberately have no class/identity/document envelope.
    for (const auto* format_ptr : formats()) {
        for (const auto* property_ptr : source.GetClassInfo().properties()) {
            if (property_ptr->name().m_programmatic == "m_optional" ||
                property_ptr->name().m_programmatic == "m_points" ||
                property_ptr->name().m_programmatic == "m_label")
                continue;
            std::ostringstream body;
            property_ptr->type().write(body, property_ptr->address(source), *format_ptr, {});
            save(std::string(format_ptr->m_id) + "-" +
                     std::string(property_ptr->name().m_programmatic) + "-body.fixture",
                 body.str());
        }
    }
    const std::array plans{std::pair{"text", CDocumentConfiguration::text()},
                           std::pair{"packed", CDocumentConfiguration::packed()},
                           std::pair{"wire", CDocumentConfiguration::wire()},
                           std::pair{"dictionary", CDocumentConfiguration::binary()}};
    for (const auto& [name, configuration] : plans) {
        CCompiledDocumentFormat plan(configuration);
        save(std::string(name) + "-object.fixture", plan.encodeObject(source));
        std::ostringstream tree, graph;
        plan.writeTree(tree, source);
        save(std::string(name) + "-tree.fixture", tree.str());
        plan.writeGraph(graph, source);
        save(std::string(name) + "-graph.fixture", graph.str());
    }
}
