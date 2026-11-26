#include <lorrs/scripting.hpp>
#include <lorrs/serialization.hpp>
#include <iostream>
using namespace lorrs; using namespace lorrs::scripting;
#define CHECK(...) do { if(!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while(false)
#define THROWS(...) do {bool caught=false;try{(void)(__VA_ARGS__);}catch(const std::exception&){caught=true;} CHECK(caught);}while(false)
struct Actor:CObject { int health=75; Actor* target=nullptr; std::string name="Guard"; int damage(int n){return health-=n;} void target_actor(Actor* a){target=a;} Actor* get_target()const{return target;} const Actor* const_target()const{return target;} int see(const Actor& a)const{return a.health;} Actor& self(){return *this;} LORRS_DECLARE_CLASS(Actor,CObject);};
struct Hero:Actor {LORRS_DECLARE_CLASS(Hero,Actor);};
struct Other:CObject {LORRS_DECLARE_CLASS(Other,CObject);};
LORRS_DEFINE_UNKNOWN_OBJECT(Actor, UnknownActor, "Unknown Actor")
LORRS_BEGIN_CLASS(Actor,"Actor")
 LORRS_PROPERTY(health,"Health",integer_type<int>(0,100));
 LORRS_PROPERTY(name,"Name",string_type());
 LORRS_PROPERTY(target,"Target",object_pointer_type<Actor>());
 LORRS_METHOD(damage,"Damage",integer_type<int>(),integer_type<int>(0,100));
 LORRS_METHOD(target_actor,"Target Actor",void_type(),object_pointer_type<Actor>());
 LORRS_METHOD(get_target,"Get Target",object_pointer_type<Actor>());
 LORRS_METHOD(const_target,"Const Target",object_pointer_type<const Actor>());
 LORRS_METHOD(see,"See",integer_type<int>(),object_type<Actor>());
 LORRS_METHOD(self,"Self",object_type<Actor>());
LORRS_END_CLASS()
LORRS_BEGIN_CLASS(Hero,"Hero") LORRS_END_CLASS()
LORRS_BEGIN_CLASS(Other,"Other") LORRS_END_CLASS()
int main(){try{
 Session s; Actor a; Hero b; Other o; auto ta=s.bind(a);auto tb=s.bind(b);auto to=s.bind(o); CHECK(s.bind(a)==ta);
 CHECK(std::get<double>(s.get(ta,"health"))==75);s.set(ta,"health",80.0);CHECK(a.health==80);
 THROWS(s.set(ta,"health",80.2));THROWS(s.set(ta,"health",101.0));THROWS(s.set(ta,"health",std::string("80")));CHECK(a.health==80);
 CHECK(std::get<double>(s.invoke(ta,"damage",{5.0}))==75);s.invoke(ta,"target_actor",{tb});CHECK(a.target==&b);CHECK(std::get<ObjectToken>(s.invoke(ta,"get_target",{}))==tb);
 THROWS(s.invoke(ta,"target_actor",{to}));s.set(ta,"target",tb);CHECK(std::get<ObjectToken>(s.get(ta,"target"))==tb);s.set(ta,"target",std::monostate{});CHECK(a.target==nullptr);
 auto dying=std::make_unique<Actor>();auto td=s.bind(*dying);dying.reset();THROWS(s.get(td,"health"));THROWS(s.invoke(td,"damage",{1.0}));
 CHECK(s.describe(ta).properties.size()==3);CHECK(s.describe(ta).methods.size()==6);
 s.set(ta,"target",tb);auto readonly=std::get<ObjectToken>(s.invoke(ta,"const_target",{}));CHECK(readonly!=tb);CHECK(std::get<double>(s.get(readonly,"health"))==75);THROWS(s.set(readonly,"health",10.0));THROWS(s.invoke(readonly,"damage",{5.0}));THROWS(s.set(ta,"target",readonly));CHECK(std::get<double>(s.invoke(ta,"see",{readonly}))==75);CHECK(std::get<ObjectToken>(s.invoke(tb,"self",{}))==tb);
 std::cout<<"scripting: PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
