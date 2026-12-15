#include <lo6rs/lo6rs.hpp>
#ifdef LO6RS_DEMO_NCURSES
#include <lo6rs/backends/ncurses.hpp>
#endif
#ifdef LO6RS_DEMO_DUKTAPE
#include <lo6rs/duktape.hpp>
#endif
#ifdef LO6RS_DEMO_QT
#include <lo6rs/backends/qt.hpp>
#include <QApplication>
#endif
#include <iostream>
#include <sstream>

namespace demo {
struct CPoint {
    float m_x{}, m_y{};
};
struct CTextureTag {
    using Dependencies = lo6rs::resources::CDependencies<>;
};
using Textures = lo6rs::resources::StaticResourceList<std::string, CTextureTag>;
Textures& textures() {
    static Textures list({"textures", "Textures"});
    return list;
}
struct CModelTag {
    using Dependencies = lo6rs::resources::CDependencies<CTextureTag>;
};
using TextureRef = lo6rs::resources::CResourceIndex<textures, false, CModelTag>;
struct CModel {
    std::string m_mesh;
    TextureRef m_texture;
};
using Models = lo6rs::resources::StaticResourceList<CModel, CModelTag>;
Models& models() {
    (void)textures();
    static Models list({"models", "Models"});
    return list;
}
using ModelIndex = lo6rs::resources::CResourceIndex<models, true>;
} // namespace demo
// Value types do not need to derive from CObject. This codec composes the
// configured format's scalar operations and works for each built-in format.
namespace lo6rs::serialization {
template <class F> struct CCodec<demo::CPoint, F> {
    static void write(std::ostream& out, const demo::CPoint& p, const CContext& c) {
        F::beginWrite(out);
        F::fieldWrite(out, "X");
        CCodec<float, F>::write(out, p.m_x, c);
        F::fieldEndWrite(out);
        F::fieldWrite(out, "Y");
        CCodec<float, F>::write(out, p.m_y, c);
        F::fieldEndWrite(out);
        F::endWrite(out);
    }
    static demo::CPoint read(std::istream& in, const CContext& c) {
        F::beginRead(in);
        F::fieldRead(in, "X");
        auto x = CCodec<float, F>::read(in, c);
        F::fieldEndRead(in);
        F::fieldRead(in, "Y");
        auto y = CCodec<float, F>::read(in, c);
        F::fieldEndRead(in);
        F::endRead(in);
        return {x, y};
    }
};
} // namespace lo6rs::serialization
namespace demo {
struct CActor : lo6rs::CObject {
    std::string m_name = "Guard";
    int m_health = 75;
    CPoint m_position{4, 8};
    ModelIndex m_model;
    void setModel(int index) {
        LO6RS_SET_RESOURCE(m_model, index);
    }
    CActor* m_pTarget = nullptr;
    int damage(int amount) {
        m_health = std::max(0, m_health - amount);
        return m_health;
    }
    LO6RS_DECLARE_CLASS(CActor, lo6rs::CObject);
};
struct CHero : CActor {
    bool m_bEnabled = true;
    LO6RS_DECLARE_CLASS(CHero, CActor);
};
} // namespace demo
LO6RS_BEGIN_CLASS_NAMED(demo::CActor, "demo::Actor", "Actor")
LO6RS_PROPERTY_NAMED(m_name, "name", "Name", lo6rs::string_type());
LO6RS_PROPERTY_NAMED(m_health, "health", "Current Health", lo6rs::integer_type<int>(0, 100));
LO6RS_PROPERTY_NAMED(m_position, "position", "Position", lo6rs::value_type<demo::CPoint>());
LO6RS_RESOURCE_PROPERTY_NAMED(m_model, "model", "Model");
LO6RS_PROPERTY_NAMED(m_pTarget, "target", "Target", lo6rs::object_pointer_type<demo::CActor>());
LO6RS_METHOD(damage, "Take Damage", lo6rs::integer_type<int>(0, 100),
             lo6rs::integer_type<int>(0, 100));
