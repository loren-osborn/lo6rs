#include <lo6rs/editor.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::editor;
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
struct Sample : CObject {
    int x = 1, y = 2;
    LO6RS_DECLARE_CLASS(Sample, CObject);
};
LO6RS_BEGIN_CLASS(Sample, "Sample") LO6RS_PROPERTY(x, "X", integer_type<int>(0, 10));
LO6RS_PROPERTY(y, "Y", integer_type<int>(0, 10));
LO6RS_END_CLASS()
// Non-CObject value with its own complete, compositional codec. Its readable
// syntax is deliberately not the syntax of a reflected CObject.
struct Point {
    int x = 0, y = 0;
    bool operator==(const Point&) const = default;
};
namespace lo6rs::serialization {
template <class F> struct CCodec<Point, F> {
    static void write(std::ostream& s, const Point& p, const CContext& c) {
        CCodec<int, F>::write(s, p.x, c);
        if constexpr (F::human_readable)
            detail::put(s, ',');
        CCodec<int, F>::write(s, p.y, c);
    }
    static Point read(std::istream& s, const CContext& c) {
        auto x = CCodec<int, F>::read(s, c);
        if constexpr (F::human_readable)
            detail::expect(s, ',');
        return {x, CCodec<int, F>::read(s, c)};
    }
};
} // namespace lo6rs::serialization
struct Inline : CObject {
    int value = 1;
    LO6RS_DECLARE_CLASS(Inline, CObject);
};
LO6RS_BEGIN_CLASS(Inline, "Inline") LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_END_CLASS()
struct Scene : CObject {
    Point world{1, 2}, texture{3, 4};
    Inline contained;
    LO6RS_DECLARE_CLASS(Scene, CObject);
};
LO6RS_BEGIN_CLASS(Scene, "Scene")
LO6RS_PROPERTY(world, "World", value_type<Point>());
LO6RS_PROPERTY(texture, "Texture", value_type<Point>());
LO6RS_PROPERTY(contained, "Contained", object_type<Inline>());
LO6RS_END_CLASS()
struct First : CBackend {
    int prompts = 0;
    std::optional<std::string> text = "5";
    void present(CSession&) override {}
    std::optional<std::string> prompt(const CProperty&, std::string_view) override {
        ++prompts;
        return text;
    }
};
struct Second : First {};
int main() {
    try {
        CEditorRegistry registry;
        First a;
        Second b;
        Sample x;
        CSession session(&a, &registry);
        session.select(x);
        auto& p = x.classInfo().property("x");
        auto& q = x.classInfo().property("y");
        auto type = integer_type<int>(0, 10);
        std::vector<int> visited;
        auto record = [&](int level, int value, bool accept) {
            return [&, level, value, accept](CSession& s, CBackend&, const CProperty& field) {
                visited.push_back(level);
                if (accept)
                    s.edit(field.name().programmatic, value);
                return accept;
            };
        };
        registry.type(type, record(4, 4, true));
        registry.type_for<First>(type, record(3, 3, true));
        registry.property(p, record(2, 2, true));
        registry.property_for<First>(p, [&](CSession& s, CBackend&, const CProperty& f) {
            visited.push_back(1);
            if (!memory::any_cast<bool>(s.application_context()))
                return false;
            s.edit(f.name().programmatic, 9);
            return true;
        });
        session.application_context() = true;
        CHECK(session.edit_interactively("x", a) && x.x == 9 && visited == std::vector<int>{1});
        visited.clear();
        session.application_context() = false;
        CHECK(session.edit_interactively("x", a) && x.x == 2 &&
              visited == std::vector<int>({1, 2}));
        visited.clear();
        CHECK(session.edit_interactively("x", b) && x.x == 2 && visited == std::vector<int>{2});
        visited.clear();
        CHECK(session.edit_interactively("y", a) && x.y == 3 && visited == std::vector<int>{3});
        visited.clear();
        CHECK(session.edit_interactively("y", b) && x.y == 4 && visited == std::vector<int>{4});
        THROWS(registry.property(p, record(2, 2, true)));
        CHECK(session.undo() && x.y == 3);
        CEditorRegistry empty;
        CSession fallback(&a, &empty);
        fallback.select(x);
        CHECK(fallback.edit_interactively("y", a) && x.y == 5 && a.prompts == 1);
        a.text = "99";
        THROWS(fallback.edit_interactively("y", a));
        CHECK(x.y == 5);
        a.text.reset();
        CHECK(!fallback.edit_interactively("y", a) && x.y == 5);
        fallback.select(static_cast<const Sample&>(x));
        THROWS(fallback.edit_interactively("y", a));
        std::istringstream commands("edit y\n6\nquit\n");
        std::ostringstream output;
        CStreamBackend stream(commands, output);
        fallback.select(x);
        fallback.present(stream);
        CHECK(x.y == 6 && output.str().find("Y [5]") != std::string::npos);
        // The same custom value type has different property-specific controls.
        Scene scene;
        CEditorRegistry points;
        CSession scene_editor(&a, &points);
        scene_editor.select(scene);
        const auto& world = scene.classInfo().property("world");
        const auto& contained = scene.classInfo().property("contained");
        points.property_for<First>(world, [](CSession& s, CBackend&, const CProperty& f) {
            auto picked = memory::any_cast<Point>(&s.application_context());
            if (!picked)
                return false;
            s.edit(f.name().programmatic, *picked);
            return true;
        });
        points.type(value_type<Point>(), [](CSession& s, CBackend&, const CProperty& f) {
            s.edit(f.name().programmatic, Point{5, 6});
            return true;
        });
        points.property(contained, [](CSession& s, CBackend&, const CProperty& f) {
            Inline next;
            next.value = 8;
            s.edit(f.name().programmatic, next);
            return true;
        });
        scene_editor.application_context() = Point{9, 10};
        CHECK(scene_editor.edit_interactively("world") && scene.world == Point{9, 10});
        CHECK(scene_editor.edit_interactively("texture") && scene.texture == Point{5, 6});
        scene_editor.application_context().reset();
        CHECK(scene_editor.edit_interactively("world") && scene.world == Point{5, 6});
        CHECK(scene_editor.edit_interactively("contained") && scene.contained.value == 8);
        CHECK(scene_editor.undo() && scene.contained.value == 1);
        CSession point_fallback(&a);
        point_fallback.select(scene);
        a.text = "11,12";
        CHECK(point_fallback.edit_interactively("world") && scene.world == Point{11, 12});
        a.text = "11;12";
        THROWS(point_fallback.edit_interactively("world"));
        CHECK(scene.world == Point{11, 12});
        (void)q;
        std::cout << "editor overrides PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
