#include <lo6rs/metadata.hpp>
#include <iostream>
using namespace lo6rs;
#define CHECK(...) do{if(!(__VA_ARGS__))throw std::runtime_error(#__VA_ARGS__);}while(false)
#define THROWS(...) do{bool caught=false;try{(void)(__VA_ARGS__);}catch(const std::exception&){caught=true;}CHECK(caught);}while(false)
struct Sample:CObject{int health=4;const Sample* peer=nullptr;LO6RS_DECLARE_CLASS(Sample,CObject);};
LO6RS_DEFINE_UNKNOWN_OBJECT(Sample, UnknownSample, "Unknown Sample")
LO6RS_BEGIN_CLASS(Sample,"Sample")
 LO6RS_PROPERTY(health,"Health",integer_type<int>(0,10));
 LO6RS_PROPERTY(peer,"Peer",object_pointer_type<const Sample>());
LO6RS_END_CLASS()
int main(){try{
 Sample a,b;a.peer=&b;editor::Session s;s.bind("a",a);s.bind("b",std::as_const(b));s.select(a);s.follow("peer");CHECK(s.read_only());CHECK(&s.inspect()==&b);THROWS(s.edit("health",5));CHECK(s.back());CHECK(!s.read_only());s.edit_text("peer","\"b\"");CHECK(a.peer==&b);
 resources::ResourceManager manager;auto base=manager.add<int>({"base","Base Resource"},1,[]{return std::make_unique<int>(1);});auto child=manager.add<int>({"child","Child Resource"},2,[]{return std::make_unique<int>(2);},{base.id()});auto lease=manager.acquire(child);
 metadata::Snapshot snapshot(&manager);editor::Session m;snapshot.attach(m);CHECK(m.read_only());CHECK(&m.inspect()==&snapshot.root());CHECK(m.text("human").find("LO6RS Metadata")!=std::string::npos);
 auto* resource_nodes=snapshot.root().children.at(3);CHECK(resource_nodes->kind=="registry"&&resource_nodes->children.size()==2);CHECK(resource_nodes->children[1]->references.at(0)==resource_nodes->children[0]);CHECK(resource_nodes->children[0]->details.at(2)=="external retain count: 0");
 auto* classes=snapshot.root().children.at(0);const metadata::Node* sample=nullptr;for(auto p:classes->children)if(p->programmatic=="Sample")sample=p;CHECK(sample);CHECK(sample->children.size()>=2);
 const metadata::Node* peer=nullptr;for(auto p:sample->children)if(p->programmatic=="peer")peer=p;CHECK(peer&&peer->children.size()==1);CHECK(peer->children[0]->references.at(0)==sample);
 m.follow_path("children",{0});CHECK(&m.inspect()==classes);CHECK(m.back());THROWS(m.edit("human",std::string("modified")));
 editor::CommandModel command(m);CHECK(!command.rows().empty());CHECK(command.execute("set human \"changed\"").message.find("Error")!=std::string::npos);
 std::cout<<"metadata: PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
