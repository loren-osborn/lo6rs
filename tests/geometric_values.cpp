#include <lo6rs/color.hpp>
#include <lo6rs_example/legacy_geometry.hpp>
#include <lo6rs/point.hpp>
#include <lo6rs/reflected_geometry.hpp>
#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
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
class CObservedComponent final : public CNativeTypeBase<int> {
public:
    std::vector<const void*> m_expectedSources;
    mutable std::size_t m_copies = 0;
    mutable bool m_bOriginalSources = true;
    memory::any copyValue(const void* source_ptr) const override {
        m_bOriginalSources = m_bOriginalSources && m_copies < m_expectedSources.size() &&
                             source_ptr == m_expectedSources[m_copies];
        ++m_copies;
        return CNativeTypeBase<int>::copyValue(source_ptr);
    }
};
struct CShape : CObject {
    CPoint2<int> m_origin;
    CPoint2<double> m_direction;
    std::vector<CPoint2<int>> m_outline;
    CColor m_color;
    CString m_label;
    LO6RS_DECLARE_CLASS(CShape, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CShape, "Shape", "Shape")
LO6RS_PROPERTY_NAMED(m_origin, "origin", "Origin", point_type(integer_type<int>(-100, 100, 5)));
LO6RS_PROPERTY_NAMED(m_direction, "direction", "Direction", point_type(float_type<double>(-1, 1)));
LO6RS_PROPERTY_NAMED(m_outline, "outline", "Outline", polygon_type(integer_type<int>(-100, 100)));
LO6RS_PROPERTY_NAMED(m_color, "color", "Color", legacy_color_type());
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", cstring_type(12, true));
LO6RS_END_CLASS()
// Freeze the legacy native value bodies before migrating semantic types to CObject.
// The document-level dictionary envelope is tested separately from these bodies.
template <class F, class T> void golden_value(const T& value, std::string_view expected) {
    std::ostringstream out;
    CCodec<T, F>::write(out, value, {});
    LO6RS_TEST_CHECK(out.str() == expected);
    std::istringstream in(std::string(expected) + "!");
    LO6RS_TEST_CHECK(CCodec<T, F>::read(in, {}) == value);
    LO6RS_TEST_CHECK(in.get() == '!');
}
static void legacy_geometry_bodies() {
    const CPoint2<std::int32_t> first{-3, 4}, second{1, -2};
    const std::string first_binary("\x02\x00\x00\x00\xfd\xff\xff\xff\x04\x00\x00\x00", 12);
    const std::string second_binary("\x02\x00\x00\x00\x01\x00\x00\x00\xfe\xff\xff\xff", 12);
    const std::string first_wire("\x02\x05\x08", 3), second_wire("\x02\x02\x03", 3);
    golden_value<CText>(first, "[\n    -3;\n    4;\n]");
    golden_value<CBinary>(first, first_binary);
    golden_value<CWire>(first, first_wire);
    const std::string nested_text =
        "[\n    [\n        -3;\n        4;\n    ];\n    [\n        1;\n        -2;\n    ];\n]";
    const auto nested_binary = std::string("\x02\x00\x00\x00", 4) + first_binary + second_binary;
    const auto nested_wire = std::string("\x02", 1) + first_wire + second_wire;
    const CLine2<std::int32_t> line{first, second};
    const CRect<std::int32_t> rect{first, second};
    const std::vector<CPoint2<std::int32_t>> polygon{first, second};
    golden_value<CText>(line, nested_text);
    golden_value<CBinary>(line, nested_binary);
    golden_value<CWire>(line, nested_wire);
    golden_value<CText>(rect, nested_text);
    golden_value<CBinary>(rect, nested_binary);
    golden_value<CWire>(rect, nested_wire);
    golden_value<CText>(polygon, nested_text);
    golden_value<CBinary>(polygon, nested_binary);
    golden_value<CWire>(polygon, nested_wire);
    const CRgba8 color{1, 2, 3, 4};
    golden_value<CText>(color, "[\n    1;\n    2;\n    3;\n    4;\n]");
    golden_value<CBinary>(color, std::string("\x04\x00\x00\x00\x01\x02\x03\x04", 8));
    golden_value<CWire>(color, std::string("\x04\x01\x02\x03\x04", 5));
}
// Exercise the actual library class, not an application-owned surrogate.
static_assert(std::derived_from<CColor, CObject>);
struct CPaletteEntry : CObject {
    CColor m_color;
    LO6RS_DECLARE_CLASS(CPaletteEntry, CObject);
};
LO6RS_BEGIN_CLASS(CPaletteEntry, "Palette entry")
LO6RS_PROPERTY(m_color, "Color", object_type<CColor>());
LO6RS_END_CLASS()
static void reflected_color() {
    using Mode = DefaultSerializationTypes;
    const CColor color{1, 2, 3, 4};
    const auto& cls = CColor::GetStaticClassInfo();
    LO6RS_TEST_CHECK(&color.GetClassInfo() == &cls && cls.properties().size() == 4);
    CColor edited;
    cls.property("m_r").set(edited, std::uint8_t(17));
    LO6RS_TEST_CHECK(edited.m_r == 17 && edited.m_a == 255);
    const std::array<std::pair<unsigned int, std::string>, 3> defaults{
        {{Mode::TEXT, "[\n    1;\n    2;\n    3;\n    4;\n]"},
         {Mode::BINARY, std::string("\x04\x00\x00\x00\x01\x02\x03\x04", 8)},
         {Mode::WIRE, std::string("\x04\x01\x02\x03\x04", 5)}}};
    for (auto f_ptr : formats()) {
        const CRgba8 legacy{1, 2, 3, 4};
        std::ostringstream before, after;
        rgba8_type()->write(before, &legacy, *f_ptr, {});
        legacy_color_type()->write(after, &color, *f_ptr, {});
        LO6RS_TEST_CHECK(before.str() == after.str());
        CColor restored;
        std::istringstream input(before.str());
        legacy_color_type()->read(input, &restored, *f_ptr, {});
        LO6RS_TEST_CHECK(restored == color);
    }
    for (const auto& [mode, expected] : defaults) {
        LO6RS_TEST_CHECK(color.serialize(mode) == expected);
        std::istringstream in(expected + "!");
        CColor decoded;
        decoded.deserialize(in, expected.size(), mode);
        LO6RS_TEST_CHECK(decoded == color && in.get() == '!');
        for (std::size_t n = 0; n < expected.size(); ++n) {
            std::istringstream truncated(expected.substr(0, n));
            decoded = {9, 8, 7, 6};
            LO6RS_TEST_THROWS(decoded.deserialize(truncated, expected.size(), mode));
            LO6RS_TEST_CHECK(decoded == CColor(9, 8, 7, 6));
        }
        std::istringstream surplus(expected + "!");
        LO6RS_TEST_THROWS(decoded.deserialize(surplus, expected.size() + 1, mode));
        LO6RS_TEST_CHECK(decoded == CColor(9, 8, 7, 6));
    }
    CSerializationRegistry registry;
    constexpr unsigned int BGRA = 100;
    registry.registerMode(BGRA, CDocumentConfiguration::wire());
    CReflectedRecordLayout bgra(cls);
    auto byte =
        record_integer<std::uint8_t>(fixed_width_integer(1, StreamByteOrder::LITTLE_ENDIAN_ORDER));
    bgra.value("m_b", byte).value("m_g", byte).value("m_r", byte).value("m_a", byte);
    registry.registerClassLayout(BGRA, bgra);
    const std::string alternate("\x03\x02\x01\x04", 4);
    LO6RS_TEST_CHECK(color.serialize(BGRA, registry) == alternate);
    CColor decoded;
    std::istringstream in(alternate);
    decoded.deserialize(in, alternate.size(), BGRA, registry);
    LO6RS_TEST_CHECK(decoded == color);
    // Explicit nested selection uses the exact same class and application policy.
    CReflectedRecordLayout parent(CPaletteEntry::GetStaticClassInfo());
    parent.inlineObject<CColor>("m_color", *registry.selectInlineLayout(CColor{}, BGRA));
    CPaletteEntry entry, recovered;
    entry.m_color = color;
    LO6RS_TEST_CHECK(parent.encodeObject(entry) == alternate);
    std::istringstream nested(alternate);
    parent.readObject(nested, alternate.size(), recovered);
    LO6RS_TEST_CHECK(recovered.m_color == color);
    registry.registerClassLayout(Mode::WIRE, bgra);
    LO6RS_TEST_CHECK(color.serialize(Mode::WIRE, registry) == alternate);
    LO6RS_TEST_CHECK(color.serialize(Mode::WIRE) == defaults.back().second);
    registry.removeClassMode(Mode::WIRE, cls);
    LO6RS_TEST_CHECK(color.serialize(Mode::WIRE, registry) == defaults.back().second);
    // The ordinary reflected descriptor works in conventional documents too.
    for (auto f_ptr : formats()) {
        std::stringstream bytes;
        write_tree(bytes, entry, *f_ptr);
        auto root_ptr = read_tree(bytes, *f_ptr);
        LO6RS_TEST_CHECK(dynamic_cast<const CPaletteEntry&>(*root_ptr).m_color == color);
    }
}
// Exercise the reflected point rather than a consumer-owned approximation.
static_assert(std::derived_from<CPoint<std::int32_t>, CObject>);
static void reflected_point() {
    using Point = CPoint<std::int32_t>;
    using Mode = DefaultSerializationTypes;
    const Point point{-3, 4};
    const CPoint2<std::int32_t> legacy{-3, 4};
    const auto& cls = Point::GetStaticClassInfo();
    LO6RS_TEST_CHECK(&point.GetClassInfo() == &cls && cls.properties().size() == 2);
    LO6RS_TEST_CHECK(&CPoint<double>::GetStaticClassInfo() != &cls);
    const CPoint<double> floating{1.25, -0.5};
    const CPoint2<double> legacy_floating{1.25, -0.5};
    for (auto f_ptr : formats()) {
        std::ostringstream before;
        point_type(float_type<double>())->write(before, &legacy_floating, *f_ptr, {});
        const auto mode = f_ptr == &format<CText>()     ? Mode::TEXT
                          : f_ptr == &format<CBinary>() ? Mode::BINARY
                                                        : Mode::WIRE;
        LO6RS_TEST_CHECK(floating.serialize(mode) == before.str());
        CPoint<double> decoded;
        std::istringstream in(before.str());
        decoded.deserialize(in, before.str().size(), mode);
        LO6RS_TEST_CHECK(decoded == floating);
    }
    Point edited;
    cls.property("m_y").set(edited, std::int32_t(13));
    LO6RS_TEST_CHECK(edited == Point(0, 13));
    const std::array<std::pair<unsigned int, std::string>, 3> defaults{
        {{Mode::TEXT, "[\n    -3;\n    4;\n]"},
         {Mode::BINARY, std::string("\x02\x00\x00\x00\xfd\xff\xff\xff\x04\x00\x00\x00", 12)},
         {Mode::WIRE, std::string("\x02\x05\x08", 3)}}};
    for (const auto& [mode, expected] : defaults) {
        LO6RS_TEST_CHECK(point.serialize(mode) == expected);
        std::istringstream in(expected + "!");
        Point restored;
        restored.deserialize(in, expected.size(), mode);
        LO6RS_TEST_CHECK(restored == point && in.get() == '!');
        for (std::size_t n = 0; n < expected.size(); ++n) {
            std::istringstream truncated(expected.substr(0, n));
            restored = {8, 9};
            LO6RS_TEST_THROWS(restored.deserialize(truncated, expected.size(), mode));
            LO6RS_TEST_CHECK(restored == Point(8, 9));
        }
    }
    auto coordinate_ptr = integer_type<std::int32_t>(-10, 10, 5);
    auto bridge_ptr = legacy_point_type(coordinate_ptr);
    LO6RS_TEST_CHECK(memory::any_cast<Point>(bridge_ptr->defaultValue()) == Point(5, 5));
    for (auto f_ptr : formats()) {
        std::ostringstream before, after;
        point_type(coordinate_ptr)->write(before, &legacy, *f_ptr, {});
        bridge_ptr->write(after, &point, *f_ptr, {});
        LO6RS_TEST_CHECK(before.str() == after.str());
        Point restored;
        std::istringstream input(before.str());
        bridge_ptr->read(input, &restored, *f_ptr, {});
        LO6RS_TEST_CHECK(restored == point);
        const Point outside{11, 0};
        LO6RS_TEST_THROWS(bridge_ptr->validate(&outside));
    }
    CSerializationRegistry registry;
    CReflectedRecordLayout swapped(cls);
    auto coordinate =
        record_integer<std::int32_t>(fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER));
    swapped.value("m_y", coordinate).value("m_x", coordinate);
    registry.registerClassLayout(Mode::WIRE, swapped);
    const std::string bytes("\x00\x04\xff\xfd", 4);
    LO6RS_TEST_CHECK(point.serialize(Mode::WIRE, registry) == bytes);
    Point restored;
    std::istringstream input(bytes + "!");
    restored.deserialize(input, bytes.size(), Mode::WIRE, registry);
    LO6RS_TEST_CHECK(restored == point && input.get() == '!');
    LO6RS_TEST_THROWS(Point(40000, 0).serialize(Mode::WIRE, registry));
    configure_dynamic_properties({{"text", string_type()}});
    restored.addDynamicProperty("Label", "text", std::string("Waypoint"));
    LO6RS_TEST_THROWS(restored.serialize(Mode::WIRE, registry));
    const auto text = restored.serialize(Mode::TEXT);
    Point text_point;
    std::istringstream text_in(text + "!");
    text_point.deserialize(text_in, text.size(), Mode::TEXT);
    LO6RS_TEST_CHECK(text_point == point && text_in.get() == '!' &&
                     text_point.dynamicProperty("Label").m_value.get<std::string>() == "Waypoint");
    std::ostringstream untouched;
    LO6RS_TEST_THROWS(bridge_ptr->write(untouched, &restored, format<CWire>(), {}));
    LO6RS_TEST_CHECK(untouched.str().empty());
    std::istringstream compact(bytes);
    LO6RS_TEST_THROWS(restored.deserialize(compact, bytes.size(), Mode::WIRE, registry));
    LO6RS_TEST_CHECK(compact.tellg() == 0);
    registry.removeClassMode(Mode::WIRE, cls);
    registry.registerOrdinaryClassMode(Mode::WIRE, cls);
    const auto full = restored.serialize(Mode::WIRE, registry);
    Point decorated;
    std::istringstream full_in(full);
    decorated.deserialize(full_in, full.size(), Mode::WIRE, registry);
    LO6RS_TEST_CHECK(decorated == point &&
                     decorated.dynamicProperty("Label").m_value.get<std::string>() == "Waypoint");
}
template <class Shape> static void check_point_pair_defaults(const Shape& shape) {
    using Mode = DefaultSerializationTypes;
    const std::array<std::pair<unsigned int, std::string>, 3> defaults{
        {{Mode::TEXT,
          "[\n    [\n        -3;\n        4;\n    ];\n    [\n        1;\n        -2;\n    ];\n]"},
         {Mode::BINARY,
          std::string("\x02\x00\x00\x00\x02\x00\x00\x00\xfd\xff\xff\xff\x04\x00\x00\x00"
                      "\x02\x00\x00\x00\x01\x00\x00\x00\xfe\xff\xff\xff",
                      28)},
         {Mode::WIRE, std::string("\x02\x02\x05\x08\x02\x02\x03", 7)}}};
    for (const auto& [mode, expected] : defaults) {
        LO6RS_TEST_CHECK(shape.serialize(mode) == expected);
        Shape restored;
        std::istringstream input(expected + "!");
        restored.deserialize(input, expected.size(), mode);
        LO6RS_TEST_CHECK(restored == shape && input.get() == '!');
        for (std::size_t n = 0; n < expected.size(); ++n) {
            std::istringstream truncated(expected.substr(0, n));
            LO6RS_TEST_THROWS(restored.deserialize(truncated, expected.size(), mode));
            LO6RS_TEST_CHECK(restored == shape);
        }
    }
}
static void reflected_point_pairs() {
    using T = std::int32_t;
    using Point = CPoint<T>;
    using Mode = DefaultSerializationTypes;
    const CLine<T> line{{-3, 4}, {1, -2}};
    const CRectangle<T> rect{{-3, 4}, {1, -2}};
    static_assert(std::derived_from<CLine<T>, CObject> &&
                  std::derived_from<CRectangle<T>, CObject>);
    LO6RS_TEST_CHECK(line.GetClassInfo().property("m_start").type().referencedClass() ==
                     &Point::GetStaticClassInfo());
    LO6RS_TEST_CHECK(rect.GetClassInfo().property("m_first").type().kind() == TypeKind::OBJECT);
    check_point_pair_defaults(line);
    check_point_pair_defaults(rect);
    CSerializationRegistry registry;
    auto before_ptr = registry.select(line, Mode::WIRE);
    CReflectedRecordLayout swapped(Point::GetStaticClassInfo());
    auto coordinate = record_integer<T>(fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER));
    swapped.value("m_y", coordinate).value("m_x", coordinate);
    registry.registerClassLayout(Mode::WIRE, swapped);
    const std::string alternate("\x02\x00\x04\xff\xfd\xff\xfe\x00\x01", 9);
    LO6RS_TEST_CHECK(line.serialize(Mode::WIRE, registry) == alternate);
    LO6RS_TEST_CHECK(rect.serialize(Mode::WIRE, registry) == alternate);
    LO6RS_TEST_CHECK(before_ptr->encodeObject(line) == line.serialize(Mode::WIRE));
    CLine<T> restored;
    std::istringstream input(alternate + "!");
    restored.deserialize(input, alternate.size(), Mode::WIRE, registry);
    LO6RS_TEST_CHECK(restored == line && input.get() == '!');
    restored.m_start.addDynamicProperty("Label", "text", std::string("Start"));
    LO6RS_TEST_THROWS(restored.serialize(Mode::WIRE, registry));
    std::istringstream compact(alternate);
    LO6RS_TEST_THROWS(restored.deserialize(compact, alternate.size(), Mode::WIRE, registry));
    LO6RS_TEST_CHECK(compact.tellg() == 0 && restored == line);
    LO6RS_TEST_CHECK(restored.m_start.dynamicProperty("Label").m_value.get<std::string>() ==
                     "Start");
    restored.addDynamicProperty("Description", "text", std::string("Entrance"));
    const auto text = restored.serialize(Mode::TEXT);
    const std::string golden = "[\n    [\n        -3;\n        4;\n    ] + {\n"
                               "        \"Label\" = \"text\" \"Start\";\n    };\n    [\n        "
                               "1;\n        -2;\n    ];\n] + {\n"
                               "    \"Description\" = \"text\" \"Entrance\";\n}";
    LO6RS_TEST_CHECK(text == golden);
    CLine<T> text_line;
    std::istringstream text_in(text + "!");
    text_line.deserialize(text_in, text.size(), Mode::TEXT);
    LO6RS_TEST_CHECK(
        text_line == line && text_in.get() == '!' &&
        text_line.m_start.dynamicProperty("Label").m_value.get<std::string>() == "Start" &&
        text_line.dynamicProperty("Description").m_value.get<std::string>() == "Entrance");
    for (std::size_t n = 0; n < text.size(); ++n) {
        std::istringstream truncated(text.substr(0, n));
        LO6RS_TEST_THROWS(text_line.deserialize(truncated, text.size(), Mode::TEXT));
        LO6RS_TEST_CHECK(
            text_line == line &&
            text_line.m_start.dynamicProperty("Label").m_value.get<std::string>() == "Start" &&
            text_line.dynamicProperty("Description").m_value.get<std::string>() == "Entrance");
    }
    CRectangle<T> decorated_rect = rect;
    decorated_rect.m_second.addDynamicProperty("Label", "text", std::string("Corner"));
    auto rect_text = decorated_rect.serialize(Mode::TEXT);
    CRectangle<T> rect_target;
    std::istringstream rect_in(rect_text);
    rect_target.deserialize(rect_in, rect_text.size(), Mode::TEXT);
    LO6RS_TEST_CHECK(rect_target == rect &&
                     rect_target.m_second.dynamicProperty("Label").m_value.get<std::string>() ==
                         "Corner");
    LO6RS_TEST_THROWS(decorated_rect.serialize(Mode::BINARY));
    LO6RS_TEST_THROWS(decorated_rect.serialize(Mode::WIRE));
    restored.eraseDynamicProperty("Description");
    // No implicit promotion from a selected point document to an inline body.
    registry.removeClassMode(Mode::WIRE, Point::GetStaticClassInfo());
    registry.registerOrdinaryClassMode(Mode::WIRE, Point::GetStaticClassInfo());
    LO6RS_TEST_THROWS(line.serialize(Mode::WIRE, registry));
    // Explicit full reflection for the enclosing line can retain the child's metadata.
    registry.registerOrdinaryClassMode(Mode::WIRE, CLine<T>::GetStaticClassInfo());
    const auto full = restored.serialize(Mode::WIRE, registry);
    CLine<T> decorated;
    std::istringstream full_in(full);
    decorated.deserialize(full_in, full.size(), Mode::WIRE, registry);
    LO6RS_TEST_CHECK(decorated == line &&
                     decorated.m_start.dynamicProperty("Label").m_value.get<std::string>() ==
                         "Start");
}
int main() {
    try {
        legacy_geometry_bodies();
        reflected_color();
        auto point_ptr = point_type(integer_type<int>(-100, 100, 5));
        LO6RS_TEST_CHECK(memory::any_cast<CPoint2<int>>(point_ptr->defaultValue()) ==
                         CPoint2<int>{5, 5});
        LO6RS_TEST_CHECK(point_ptr->elementType()->numericBounds()->m_maximum == 100);
        LO6RS_TEST_CHECK(memory::any_cast<CPoint2<int>>(point_ptr->compose({-1, 2})) ==
                         CPoint2<int>{-1, 2});
        LO6RS_TEST_THROWS(point_ptr->compose({1, 101}));
        LO6RS_TEST_THROWS(point_ptr->compose({1}));
        auto observed_ptr = memory::make_shared<CObservedComponent>();
        auto observed_point_ptr = point_type<int>(observed_ptr);
        memory::any boxed_point = CPoint2<int>{7, 8};
        const auto& native_point = memory::any_cast<const CPoint2<int>&>(boxed_point);
        observed_ptr->m_expectedSources = {&native_point.m_x, &native_point.m_y};
        auto components = observed_point_ptr->elements(boxed_point);
        LO6RS_TEST_CHECK(components.size() == 2);
        LO6RS_TEST_CHECK(memory::any_cast<int>(components[0]) == 7);
        LO6RS_TEST_CHECK(memory::any_cast<int>(components[1]) == 8);
        LO6RS_TEST_CHECK(observed_ptr->m_copies == 2 && observed_ptr->m_bOriginalSources);
        LO6RS_TEST_THROWS(observed_point_ptr->elements(memory::any(42)));
        auto color_ptr = rgba8_type();
        LO6RS_TEST_CHECK(memory::any_cast<CRgba8>(color_ptr->defaultValue()) ==
                         CRgba8{0, 0, 0, 255});
        auto text_ptr = cstring_type(12, true);
        auto required_ptr = cstring_type(2, false);
        LO6RS_TEST_CHECK(text_ptr->nullable() && !required_ptr->nullable());
        LO6RS_TEST_CHECK(memory::any_cast<CString>(text_ptr->defaultValue()).c_str() == nullptr);
        LO6RS_TEST_CHECK(
            std::string_view(memory::any_cast<CString>(required_ptr->defaultValue()).c_str())
                .empty());
        LO6RS_TEST_CHECK(CString{} != CString(""));
        LO6RS_TEST_CHECK(CString(static_cast<const char*>(nullptr)) == CString{});
        LO6RS_TEST_THROWS(CString(std::string_view("a\0b", 3)));
        LO6RS_TEST_THROWS(required_ptr->validateBoxed(CString{}));
        LO6RS_TEST_THROWS(required_ptr->validateBoxed(CString("abc")));
        CShape s;
        s.m_origin = {-3, 4};
        s.m_direction = {-0.5, 0.25};
        s.m_outline = {{1, 2}, {3, 4}, {-5, 6}};
        s.m_color = {1, 2, 3, 4};
        s.m_label = CString("polygon");
        for (auto f_ptr : formats()) {
            std::stringstream bytes;
            write_tree(bytes, s, *f_ptr);
            auto tree_ptr = read_tree(bytes, *f_ptr);
            auto& other = dynamic_cast<CShape&>(*tree_ptr);
            LO6RS_TEST_CHECK(other.m_origin == s.m_origin && other.m_direction == s.m_direction &&
                             other.m_outline == s.m_outline && other.m_color == s.m_color &&
                             other.m_label == s.m_label);
            for (auto v : {CString{}, CString(""), CString("ab")}) {
                std::ostringstream out;
                text_ptr->write(out, &v, *f_ptr, {});
                std::istringstream in(out.str());
                CString restored("before");
                text_ptr->read(in, &restored, *f_ptr, {});
                LO6RS_TEST_CHECK(restored == v);
                for (std::size_t i = 0; i < out.str().size(); ++i) {
                    std::istringstream truncated(out.str().substr(0, i));
                    restored = CString("before");
                    LO6RS_TEST_THROWS(text_ptr->read(truncated, &restored, *f_ptr, {}));
                    LO6RS_TEST_CHECK(restored == CString("before"));
                }
            }
            std::ostringstream out;
            auto overlong = CString("abc");
            text_ptr->write(out, &overlong, *f_ptr, {});
            std::istringstream in(out.str());
            CString unchanged("ok");
            LO6RS_TEST_THROWS(required_ptr->read(in, &unchanged, *f_ptr, {}));
            LO6RS_TEST_CHECK(unchanged == CString("ok"));
        }
        editor::CSession ed;
        ed.select(s);
        ed.editElement("origin", 1, 42);
        LO6RS_TEST_CHECK(s.m_origin == CPoint2<int>{-3, 42} && ed.undo() &&
                         s.m_origin == CPoint2<int>{-3, 4});
        ed.editPath("outline", {1, 0}, 9);
        LO6RS_TEST_CHECK(s.m_outline[1] == CPoint2<int>{9, 4} && ed.undo());
        ed.editElement("color", 3, std::uint8_t(128));
        LO6RS_TEST_CHECK(s.m_color.m_a == 128 && ed.undo() && s.m_color.m_a == 4);
        ed.edit("label", CString("new"));
        LO6RS_TEST_CHECK(s.m_label == CString("new") && ed.undo() &&
                         s.m_label == CString("polygon"));
        LO6RS_TEST_THROWS(ed.editElement("origin", 0, 101));
        LO6RS_TEST_CHECK(s.m_origin == CPoint2<int>{-3, 4});
        scripting::CSession js;
        auto token = js.bind(s);
        js.set(token, "origin", scripting::Array{7.0, 8.0});
        LO6RS_TEST_CHECK(s.m_origin == CPoint2<int>{7, 8});
        js.registerValueConversion<CString>(
            [](const CString& v) -> scripting::CValue {
                return v.c_str() ? scripting::CValue(std::string(v.c_str()))
                                 : scripting::CValue(std::monostate{});
            },
            [](const scripting::CValue& v) {
                return std::holds_alternative<std::monostate>(v)
                           ? CString{}
                           : CString(std::get<std::string>(v));
            });
        js.set(token, "label", std::string("script"));
        LO6RS_TEST_CHECK(s.m_label == CString("script"));
        js.set(token, "label", std::monostate{});
        LO6RS_TEST_CHECK(s.m_label == CString{});
        LO6RS_TEST_THROWS(js.set(token, "label", std::string(13, 'x')));
        LO6RS_TEST_CHECK(s.m_label == CString{});
        reflected_point();
        reflected_point_pairs();
        std::cout << "geometric values and safe C strings: pass\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