LO6RS_PROFILE("legacy", "Legacy Actor",
              {{"name", "Name"},
               {"health", "Hit Points"},
               {"position", "Position"},
               {"model", "Model"},
               {"target", "Target"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(demo::CHero, "demo::Hero", "Hero")
LO6RS_PROPERTY_NAMED(m_bEnabled, "enabled", "Enabled", lo6rs::boolean_type());
LO6RS_END_CLASS()
int main(int argc, char** argv_ptr) {
    using namespace lo6rs;
    try {
        auto texture = demo::textures().appendNamed(
            "Texture", [] { return std::make_unique<std::string>("pixels"); });
        auto soldier = demo::models().appendNamed("Soldier", [texture] {
            return std::make_unique<demo::CModel>(
                demo::CModel{"mesh data", demo::TextureRef(texture)});
        });
        demo::textures().seal();
        demo::models().seal();
        resources::CMasterResourceList master(demo::models(), demo::textures());
        {
            demo::CHero hero;
            demo::CActor guard;
            hero.setModel(soldier);
            guard.setModel(soldier);
            hero.m_pTarget = &guard;
            if (demo::models().resident(soldier) || demo::textures().resident(texture) ||
                demo::models().count(soldier) != 2)
                return 1;
            serialization::CSerializationOptions context;
            context.bind("hero", hero);
            context.bind("guard", guard);
            auto legacy = context;
            legacy.select(demo::CActor::GetStaticClassInfo(), "legacy");
            if (argc > 1 && std::string_view(argv_ptr[1]) == "--legacy") {
                serialization::write_object(std::cout, hero,
                                            serialization::format<serialization::CText>(), legacy);
                return 0;
            }
            if (argc > 1 && std::string_view(argv_ptr[1]) == "--editor") {
                std::string_view backend_name = argc > 2 ? argv_ptr[2] : "stream";
                editor::CSession session;
                session.bind("hero", hero);
                session.bind("guard", guard);
                session.select(hero);
                if (backend_name == "stream") {
                    editor::CStreamBackend backend(std::cin, std::cout);
                    session.present(backend);
                }
#ifdef LO6RS_DEMO_NCURSES
                else if (backend_name == "ncurses") {
                    editor::CNcursesBackend backend;
                    session.present(backend);
                }
#endif
#ifdef LO6RS_DEMO_QT
                else if (backend_name == "qt") {
                    QApplication app(argc, argv_ptr);
                    editor::CQtBackend backend;
                    session.present(backend);
                }
#endif
                else
                    throw std::invalid_argument("backend not built");
                std::cout << "Health after editing: " << hero.m_health << '\n';
                return 0;
            }
#ifdef LO6RS_DEMO_DUKTAPE
            if (argc > 1 && std::string_view(argv_ptr[1]) == "--script") {
                scripting::CDuktapeEngine js;
                js.bind("hero", hero);
                js.bind("guard", guard);
                js.bindListItem("soldier", demo::models(), soldier);
                auto result = js.evaluate("hero.model = null; hero.model = soldier; hero.target = "
                                          "guard; hero.damage(12)");
                std::cout << "JavaScript returned " << std::get<double>(result) << '\n';
                return hero.m_health == 63 && hero.m_model.index() == soldier &&
                               demo::models().count(soldier) == 2 &&
                               !demo::models().resident(soldier)
                           ? 0
                           : 1;
            }
#endif
            std::cout << "Registered classes: " << class_list().size()
                      << "\nRegistered lists: " << list_list().size() << '\n';
            for (auto format_ptr : serialization::formats()) {
                std::stringstream data;
                serialization::write_object(data, hero, *format_ptr, context);
                demo::CHero copy;
                serialization::CSerializationOptions reader;
                reader.bind("guard", guard);
                serialization::read_object(data, copy, *format_ptr, reader);
                if (copy.m_health != hero.m_health ||
                    copy.m_model.index() != hero.m_model.index() || copy.m_pTarget != &guard)
                    return 1;
                std::cout << format_ptr->m_label << ": " << data.str().size() << " bytes\n";
                if (format_ptr->m_bHumanReadable)
                    std::cout << data.str();
            }
            if (demo::models().resident(soldier) || demo::textures().resident(texture))
                return 1;
            std::cout << "Loaded " << hero.m_model->m_mesh << " with " << *hero.m_model->m_texture
                      << '\n';
            if (!demo::models().resident(soldier) || !demo::textures().resident(texture) ||
                master.purge() != 0)
                return 1;
        }
        if (master.purge() != 2 || demo::models().resident(soldier) ||
            demo::textures().resident(texture) || !demo::models().validId(soldier))
            return 1;
        std::cout << "Payloads purged; model still registered: " << demo::models().validId(soldier)
                  << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
