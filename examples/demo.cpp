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
    float x{}, y{};
};
struct CTextureTag {
    using dependencies = lo6rs::resources::CDependencies<>;
};
using Textures = lo6rs::resources::StaticResourceList<std::string, CTextureTag>;
Textures& textures() {
    static Textures list({"textures", "Textures"});
    return list;
}
struct CModelTag {
    using dependencies = lo6rs::resources::CDependencies<CTextureTag>;
};
using TextureRef = lo6rs::resources::CResourceIndex<textures, false, CModelTag>;
struct CModel {
    std::string mesh;
    TextureRef texture;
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
        CCodec<float, F>::write(out, p.x, c);
        F::fieldEndWrite(out);
        F::fieldWrite(out, "Y");
        CCodec<float, F>::write(out, p.y, c);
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
    std::string name = "Guard";
    int health = 75;
    CPoint position{4, 8};
    ModelIndex model;
    void set_model(int index) {
        LO6RS_SET_RESOURCE(model, index);
    }
    CActor* target = nullptr;
    int damage(int amount) {
        health = std::max(0, health - amount);
        return health;
    }
    LO6RS_DECLARE_CLASS(CActor, lo6rs::CObject);
};
struct CHero : CActor {
    bool enabled = true;
    LO6RS_DECLARE_CLASS(CHero, CActor);
};
} // namespace demo
LO6RS_BEGIN_CLASS_NAMED(demo::CActor, "demo::Actor", "Actor")
LO6RS_PROPERTY(name, "Name", lo6rs::string_type());
LO6RS_PROPERTY(health, "Current Health", lo6rs::integer_type<int>(0, 100));
LO6RS_PROPERTY(position, "Position", lo6rs::value_type<demo::CPoint>());
LO6RS_RESOURCE_PROPERTY(model, "Model");
LO6RS_PROPERTY(target, "Target", lo6rs::object_pointer_type<demo::CActor>());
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
LO6RS_PROPERTY(enabled, "Enabled", lo6rs::boolean_type());
LO6RS_END_CLASS()
int main(int argc, char** argv) {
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
            hero.set_model(soldier);
            guard.set_model(soldier);
            hero.target = &guard;
            if (demo::models().resident(soldier) || demo::textures().resident(texture) ||
                demo::models().count(soldier) != 2)
                return 1;
            serialization::CContext context;
            context.bind("hero", hero);
            context.bind("guard", guard);
            auto legacy = context;
            legacy.select(demo::CActor::staticClassInfo(), "legacy");
            if (argc > 1 && std::string_view(argv[1]) == "--legacy") {
                serialization::write_object(std::cout, hero,
                                            serialization::format<serialization::CText>(), legacy);
                return 0;
            }
            if (argc > 1 && std::string_view(argv[1]) == "--editor") {
                std::string_view backend_name = argc > 2 ? argv[2] : "stream";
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
                    QApplication app(argc, argv);
                    editor::CQtBackend backend;
                    session.present(backend);
                }
#endif
                else
                    throw std::invalid_argument("backend not built");
                std::cout << "Health after editing: " << hero.health << '\n';
                return 0;
            }
#ifdef LO6RS_DEMO_DUKTAPE
            if (argc > 1 && std::string_view(argv[1]) == "--script") {
                scripting::CDuktapeEngine js;
                js.bind("hero", hero);
                js.bind("guard", guard);
                js.bind_list_item("soldier", demo::models(), soldier);
                auto result = js.evaluate("hero.model = null; hero.model = soldier; hero.target = "
                                          "guard; hero.damage(12)");
                std::cout << "JavaScript returned " << std::get<double>(result) << '\n';
                return hero.health == 63 && hero.model.index() == soldier &&
                               demo::models().count(soldier) == 2 &&
                               !demo::models().resident(soldier)
                           ? 0
                           : 1;
            }
#endif
            std::cout << "Registered classes: " << class_list().size()
                      << "\nRegistered lists: " << list_list().size() << '\n';
            for (auto format : serialization::formats()) {
                std::stringstream data;
                serialization::write_object(data, hero, *format, context);
                demo::CHero copy;
                serialization::CContext reader;
                reader.bind("guard", guard);
                serialization::read_object(data, copy, *format, reader);
                if (copy.health != hero.health || copy.model.index() != hero.model.index() ||
                    copy.target != &guard)
                    return 1;
                std::cout << format->m_label << ": " << data.str().size() << " bytes\n";
                if (format->m_bHumanReadable)
                    std::cout << data.str();
            }
            if (demo::models().resident(soldier) || demo::textures().resident(texture))
                return 1;
            std::cout << "Loaded " << hero.model->mesh << " with " << *hero.model->texture << '\n';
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
