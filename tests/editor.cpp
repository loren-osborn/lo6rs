#include <lorrs/editor.hpp>
#include <iostream>
using namespace lorrs; using namespace lorrs::editor;
#define CHECK(...) do { if(!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while(false)
#define THROWS(...) do {bool caught=false;try{(void)(__VA_ARGS__);}catch(const std::exception&){caught=true;} CHECK(caught);}while(false)
struct Node:CObject {int health=75;Node* other=nullptr; std::array<int,2> scores{1,2}; int increment(int x){return health+=x;} LORRS_DECLARE_CLASS(Node,CObject);};
LORRS_BEGIN_CLASS(Node,"Node")
 LORRS_PROPERTY(health,"Health",integer_type<int>(0,100));
 LORRS_PROPERTY(other,"Other",object_pointer_type<Node>());
 LORRS_PROPERTY(scores,"Scores",array_type<int,2>(integer_type<int>(0,10)));
 LORRS_METHOD(increment,"Increment",integer_type<int>(),integer_type<int>());
LORRS_END_CLASS()
struct TestBackend:Backend {std::vector<std::string> names; void present(Session& s) override {for(auto& p:s.fields())names.push_back(p.name.human);s.edit("health",std::any(90));}};
int main(){try {
 Node a,b;a.other=&b;b.other=&a;Session s;s.select(a);s.bind("a",a);s.bind("b",b);
 TestBackend backend;s.present(backend);CHECK(backend.names==std::vector<std::string>({"Health","Other","Scores"}));CHECK(a.health==90);
 THROWS(s.edit("health",std::any(101))); CHECK(a.health==90); CHECK(s.undo());CHECK(a.health==75);CHECK(s.redo());CHECK(a.health==90);
 s.edit_text("health","80");CHECK(a.health==80);THROWS(s.edit_text("health","10 trailing"));CHECK(a.health==80);
 s.edit_element("scores",1,std::any(7));CHECK(a.scores[1]==7);THROWS(s.edit_element("scores",0,std::any(11)));CHECK(s.undo());CHECK(a.scores[1]==2);
 s.follow("other");CHECK(&s.selected()==&b);s.follow("other");CHECK(&s.selected()==&a);CHECK(s.back());CHECK(&s.selected()==&b);
 CHECK(std::any_cast<int>(s.invoke("increment",{5}))==80);
 auto dying=std::make_unique<Node>();s.select(*dying);s.edit("health",std::any(10));dying.reset();THROWS(s.selected());THROWS(s.undo());
 std::cout<<"editor: PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
