#include <lorrs/duktape.hpp>
#include <iostream>
using namespace lorrs; using namespace lorrs::scripting;
#define CHECK(...) do { if(!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while(false)
#define THROWS(...) do {bool caught=false;try{(void)(__VA_ARGS__);}catch(const std::exception&){caught=true;} CHECK(caught);}while(false)
struct Actor:CObject{int health=75;Actor* target=nullptr;std::string name="Guard";std::vector<std::optional<int>> values{1,2};std::vector<Actor*> targets;int damage(int n){return health-=n;}Actor* get_target() const{return target;}LORRS_DECLARE_CLASS(Actor,CObject);};
struct Hero:Actor{LORRS_DECLARE_CLASS(Hero,Actor);};
struct Other:CObject{LORRS_DECLARE_CLASS(Other,CObject);};
LORRS_DEFINE_UNKNOWN_OBJECT(Actor, UnknownActor, "Unknown Actor")
LORRS_BEGIN_CLASS(Actor,"Actor")
 LORRS_PROPERTY(health,"Health",integer_type<int>(0,100));
 LORRS_PROPERTY(target,"Target",object_pointer_type<Actor>());
 LORRS_PROPERTY(name,"Name",string_type());
 LORRS_PROPERTY(values,"Values",sequence_type<std::optional<int>>(optional_type<int>(integer_type<int>(0,10))));
 LORRS_PROPERTY(targets,"Targets",sequence_type<Actor*>(object_pointer_type<Actor>()));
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
 CHECK(std::get<bool>(js.evaluate("actor.values=[3,null,7]; actor.values[0]===3 && actor.values[1]===null && actor.values[2]===7")));CHECK(a.values[1]==std::nullopt);
 CHECK(std::get<bool>(js.evaluate("actor.targets=[hero,actor,null]; actor.targets[0]===hero && actor.targets[1]===actor && actor.targets[2]===null")));CHECK(a.targets[0]==&b);
 THROWS(js.evaluate("actor.values=[11]"));THROWS(js.evaluate("actor.targets=[other]"));THROWS(js.evaluate("var cycle=[]; cycle.push(cycle); actor.values=cycle"));CHECK(a.values.size()==3&&a.targets.size()==3);
 auto dying=std::make_unique<Actor>();js.bind("dying",*dying);dying.reset();THROWS(js.evaluate("dying.health"));
 CHECK(std::get<double>(js.evaluate("actor.health"))==83);
 std::cout<<"embedded Duktape: PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
