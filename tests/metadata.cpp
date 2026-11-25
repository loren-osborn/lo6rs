#include <lorrs/metadata.hpp>
#include <iostream>
using namespace lorrs;
#define CHECK(...) do{if(!(__VA_ARGS__))throw std::runtime_error(#__VA_ARGS__);}while(false)
#define THROWS(...) do{bool caught=false;try{(void)(__VA_ARGS__);}catch(const std::exception&){caught=true;}CHECK(caught);}while(false)
struct Sample:CObject{int health=4;const Sample* peer=nullptr;LORRS_DECLARE_CLASS(Sample,CObject);};
LORRS_BEGIN_CLASS(Sample,"Sample")
 LORRS_PROPERTY(health,"Health",integer_type<int>(0,10));
 LORRS_PROPERTY(peer,"Peer",object_pointer_type<const Sample>());
LORRS_END_CLASS()
int main(){try{
 Sample a,b;a.peer=&b;editor::Session s;s.bind("a",a);s.bind("b",std::as_const(b));s.select(a);s.follow("peer");CHECK(s.read_only());CHECK(&s.inspect()==&b);THROWS(s.edit("health",5));CHECK(s.back());CHECK(!s.read_only());s.edit_text("peer","\"b\"");CHECK(a.peer==&b);
 metadata::Snapshot snapshot;editor::Session m;snapshot.attach(m);CHECK(m.read_only());CHECK(&m.inspect()==&snapshot.root());CHECK(m.text("human").find("LORRS Metadata")!=std::string::npos);
 auto* classes=snapshot.root().children.at(0);const metadata::Node* sample=nullptr;for(auto p:classes->children)if(p->programmatic=="Sample")sample=p;CHECK(sample);CHECK(sample->children.size()>=2);
 const metadata::Node* peer=nullptr;for(auto p:sample->children)if(p->programmatic=="peer")peer=p;CHECK(peer&&peer->children.size()==1);CHECK(peer->children[0]->references.at(0)==sample);
 m.follow_path("children",{0});CHECK(&m.inspect()==classes);CHECK(m.back());THROWS(m.edit("human",std::string("modified")));
 editor::CommandModel command(m);CHECK(!command.rows().empty());CHECK(command.execute("set human \"changed\"").message.find("Error")!=std::string::npos);
 std::cout<<"metadata: PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
