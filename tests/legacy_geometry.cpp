#include <lo6rs_example/legacy_geometry.hpp>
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
LO6RS_PROFILE_NAMED(
    "legacy", "Legacy native geometry", "LegacyGeometryDocument", "Legacy Geometry Document",
    {legacy_geometry_field("Point", &CGeometryDocument::m_point,
                           point_type(integer_type<CoordinateType>(-10, 10))),
     legacy_geometry_field("Line", &CGeometryDocument::m_line,
                           line_type(integer_type<CoordinateType>(-10, 10))),
     legacy_geometry_field("Rectangle", &CGeometryDocument::m_rect,
                           rect_type(integer_type<CoordinateType>(0, 10))),
     legacy_geometry_field("Polygon", &CGeometryDocument::m_polygon,
                           polygon_type(integer_type<CoordinateType>(0, 10))),
     legacy_geometry_field("Color", &CGeometryDocument::m_color, rgba8_type()),
     legacy_geometry_field("Optional", &CGeometryDocument::m_optional,
                           optional_type(point_type(integer_type<CoordinateType>(0, 10)))),
     legacy_geometry_field(
         "Points", &CGeometryDocument::m_points,
         sequence_type<NativePoint>(point_type(integer_type<CoordinateType>(-10, 10)))),
     {"m_label", "Label"}});
LO6RS_END_CLASS()

