#include <lo6rs/editor.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::editor;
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
struct CSample : CObject {
    int m_x = 1, m_y = 2;
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY_NAMED(m_x, "x", "X", integer_type<int>(0, 10));
LO6RS_PROPERTY_NAMED(m_y, "y", "Y", integer_type<int>(0, 10));
LO6RS_END_CLASS()
// Non-CObject value with its own complete, compositional codec. Its readable
// syntax is deliberately not the syntax of a reflected CObject.
struct CPoint {
    int m_x = 0, m_y = 0;
    bool operator==(const CPoint&) const = default;
};
namespace lo6rs::serialization {
template <class F> struct CCodec<CPoint, F> {
    static void write(std::ostream& s, const CPoint& p, const CContext& c) {
        CCodec<int, F>::write(s, p.m_x, c);
        if constexpr (F::HUMAN_READABLE)
            detail::put(s, ',');
        CCodec<int, F>::write(s, p.m_y, c);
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
    int m_value = 1;
    LO6RS_DECLARE_CLASS(CInline, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CInline, "Inline", "Inline")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>(0, 10));
LO6RS_END_CLASS()
struct CScene : CObject {
    CPoint m_world{1, 2}, m_texture{3, 4};
    CInline m_contained;
    LO6RS_DECLARE_CLASS(CScene, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CScene, "Scene", "Scene")
LO6RS_PROPERTY_NAMED(m_world, "world", "World", value_type<CPoint>());
LO6RS_PROPERTY_NAMED(m_texture, "texture", "Texture", value_type<CPoint>());
LO6RS_PROPERTY_NAMED(m_contained, "contained", "Contained", object_type<CInline>());
LO6RS_END_CLASS()
struct CPromptBackend : CBackend {
    int m_prompts = 0;
    std::optional<std::string> m_text = "5";
    void present(CSession&) override {}
    std::optional<std::string> prompt(const CProperty&, std::string_view) override {
        ++m_prompts;
        return m_text;
    }
};
struct CFirst final : CTypedBackend<CFirst, CPromptBackend> {};
struct CSecond final : CTypedBackend<CSecond, CPromptBackend> {};
static_assert(TypedBackend<CFirst> && TypedBackend<CSecond> && !TypedBackend<CPromptBackend>);
struct CCustomStream final : CTypedBackend<CCustomStream, CStreamBackendBase> {
    CCustomStream(std::istream& in, std::ostream& out) : CTypedBackend(in, out) {}
};
static_assert(TypedBackend<CCustomStream> && TypedBackend<CStreamBackend> &&
              !TypedBackend<CStreamBackendBase>);
template <class UI> concept RegisterableBackend = requires(CEditorRegistry& registry,
                                                          const CProperty& property,
                                                          TypePtr type_ptr) {
    registry.propertyFor<UI>(property, {});
    registry.typeFor<UI>(type_ptr, {});
};
static_assert(RegisterableBackend<CFirst> && RegisterableBackend<CSecond> &&
              !RegisterableBackend<CPromptBackend>);
int main() {
    try {
        CEditorRegistry registry;
        CFirst a;
        CSecond b;
        CPromptBackend generic;
        CSample x;
        CSession session(&a, &registry);
        session.select(x);
        auto& p = x.classInfo().property("x");
        auto& q = x.classInfo().property("y");
        auto type_ptr = integer_type<int>(0, 10);
        std::vector<int> visited;
        auto record = [&](int level, int value, bool accept_bool) {
            return [&, level, value, accept_bool](CSession& s, CBackend&, const CProperty& field) {
                visited.push_back(level);
                if (accept_bool)
                    s.edit(field.name().m_programmatic, value);
                return accept_bool;
            };
        };
        registry.type(type_ptr, record(4, 4, true));
        registry.typeFor<CFirst>(type_ptr, record(3, 3, true));
        registry.property(p, record(2, 2, true));
        registry.propertyFor<CFirst>(p, [&](CSession& s, CBackend&, const CProperty& f) {
            visited.push_back(1);
            if (!memory::any_cast<bool>(s.applicationContext()))
                return false;
            s.edit(f.name().m_programmatic, 9);
            return true;
        });
        session.applicationContext() = true;
        LO6RS_TEST_CHECK(session.editInteractively("x", a) && x.m_x == 9 &&
                         visited == std::vector<int>{1});
        visited.clear();
        session.applicationContext() = false;
        LO6RS_TEST_CHECK(session.editInteractively("x", a) && x.m_x == 2 &&
                         visited == std::vector<int>({1, 2}));
        visited.clear();
        LO6RS_TEST_CHECK(session.editInteractively("x", b) && x.m_x == 2 &&
                         visited == std::vector<int>{2});
        visited.clear();
        LO6RS_TEST_CHECK(session.editInteractively("y", a) && x.m_y == 3 &&
                         visited == std::vector<int>{3});
        visited.clear();
        LO6RS_TEST_CHECK(session.editInteractively("y", b) && x.m_y == 4 &&
                         visited == std::vector<int>{4});
        LO6RS_TEST_THROWS(registry.property(p, record(2, 2, true)));
        LO6RS_TEST_THROWS(registry.propertyFor<CFirst>(p, record(1, 1, true)));
        LO6RS_TEST_THROWS(registry.typeFor<CFirst>(type_ptr, record(3, 3, true)));
        LO6RS_TEST_CHECK(session.undo() && x.m_y == 3);
        visited.clear();
        LO6RS_TEST_CHECK(session.editInteractively("x", generic) && x.m_x == 2 &&
                         visited == std::vector<int>{2});
        CEditorRegistry empty;
        CSession fallback(&a, &empty);
        fallback.select(x);
        LO6RS_TEST_CHECK(fallback.editInteractively("y", a) && x.m_y == 5 && a.m_prompts == 1);
        a.m_text = "99";
        LO6RS_TEST_THROWS(fallback.editInteractively("y", a));
        LO6RS_TEST_CHECK(x.m_y == 5);
        a.m_text.reset();
        LO6RS_TEST_CHECK(!fallback.editInteractively("y", a) && x.m_y == 5);
        fallback.select(static_cast<const CSample&>(x));
        LO6RS_TEST_THROWS(fallback.editInteractively("y", a));
        std::istringstream commands("edit y\n6\nquit\n");
        std::ostringstream output;
        CStreamBackend stream(commands, output);
        CCustomStream custom_stream(commands, output);
        LO6RS_TEST_CHECK(stream.editorType() == ilcpl::type_id<CStreamBackend>() &&
                         custom_stream.editorType() == ilcpl::type_id<CCustomStream>() &&
                         stream.editorType() != custom_stream.editorType());
        fallback.select(x);
        fallback.present(stream);
        LO6RS_TEST_CHECK(x.m_y == 6 && output.str().find("Y [5]") != std::string::npos);
        // The same custom value type has different property-specific controls.
        CScene scene;
        CEditorRegistry points;
        CSession scene_editor(&a, &points);
        scene_editor.select(scene);
        const auto& world = scene.classInfo().property("world");
        const auto& contained = scene.classInfo().property("contained");
        points.propertyFor<CFirst>(world, [](CSession& s, CBackend&, const CProperty& f) {
            auto picked_ptr = memory::any_cast<CPoint>(&s.applicationContext());
            if (!picked_ptr)
                return false;
            s.edit(f.name().m_programmatic, *picked_ptr);
            return true;
        });
        points.type(value_type<CPoint>(), [](CSession& s, CBackend&, const CProperty& f) {
            s.edit(f.name().m_programmatic, CPoint{5, 6});
            return true;
        });
        points.property(contained, [](CSession& s, CBackend&, const CProperty& f) {
            CInline next;
            next.m_value = 8;
            s.edit(f.name().m_programmatic, next);
            return true;
        });
        scene_editor.applicationContext() = CPoint{9, 10};
        LO6RS_TEST_CHECK(scene_editor.editInteractively("world") && scene.m_world == CPoint{9, 10});
        LO6RS_TEST_CHECK(scene_editor.editInteractively("texture") &&
                         scene.m_texture == CPoint{5, 6});
        scene_editor.applicationContext().reset();
        LO6RS_TEST_CHECK(scene_editor.editInteractively("world") && scene.m_world == CPoint{5, 6});
        LO6RS_TEST_CHECK(scene_editor.editInteractively("contained") &&
                         scene.m_contained.m_value == 8);
        LO6RS_TEST_CHECK(scene_editor.undo() && scene.m_contained.m_value == 1);
        CSession point_fallback(&a);
        point_fallback.select(scene);
        a.m_text = "11,12";
        LO6RS_TEST_CHECK(point_fallback.editInteractively("world") &&
                         scene.m_world == CPoint{11, 12});
        a.m_text = "11;12";
        LO6RS_TEST_THROWS(point_fallback.editInteractively("world"));
        LO6RS_TEST_CHECK(scene.m_world == CPoint{11, 12});
        (void)q;
        std::cout << "editor overrides PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
