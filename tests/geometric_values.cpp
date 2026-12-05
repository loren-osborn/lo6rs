#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
class CObservedComponent final : public CNativeType<int> {
public:
    std::vector<const void*> expected_sources;
    mutable std::size_t copies = 0;
    mutable bool original_sources = true;
    memory::any copyValue(const void* source) const override {
        original_sources = original_sources && copies < expected_sources.size() &&
                           source == expected_sources[copies];
        ++copies;
        return CNativeType<int>::copyValue(source);
    }
};
struct CShape : CObject {
    CPoint2<int> origin;
    CPoint2<double> direction;
    std::vector<CPoint2<int>> outline;
    CRgba8 color;
    CString label;
    LO6RS_DECLARE_CLASS(CShape, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CShape, "Shape", "Shape")
LO6RS_PROPERTY(origin, "Origin", point_type(integer_type<int>(-100, 100, 5)));
LO6RS_PROPERTY(direction, "Direction", point_type(float_type<double>(-1, 1)));
LO6RS_PROPERTY(outline, "Outline", polygon_type(integer_type<int>(-100, 100)));
LO6RS_PROPERTY(color, "Color", rgba8_type());
LO6RS_PROPERTY(label, "Label", cstring_type(12, true));
LO6RS_END_CLASS()
int main() {
    try {
        auto point = point_type(integer_type<int>(-100, 100, 5));
        CHECK(memory::any_cast<CPoint2<int>>(point->defaultValue()) == CPoint2<int>{5, 5});
        CHECK(point->elementType()->numericBounds()->m_maximum == 100);
        CHECK(memory::any_cast<CPoint2<int>>(point->compose({-1, 2})) == CPoint2<int>{-1, 2});
        THROWS(point->compose({1, 101}));
        THROWS(point->compose({1}));
        auto observed = memory::make_shared<CObservedComponent>();
        auto observed_point = point_type<int>(observed);
        memory::any boxed_point = CPoint2<int>{7, 8};
        const auto& native_point = memory::any_cast<const CPoint2<int>&>(boxed_point);
        observed->expected_sources = {&native_point.m_x, &native_point.m_y};
        auto components = observed_point->elements(boxed_point);
        CHECK(components.size() == 2);
        CHECK(memory::any_cast<int>(components[0]) == 7);
        CHECK(memory::any_cast<int>(components[1]) == 8);
        CHECK(observed->copies == 2 && observed->original_sources);
        THROWS(observed_point->elements(memory::any(42)));
        auto color = rgba8_type();
        CHECK(memory::any_cast<CRgba8>(color->defaultValue()) == CRgba8{0, 0, 0, 255});
        auto text = cstring_type(12, true);
        auto required = cstring_type(2, false);
        CHECK(text->nullable() && !required->nullable());
        CHECK(memory::any_cast<CString>(text->defaultValue()).c_str() == nullptr);
        CHECK(
            std::string_view(memory::any_cast<CString>(required->defaultValue()).c_str()).empty());
        CHECK(CString{} != CString(""));
        CHECK(CString(static_cast<const char*>(nullptr)) == CString{});
        THROWS(CString(std::string_view("a\0b", 3)));
        THROWS(required->validateBoxed(CString{}));
        THROWS(required->validateBoxed(CString("abc")));
        CShape s;
        s.origin = {-3, 4};
        s.direction = {-0.5, 0.25};
        s.outline = {{1, 2}, {3, 4}, {-5, 6}};
        s.color = {1, 2, 3, 4};
        s.label = CString("polygon");
        for (auto f : formats()) {
            std::stringstream bytes;
            write_tree(bytes, s, *f);
            auto tree = read_tree(bytes, *f);
            auto& other = dynamic_cast<CShape&>(*tree);
            CHECK(other.origin == s.origin && other.direction == s.direction &&
                  other.outline == s.outline && other.color == s.color && other.label == s.label);
            for (auto v : {CString{}, CString(""), CString("ab")}) {
                std::ostringstream out;
                text->write(out, &v, *f, {});
                std::istringstream in(out.str());
                CString restored("before");
                text->read(in, &restored, *f, {});
                CHECK(restored == v);
                for (std::size_t i = 0; i < out.str().size(); ++i) {
                    std::istringstream truncated(out.str().substr(0, i));
                    restored = CString("before");
                    THROWS(text->read(truncated, &restored, *f, {}));
                    CHECK(restored == CString("before"));
                }
            }
            std::ostringstream out;
            auto overlong = CString("abc");
            text->write(out, &overlong, *f, {});
            std::istringstream in(out.str());
            CString unchanged("ok");
            THROWS(required->read(in, &unchanged, *f, {}));
            CHECK(unchanged == CString("ok"));
        }
        editor::CSession ed;
        ed.select(s);
        ed.editElement("origin", 1, 42);
        CHECK(s.origin == CPoint2<int>{-3, 42} && ed.undo() && s.origin == CPoint2<int>{-3, 4});
        ed.editPath("outline", {1, 0}, 9);
        CHECK(s.outline[1] == CPoint2<int>{9, 4} && ed.undo());
        ed.editElement("color", 3, std::uint8_t(128));
        CHECK(s.color.m_a == 128 && ed.undo() && s.color.m_a == 4);
        ed.edit("label", CString("new"));
        CHECK(s.label == CString("new") && ed.undo() && s.label == CString("polygon"));
        THROWS(ed.editElement("origin", 0, 101));
        CHECK(s.origin == CPoint2<int>{-3, 4});
        scripting::CSession js;
        auto token = js.bind(s);
        js.set(token, "origin", scripting::Array{7.0, 8.0});
        CHECK(s.origin == CPoint2<int>{7, 8});
        js.register_value_conversion<CString>(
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
        CHECK(s.label == CString("script"));
        js.set(token, "label", std::monostate{});
        CHECK(s.label == CString{});
        THROWS(js.set(token, "label", std::string(13, 'x')));
        CHECK(s.label == CString{});
        std::cout << "geometric values and safe C strings: pass\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