namespace {
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected legacy compatibility rejection");
}
std::string fixture(std::string name) {
    auto path =
        std::filesystem::path(__FILE__).parent_path() / "fixtures" / "legacy-geometry" / name;
    std::ifstream in(path, std::ios::binary);
    LO6RS_TEST_CHECK(in.is_open());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
void check_values(const CGeometryDocument& value) {
    LO6RS_TEST_CHECK(value.m_point == Point(-3, 4));
    LO6RS_TEST_CHECK(value.m_line == Line({-3, 4}, {1, -2}));
    LO6RS_TEST_CHECK(value.m_rect == Rectangle({1, 2}, {9, 10}));
    LO6RS_TEST_CHECK(value.m_polygon == Polygon({{0, 0}, {9, 1}, {3, 8}}));
    LO6RS_TEST_CHECK(value.m_color == CColor(1, 128, 255, 42));
    LO6RS_TEST_CHECK(value.m_optional == Point(7, 8));
    LO6RS_TEST_CHECK(value.m_points == std::vector<Point>({{-1, 2}, {3, -4}}));
    LO6RS_TEST_CHECK(value.m_label == "legacy geometry");
}
const std::array plans{std::pair{"text", CDocumentConfiguration::text()},
                       std::pair{"packed", CDocumentConfiguration::packed()},
                       std::pair{"wire", CDocumentConfiguration::wire()},
                       std::pair{"dictionary", CDocumentConfiguration::binary()}};
CContext legacy_context() {
    CContext context;
    context.select(CGeometryDocument::GetStaticClassInfo(), "legacy");
    return context;
}
void direct_documents() {
    const auto context = legacy_context();
    for (const auto& [name, configuration] : plans) {
        CPreparedSerializationPlan plan(configuration);
        const auto bytes = fixture(std::string(name) + "-object.fixture");
        CGeometryDocument target;
        std::istringstream input(bytes + "!");
        plan.readObject(input, bytes.size(), target, context);
        LO6RS_TEST_CHECK(input.get() == '!');
        check_values(target);
        LO6RS_TEST_CHECK(plan.encodeObject(target, context) == bytes);
        // The native schema remains ordinary reflected geometry, not an array-shaped CType.
        LO6RS_TEST_CHECK(target.GetClassInfo().property("m_point").type().referencedClass() ==
                         &Point::GetStaticClassInfo());
        LO6RS_TEST_CHECK(target.GetClassInfo().property("m_polygon").type().referencedClass() ==
                         &Polygon::GetStaticClassInfo());
        // Strict native/legacy schema selection is explicit, not an attempted fallback.
        std::istringstream wrong(bytes);
        rejects([&] { plan.readObject(wrong, bytes.size(), target); });
        check_values(target);
        for (std::size_t n = 0; n < bytes.size(); ++n) {
            CGeometryDocument unchanged;
            unchanged.m_point = {8, 9};
            std::istringstream truncated(bytes.substr(0, n));
            rejects([&] { plan.readObject(truncated, bytes.size(), unchanged, context); });
            LO6RS_TEST_CHECK(unchanged.m_point == Point(8, 9) && unchanged.m_label == "initial");
            LO6RS_TEST_CHECK(unchanged.m_polygon.m_vertices.size() == 0 && !unchanged.m_optional);
        }
        target.m_rect.m_second.m_x = 11;
        rejects([&] { (void)plan.encodeObject(target, context); });
    }
}
void tree_and_graph_documents() {
    const auto context = legacy_context();
    for (const auto& [name, configuration] : plans) {
        CPreparedSerializationPlan plan(configuration);
        const auto tree_bytes = fixture(std::string(name) + "-tree.fixture");
        const auto graph_bytes = fixture(std::string(name) + "-graph.fixture");
        std::istringstream tree_input(tree_bytes + "!");
        auto tree_ptr = plan.readTree(tree_input, context, CGeometryDocument::GetStaticClassInfo());
        if (std::string_view(name) == "text")
            tree_input >> std::ws;
        LO6RS_TEST_CHECK(tree_input.get() == '!');
        LO6RS_TEST_CHECK(&tree_ptr->GetClassInfo() == &CGeometryDocument::GetStaticClassInfo());
        check_values(dynamic_cast<const CGeometryDocument&>(*tree_ptr));
        std::ostringstream tree_output;
        plan.writeTree(tree_output, *tree_ptr, context);
        LO6RS_TEST_CHECK(tree_output.str() == tree_bytes);
        std::istringstream graph_input(graph_bytes + "!");
        auto graph = plan.readGraph(graph_input, context);
        if (std::string_view(name) == "text")
            graph_input >> std::ws;
        LO6RS_TEST_CHECK(graph_input.get() == '!');
        LO6RS_TEST_CHECK(&graph.root().GetClassInfo() == &CGeometryDocument::GetStaticClassInfo());
        check_values(dynamic_cast<const CGeometryDocument&>(graph.root()));
        std::ostringstream graph_output;
        plan.writeGraph(graph_output, graph, context);
        LO6RS_TEST_CHECK(graph_output.str() == graph_bytes);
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
// Independently compose the original physical grammar, with no geometry
// CType or migration callbacks. Property-local point limits can differ even
// when the semantic class and application mode are the same.
template <class F>
CReflectedRecordLayout legacy_point_layout(CoordinateType minimum, CoordinateType maximum) {
    CReflectedRecordLayout layout(Point::GetStaticClassInfo());
    auto coordinate = record_scalar<CoordinateType, F>();
    layout.sequenceFields<F>().value("m_x", coordinate).value("m_y", coordinate);
    layout.checkValues([minimum, maximum](const CReflectedRecordLayout::CValues& values) {
        for (auto name : {"m_x", "m_y"}) {
            auto value = values.get<CoordinateType>(name);
            if (value < minimum || value > maximum)
                throw CLegacyException("historical coordinate constraint violated");
        }
    });
    return layout;
}
template <class Shape>
void check_structural_fixture(Shape& target, const Shape& expected, std::string_view format_name,
                              std::string_view field_name, unsigned int mode,
                              const CSerializationRegistry& registry) {
    auto bytes =
        fixture(std::string(format_name) + "-" + std::string(field_name) + "-body.fixture");
    std::istringstream input(bytes + "!");
    target.deserialize(input, bytes.size(), mode, registry);
    LO6RS_TEST_CHECK(target == expected && input.get() == '!');
    LO6RS_TEST_CHECK(target.serialize(mode, registry) == bytes);
    LO6RS_TEST_CHECK(registry.select(target, mode)->metadataCoverage().m_dynamicProperties ==
                     DynamicPropertyCoverage::NONE);
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        std::istringstream truncated(bytes.substr(0, n));
        rejects([&] { target.deserialize(truncated, bytes.size(), mode, registry); });
        LO6RS_TEST_CHECK(target == expected);
    }
}
template <class F> void structural_legacy_bodies(unsigned int mode, std::string_view name) {
    auto signed_point = legacy_point_layout<F>(-10, 10);
    auto bounded_point = legacy_point_layout<F>(0, 10);
    CReflectedRecordLayout line(Line::GetStaticClassInfo());
    line.sequenceFields<F>()
        .template inlineObject<Point>("m_start", signed_point)
        .template inlineObject<Point>("m_end", signed_point);
    CReflectedRecordLayout rectangle(Rectangle::GetStaticClassInfo());
    rectangle.sequenceFields<F>()
        .template inlineObject<Point>("m_first", bounded_point)
        .template inlineObject<Point>("m_second", bounded_point);
    CReflectedRecordLayout polygon(Polygon::GetStaticClassInfo());
    if constexpr (std::same_as<F, CText>)
        polygon.textListBody<Point>("m_vertices", bounded_point);
    else
        polygon.inlineList<Point>("m_vertices",
                                  counted_collection(std::same_as<F, CBinary>
                                                         ? little_endian_index32()
                                                         : varuint_index()),
                                  bounded_point);
    CReflectedRecordLayout color(CColor::GetStaticClassInfo());
    const auto channel = record_scalar<std::uint8_t, F>();
    color.sequenceFields<F>()
        .value("m_r", channel)
        .value("m_g", channel)
        .value("m_b", channel)
        .value("m_a", channel);
    CSerializationRegistry registry;
    registry.registerClassLayout(mode, signed_point);
    registry.registerClassLayout(mode, line);
    registry.registerClassLayout(mode, rectangle);
    registry.registerClassLayout(mode, polygon);
    registry.registerClassLayout(mode, color);
    Point point;
    Line segment;
    Rectangle rect;
    Polygon poly;
    CColor rgba;
    check_structural_fixture(point, Point(-3, 4), name, "m_point", mode, registry);
    check_structural_fixture(segment, Line({-3, 4}, {1, -2}), name, "m_line", mode, registry);
    check_structural_fixture(rect, Rectangle({1, 2}, {9, 10}), name, "m_rect", mode, registry);
    check_structural_fixture(poly, Polygon({{0, 0}, {9, 1}, {3, 8}}), name, "m_polygon", mode,
                             registry);
    check_structural_fixture(rgba, CColor(1, 128, 255, 42), name, "m_color", mode, registry);
    // A property-specific historical range must remain a read-time constraint.
    // The signed point is legal standalone, but not in the nonnegative rectangle.
    const auto negative = fixture(std::string(name) + "-m_line-body.fixture");
    std::istringstream invalid(negative);
    rejects([&] { rect.deserialize(invalid, negative.size(), mode, registry); });
    LO6RS_TEST_CHECK(rect == Rectangle({1, 2}, {9, 10}));
    rect.m_second.m_x = 11;
    rejects([&] { (void)rect.serialize(mode, registry); });
}
void legacy_polygon_descriptor() {
    auto type_ptr = legacy_polygon_type(integer_type<CoordinateType>(0, 10));
    auto native_ptr = polygon_type(integer_type<CoordinateType>(0, 10));
    Polygon polygon({{0, 0}, {9, 1}, {3, 8}});
    const std::vector<NativePoint> native{{0, 0}, {9, 1}, {3, 8}};
    LO6RS_TEST_CHECK(type_ptr->kind() == TypeKind::SEQUENCE);
    LO6RS_TEST_CHECK(type_ptr->semanticKind() == SemanticKind::POLYGON);
    LO6RS_TEST_CHECK(type_ptr->elementType()->elementType()->numericBounds()->m_maximum == 10);
    LO6RS_TEST_CHECK(type_ptr->elementCount(&polygon) == 3);
    LO6RS_TEST_CHECK(type_ptr->equals(*legacy_polygon_type(integer_type<CoordinateType>(0, 10))));
    LO6RS_TEST_CHECK(!type_ptr->equals(*legacy_polygon_type(integer_type<CoordinateType>(0, 11))));
    for (auto f_ptr : formats()) {
        std::ostringstream old_bytes, new_bytes;
        native_ptr->write(old_bytes, &native, *f_ptr, {});
        type_ptr->write(new_bytes, &polygon, *f_ptr, {});
        LO6RS_TEST_CHECK(old_bytes.str() == new_bytes.str());
        Polygon restored;
        std::istringstream input(old_bytes.str());
        type_ptr->read(input, &restored, *f_ptr, {});
        LO6RS_TEST_CHECK(restored == polygon);
        auto bytes = old_bytes.str();
        for (std::size_t n = 0; n < bytes.size(); ++n) {
            std::istringstream truncated(bytes.substr(0, n));
            rejects([&] { type_ptr->read(truncated, &restored, *f_ptr, {}); });
            LO6RS_TEST_CHECK(restored == polygon);
        }
        auto limits = CContext{};
        limits.limits().m_maxCollection = 2;
        std::istringstream too_many(bytes);
        rejects([&] { type_ptr->read(too_many, &restored, *f_ptr, limits); });
        LO6RS_TEST_CHECK(restored == polygon);
    }
    auto values = type_ptr->elements(memory::any(polygon));
    values[1] = Point(10, 10);
    auto edited = memory::any_cast<Polygon>(type_ptr->compose(values));
    LO6RS_TEST_CHECK(edited.m_vertices.at(1) == Point(10, 10));
    values[1] = Point(11, 0);
    rejects([&] { (void)type_ptr->compose(values); });
    LO6RS_TEST_CHECK(memory::any_cast<Polygon>(type_ptr->defaultValue()).m_vertices.size() == 0);
    rejects([&] { (void)type_ptr->elementAddress(&polygon, 3); });
    polygon.m_vertices.at(0).replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { type_ptr->validate(&polygon); });
    std::istringstream input("ignored");
    rejects([&] { type_ptr->read(input, &polygon, format<CText>(), {}); });
    LO6RS_TEST_CHECK(input.tellg() == 0 && polygon.m_vertices.at(0).genericData());
}
template <class T, class Check>
void check_nested_legacy_replacement(const TypedType<T>& type_ptr, const T& clean,
                                     const T& decorated, Check check) {
    for (auto f_ptr : formats()) {
        std::ostringstream output;
        type_ptr->write(output, &clean, *f_ptr, {});
        T target = decorated;
        std::istringstream direct(output.str());
        rejects([&] { type_ptr->read(direct, &target, *f_ptr, {}); });
        LO6RS_TEST_CHECK(direct.tellg() == 0);
        check(target);
        std::istringstream staged(output.str());
        rejects([&] { (void)type_ptr->readValue(staged, &target, *f_ptr, {}); });
        LO6RS_TEST_CHECK(staged.tellg() == 0);
        check(target);
        // Ordinary undecorated replacement remains valid.
        target = clean;
        std::istringstream valid(output.str());
        type_ptr->read(valid, &target, *f_ptr, {});
    }
}
void nested_legacy_replacement() {
    auto point_ptr = legacy_point_type(integer_type<CoordinateType>(0, 10));
    const Point plain(1, 2);
    Point decorated = plain;
    decorated.replaceGenericData(std::make_unique<CGenericData>());
    const auto check = [](const Point& value) { LO6RS_TEST_CHECK(value.genericData()); };
    check_nested_legacy_replacement(optional_type(point_ptr), std::optional<Point>{},
                                    std::optional<Point>{decorated},
                                    [&](const auto& value) { check(*value); });
    check_nested_legacy_replacement(sequence_type<Point>(point_ptr), std::vector<Point>{plain},
                                    std::vector<Point>{decorated},
                                    [&](const auto& value) { check(value.front()); });
    check_nested_legacy_replacement(array_type<Point, 1>(point_ptr), std::array<Point, 1>{plain},
                                    std::array<Point, 1>{decorated},
                                    [&](const auto& value) { check(value.front()); });
    check_nested_legacy_replacement(
        map_type<int, Point>(integer_type<int>(), point_ptr), std::map<int, Point>{{1, plain}},
        std::map<int, Point>{{1, decorated}}, [&](const auto& value) { check(value.at(1)); });
    using Variant = std::variant<int, Point>;
    check_nested_legacy_replacement(variant_type(integer_type<int>(), point_ptr), Variant{1},
                                    Variant{decorated},
                                    [&](const auto& value) { check(std::get<Point>(value)); });
    CVariableList<Point> list(point_ptr, {plain});
    auto decorated_list = list;
    decorated_list.at(0) = decorated;
    check_nested_legacy_replacement(variable_list_type(point_ptr), list, decorated_list,
                                    [&](const auto& value) { check(value.at(0)); });
    CMap<int, Point> map(integer_type<int>(), point_ptr, {{1, plain}});
    auto decorated_map = map;
    decorated_map.at(1) = decorated;
    check_nested_legacy_replacement(map_value_type(integer_type<int>(), point_ptr), map,
                                    decorated_map, [&](const auto& value) { check(value.at(1)); });
    // Invalid preexisting coordinate values are not a metadata preservation
    // problem. A historical replacement may correct them.
    auto optional_ptr = optional_type(point_ptr);
    std::optional<Point> invalid{Point(11, 12)};
    std::optional<Point> corrected{plain};
    std::ostringstream output;
    optional_ptr->write(output, &corrected, format<CWire>(), {});
    std::istringstream input(output.str());
    optional_ptr->read(input, &invalid, format<CWire>(), {});
    LO6RS_TEST_CHECK(invalid == corrected);
}
void preservation_and_upgrade() {
    const auto context = legacy_context();
    const auto historical = fixture("text-object.fixture");
    const CPreparedSerializationPlan text(CDocumentConfiguration::text());
    CGeometryDocument clean;
    std::istringstream input(historical);
    text.readObject(input, historical.size(), clean, context);
    configure_dynamic_properties({{"string", string_type()}});
    // The original fixture had no dynamic vocabulary; a new operation with a
    // vocabulary uses the same legacy field bodies and its normal outer section.
    auto label = [](CObject& object) {
        object.addDynamicProperty("Annotation", "string", std::string("keep me"));
    };
    auto check_label = [](const CObject& object) {
        LO6RS_TEST_CHECK(object.dynamicProperty("Annotation").m_value.get<std::string>() ==
                         "keep me");
    };
    const std::array<CObject& (*)(CGeometryDocument&), 9> targets{
        {[](CGeometryDocument& value) -> CObject& { return value.m_point; },
         [](CGeometryDocument& value) -> CObject& { return value.m_line; },
         [](CGeometryDocument& value) -> CObject& { return value.m_line.m_end; },
         [](CGeometryDocument& value) -> CObject& { return value.m_rect.m_first; },
         [](CGeometryDocument& value) -> CObject& { return value.m_polygon; },
         [](CGeometryDocument& value) -> CObject& { return value.m_polygon.m_vertices.at(1); },
         [](CGeometryDocument& value) -> CObject& { return value.m_color; },
         [](CGeometryDocument& value) -> CObject& { return *value.m_optional; },
         [](CGeometryDocument& value) -> CObject& { return value.m_points.back(); }}};
    for (const auto& [name, configuration] : plans) {
        CPreparedSerializationPlan plan(configuration);
        const auto bytes = plan.encodeObject(clean, context);
        for (const auto select : targets) {
            CGeometryDocument decorated = clean;
            label(select(decorated));
            rejects([&] { (void)plan.encodeObject(decorated, context); });
            std::ostringstream output;
            output << "prefix";
            rejects([&] { plan.writeTree(output, decorated, context); });
            LO6RS_TEST_CHECK(output.str() == "prefix");
            rejects([&] { plan.writeGraph(output, decorated, context); });
            LO6RS_TEST_CHECK(output.str() == "prefix");
            // Earlier staged fields must roll back even when the last element
            // of a legacy collection is the first unsupported decorated value.
            decorated.m_label = "before";
            decorated.m_point.m_x = 8;
            std::istringstream replacement(bytes);
            rejects([&] { plan.readObject(replacement, bytes.size(), decorated, context); });
            LO6RS_TEST_CHECK(decorated.m_label == "before" && decorated.m_point.m_x == 8);
            check_label(select(decorated));
        }
        CGeometryDocument retained = clean;
        retained.m_points.front().replaceGenericData(std::make_unique<CGenericData>());
        rejects([&] { (void)plan.encodeObject(retained, context); });
        std::istringstream replacement(bytes);
        rejects([&] { plan.readObject(replacement, bytes.size(), retained, context); });
        LO6RS_TEST_CHECK(retained.m_points.front().genericData());
        CGeometryDocument empty = clean;
        empty.m_optional.reset();
        empty.m_points.clear();
        empty.m_polygon = Polygon{};
        const auto empty_bytes = plan.encodeObject(empty, context);
        CGeometryDocument restored = clean;
        std::istringstream empty_input(empty_bytes);
        plan.readObject(empty_input, empty_bytes.size(), restored, context);
        LO6RS_TEST_CHECK(!restored.m_optional && restored.m_points.empty() &&
                         restored.m_polygon.m_vertices.size() == 0);
        // An explicit native-profile upgrade can preserve the additional state.
        CGeometryDocument decorated = clean;
        label(decorated.m_polygon.m_vertices.at(1));
        label(decorated.m_points.back());
        const auto native_bytes = plan.encodeObject(decorated);
        CGeometryDocument upgraded;
        std::istringstream native_input(native_bytes);
        plan.readObject(native_input, native_bytes.size(), upgraded);
        check_values(upgraded);
        check_label(upgraded.m_polygon.m_vertices.at(1));
        check_label(upgraded.m_points.back());
    }
    // The new Text document mechanism can also be used AFTER reading the
    // historical profile. The two policies are not silently mixed in one read.
    CSerializationRegistry registry;
    const auto plan_ptr = registry.lookup(DefaultSerializationTypes::TEXT);
    const auto options = registry.textDocumentContext(DefaultSerializationTypes::TEXT);
    label(clean.m_line.m_start);
    const auto modern_bytes = plan_ptr->encodeObject(clean, options);
    LO6RS_TEST_CHECK(modern_bytes.find("+ {") != std::string::npos);
    CGeometryDocument modern;
    std::istringstream modern_input(modern_bytes);
    plan_ptr->readObject(modern_input, modern_bytes.size(), modern, options);
    check_values(modern);
    check_label(modern.m_line.m_start);
}
} // namespace
int main() {
    try {
        direct_documents();
        tree_and_graph_documents();
        structural_legacy_bodies<CText>(DefaultSerializationTypes::TEXT, "text");
        structural_legacy_bodies<CBinary>(DefaultSerializationTypes::BINARY, "binary");
        structural_legacy_bodies<CWire>(DefaultSerializationTypes::WIRE, "wire");
        legacy_polygon_descriptor();
        nested_legacy_replacement();
        preservation_and_upgrade();
        std::cout << "legacy geometry: PASS\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
