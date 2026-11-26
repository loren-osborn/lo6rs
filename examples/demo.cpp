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
struct Point { float x{},y{}; };
struct ModelTag {};
using ModelIndex=lo6rs::ListIndex<ModelTag>;
using ModelCatalog=lo6rs::resources::ResourceCatalog<std::string,ModelTag>;
lo6rs::resources::ResourceManager& resource_manager() {
    static lo6rs::resources::ResourceManager manager;
    return manager;
}
ModelCatalog& model_catalog() {
    static ModelCatalog catalog(resource_manager(),{"models","Models"});
    return catalog;
}
auto& models(){return model_catalog().list();}
}
// Value types do not need to derive from CObject. This codec composes the
// configured format's scalar operations and works for each built-in format.
namespace lo6rs::serialization {
template<class F> struct Codec<demo::Point,F> {
    static void write(std::ostream& out,const demo::Point& p,const Context& c) {
        F::begin_write(out);
        F::field_write(out,"X"); Codec<float,F>::write(out,p.x,c); F::field_end_write(out);
        F::field_write(out,"Y"); Codec<float,F>::write(out,p.y,c); F::field_end_write(out);
        F::end_write(out);
    }
    static demo::Point read(std::istream& in,const Context& c) {
        F::begin_read(in);
        F::field_read(in,"X"); auto x=Codec<float,F>::read(in,c); F::field_end_read(in);
        F::field_read(in,"Y"); auto y=Codec<float,F>::read(in,c); F::field_end_read(in);
        F::end_read(in);
        return {x,y};
    }
};
}
namespace demo {
struct Actor : lo6rs::CObject {
    std::string name="Guard";
    int health=75;
    Point position{4,8};
    ModelIndex model;
    Actor* target=nullptr;
    int damage(int amount) { health=std::max(0,health-amount); return health; }
    LO6RS_DECLARE_CLASS(Actor,lo6rs::CObject);
};
struct Hero : Actor { bool enabled=true; LO6RS_DECLARE_CLASS(Hero,Actor); };
}
LO6RS_DEFINE_UNKNOWN_OBJECT(demo::Actor, UnknownActor, "Unknown Actor")
LO6RS_BEGIN_CLASS(demo::Actor,"Actor")
    LO6RS_PROPERTY(name,"Name",lo6rs::string_type());
    LO6RS_PROPERTY(health,"Current Health",lo6rs::integer_type<int>(0,100));
    LO6RS_PROPERTY(position,"Position",lo6rs::value_type<demo::Point>());
    LO6RS_PROPERTY(model,"Model",lo6rs::list_item_type(&demo::models));
    LO6RS_PROPERTY(target,"Target",lo6rs::object_pointer_type<demo::Actor>());
    LO6RS_METHOD(damage,"Take Damage",lo6rs::integer_type<int>(0,100),lo6rs::integer_type<int>(0,100));
    LO6RS_PROFILE("legacy","Legacy Actor",{{"name","Name"},{"health","Hit Points"},{"position","Position"},{"model","Model"},{"target","Target"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(demo::Hero,"Hero")
    LO6RS_PROPERTY(enabled,"Enabled",lo6rs::boolean_type());
LO6RS_END_CLASS()
int main(int argc,char** argv) {
    using namespace lo6rs;
    try {
        auto texture=demo::resource_manager().add<std::string>({"texture","Texture"},8,[]{return std::make_unique<std::string>("pixels");});
        auto soldier=demo::model_catalog().add({"soldier","Soldier"},12,[]{return std::make_unique<std::string>("mesh data");},{texture.id()});
        demo::Hero hero; demo::Actor guard; hero.model=soldier; guard.model=soldier; hero.target=&guard;
        serialization::Context context;context.bind("hero",hero);context.bind("guard",guard);
        auto legacy=context;legacy.select(demo::Actor::static_class_info(),"legacy");
        if(argc>1&&std::string_view(argv[1])=="--legacy") {
            serialization::write_object(std::cout,hero,serialization::format<serialization::Text>(),legacy);return 0;
        }
        if(argc>1&&std::string_view(argv[1])=="--editor") {
            std::string_view backend_name=argc>2?argv[2]:"stream";
            editor::Session session;session.bind("hero",hero);session.bind("guard",guard);session.select(hero);
            if(backend_name=="stream"){editor::StreamBackend backend(std::cin,std::cout);session.present(backend);}
#ifdef LO6RS_DEMO_NCURSES
            else if(backend_name=="ncurses"){editor::NcursesBackend backend;session.present(backend);}
#endif
#ifdef LO6RS_DEMO_QT
            else if(backend_name=="qt"){QApplication app(argc,argv);editor::QtBackend backend;session.present(backend);}
#endif
            else throw std::invalid_argument("backend not built");
            std::cout<<"Health after editing: "<<hero.health<<'\n';return 0;
        }
#ifdef LO6RS_DEMO_DUKTAPE
        if(argc>1&&std::string_view(argv[1])=="--script") {
            scripting::DuktapeEngine js;js.bind("hero",hero);js.bind("guard",guard);js.bind_list_item("soldier",demo::models(),soldier.value());
            auto result=js.evaluate("hero.model = soldier; hero.target = guard; hero.damage(12)");
            std::cout<<"JavaScript returned "<<std::get<double>(result)<<'\n';return hero.health==63?0:1;
        }
#endif
        std::cout<<"Registered classes: "<<class_list().size()<<"\nRegistered lists: "<<list_list().size()<<'\n';
        for(auto format:serialization::formats()) {
            std::stringstream data;serialization::write_object(data,hero,*format,context);
            demo::Hero copy;serialization::Context reader;reader.bind("guard",guard);serialization::read_object(data,copy,*format,reader);
            if(copy.health!=hero.health||copy.model!=hero.model||copy.target!=&guard)return 1;
            std::cout<<format->label<<": "<<data.str().size()<<" bytes\n";
            if(format->human_readable)std::cout<<data.str();
        }
        {auto lease=demo::model_catalog().acquire(soldier);std::cout<<"Loaded "<<*lease<<"; retained bytes: "<<demo::resource_manager().resident_bytes()<<'\n';}
        demo::resource_manager().drain();
        std::cout<<"Resident bytes after eviction: "<<demo::resource_manager().resident_bytes()<<"; model still registered: "<<demo::models().valid(soldier)<<'\n';
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
