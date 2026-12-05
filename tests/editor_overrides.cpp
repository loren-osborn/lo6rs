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
struct CSample : CObject {
    int x = 1, y = 2;
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample") LO6RS_PROPERTY(x, "X", integer_type<int>(0, 10));
LO6RS_PROPERTY(y, "Y", integer_type<int>(0, 10));
LO6RS_END_CLASS()
// Non-CObject value with its own complete, compositional codec. Its readable
// syntax is deliberately not the syntax of a reflected CObject.
struct CPoint {
    int x = 0, y = 0;
    bool operator==(const CPoint&) const = default;
};
namespace lo6rs::serialization {
template <class F> struct CCodec<CPoint, F> {
    static void write(std::ostream& s, const CPoint& p, const CContext& c) {
        CCodec<int, F>::write(s, p.x, c);
        if constexpr (F::HUMAN_READABLE)
            detail::put(s, ',');
        CCodec<int, F>::write(s, p.y, c);
    }
    static CPoint read(std::istream& s, const CContext& c) {
        auto x = CCodec<int, F>::read(s, c);
        if constexpr (F::HUMAN_READABLE)
            detail::expect(s, ',');
        return {x, CCodec<int, F>::read(s, c)};
    }
};
} // namespace lo6rs::serialization
struct CInline : CObject {
    int value = 1;
    LO6RS_DECLARE_CLASS(CInline, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CInline, "Inline", "Inline") LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_END_CLASS()
struct CScene : CObject {
    CPoint world{1, 2}, texture{3, 4};
    CInline contained;
    LO6RS_DECLARE_CLASS(CScene, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CScene, "Scene", "Scene")
LO6RS_PROPERTY(world, "World", value_type<CPoint>());
LO6RS_PROPERTY(texture, "Texture", value_type<CPoint>());
LO6RS_PROPERTY(contained, "Contained", object_type<CInline>());
LO6RS_END_CLASS()
struct CFirst : CBackend {
    int prompts = 0;
    std::optional<std::string> text = "5";
    void present(CSession&) override {}
    std::optional<std::string> prompt(const CProperty&, std::string_view) override {
        ++prompts;
        return text;
    }
};
struct CSecond : CFirst {};
int main() {
    try {
        CEditorRegistry registry;
        CFirst a;
        CSecond b;
        CSample x;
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
                    s.edit(field.name().m_programmatic, value);
                return accept;
            };
        };
        registry.type(type, record(4, 4, true));
        registry.type_for<CFirst>(type, record(3, 3, true));
        registry.property(p, record(2, 2, true));
        registry.property_for<CFirst>(p, [&](CSession& s, CBackend&, const CProperty& f) {
            visited.push_back(1);
            if (!memory::any_cast<bool>(s.applicationContext()))
                return false;
            s.edit(f.name().m_programmatic, 9);
            return true;
        });
        session.applicationContext() = true;
        CHECK(session.editInteractively("x", a) && x.x == 9 && visited == std::vector<int>{1});
        visited.clear();
        session.applicationContext() = false;
        CHECK(session.editInteractively("x", a) && x.x == 2 &&
              visited == std::vector<int>({1, 2}));
        visited.clear();
        CHECK(session.editInteractively("x", b) && x.x == 2 && visited == std::vector<int>{2});
        visited.clear();
        CHECK(session.editInteractively("y", a) && x.y == 3 && visited == std::vector<int>{3});
        visited.clear();
        CHECK(session.editInteractively("y", b) && x.y == 4 && visited == std::vector<int>{4});
        THROWS(registry.property(p, record(2, 2, true)));
        CHECK(session.undo() && x.y == 3);
        CEditorRegistry empty;
        CSession fallback(&a, &empty);
        fallback.select(x);
        CHECK(fallback.editInteractively("y", a) && x.y == 5 && a.prompts == 1);
        a.text = "99";
        THROWS(fallback.editInteractively("y", a));
        CHECK(x.y == 5);
        a.text.reset();
        CHECK(!fallback.editInteractively("y", a) && x.y == 5);
        fallback.select(static_cast<const CSample&>(x));
        THROWS(fallback.editInteractively("y", a));
        std::istringstream commands("edit y\n6\nquit\n");
        std::ostringstream output;
        CStreamBackend stream(commands, output);
        fallback.select(x);
        fallback.present(stream);
        CHECK(x.y == 6 && output.str().find("Y [5]") != std::string::npos);
        // The same custom value type has different property-specific controls.
        CScene scene;
        CEditorRegistry points;
        CSession scene_editor(&a, &points);
        scene_editor.select(scene);
        const auto& world = scene.classInfo().property("world");
        const auto& contained = scene.classInfo().property("contained");
        points.property_for<CFirst>(world, [](CSession& s, CBackend&, const CProperty& f) {
            auto picked = memory::any_cast<CPoint>(&s.applicationContext());
            if (!picked)
                return false;
            s.edit(f.name().m_programmatic, *picked);
            return true;
        });
        points.type(value_type<CPoint>(), [](CSession& s, CBackend&, const CProperty& f) {
            s.edit(f.name().m_programmatic, CPoint{5, 6});
            return true;
        });
        points.property(contained, [](CSession& s, CBackend&, const CProperty& f) {
            CInline next;
            next.value = 8;
            s.edit(f.name().m_programmatic, next);
            return true;
        });
        scene_editor.applicationContext() = CPoint{9, 10};
        CHECK(scene_editor.editInteractively("world") && scene.world == CPoint{9, 10});
        CHECK(scene_editor.editInteractively("texture") && scene.texture == CPoint{5, 6});
        scene_editor.applicationContext().reset();
        CHECK(scene_editor.editInteractively("world") && scene.world == CPoint{5, 6});
        CHECK(scene_editor.editInteractively("contained") && scene.contained.value == 8);
        CHECK(scene_editor.undo() && scene.contained.value == 1);
        CSession point_fallback(&a);
        point_fallback.select(scene);
        a.text = "11,12";
        CHECK(point_fallback.editInteractively("world") && scene.world == CPoint{11, 12});
        a.text = "11;12";
        THROWS(point_fallback.editInteractively("world"));
        CHECK(scene.world == CPoint{11, 12});
        (void)q;
        std::cout << "editor overrides PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
