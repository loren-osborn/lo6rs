#include <lorrs/duktape.hpp>
#include <iostream>
using namespace lorrs; using namespace lorrs::scripting;
#define CHECK(...) do { if(!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while(false)
#define THROWS(...) do {bool caught=false;try{(void)(__VA_ARGS__);}catch(const std::exception&){caught=true;} CHECK(caught);}while(false)
struct Actor:CObject{int health=75;Actor* target=nullptr;std::string name="Guard";int damage(int n){return health-=n;}Actor* get_target() const{return target;}LORRS_DECLARE_CLASS(Actor,CObject);};
struct Hero:Actor{LORRS_DECLARE_CLASS(Hero,Actor);};
struct Other:CObject{LORRS_DECLARE_CLASS(Other,CObject);};
LORRS_BEGIN_CLASS(Actor,"Actor")
 LORRS_PROPERTY(health,"Health",integer_type<int>(0,100));
 LORRS_PROPERTY(target,"Target",object_pointer_type<Actor>());
 LORRS_PROPERTY(name,"Name",string_type());
 LORRS_METHOD(damage,"Damage",integer_type<int>(),integer_type<int>(0,100));
 LORRS_METHOD(get_target,"Get Target",object_pointer_type<Actor>());
LORRS_END_CLASS()
LORRS_BEGIN_CLASS(Hero,"Hero") LORRS_END_CLASS()
LORRS_BEGIN_CLASS(Other,"Other") LORRS_END_CLASS()
int main(){try{
 DuktapeEngine js; Actor a;Hero b;Other o;js.bind("actor",a);js.bind("hero",b);js.bind("other",o);
 CHECK(std::get<double>(js.evaluate("actor.health"))==75);CHECK(std::get<double>(js.evaluate("actor.health=90; actor.damage(7)"))==83);CHECK(a.health==83);
 CHECK(std::get<bool>(js.evaluate("actor.target=hero; actor.get_target()===hero")));CHECK(a.target==&b);
 CHECK(std::get<std::string>(js.evaluate("actor.name='Captain'; actor.name"))=="Captain");CHECK(a.name=="Captain");
 THROWS(js.evaluate("actor.health=200"));THROWS(js.evaluate("actor.damage(0.5)"));THROWS(js.evaluate("actor.target=other"));THROWS(js.evaluate("actor.damage()"));CHECK(a.health==83);CHECK(a.target==&b);
 auto dying=std::make_unique<Actor>();js.bind("dying",*dying);dying.reset();THROWS(js.evaluate("dying.health"));
 CHECK(std::get<double>(js.evaluate("actor.health"))==83);
 std::cout<<"embedded Duktape: PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
