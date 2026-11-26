#include <lorrs/lorrs.hpp>
#include <iostream>
using namespace lorrs;using namespace lorrs::serialization;
#define CHECK(...) do{if(!(__VA_ARGS__))throw std::runtime_error(#__VA_ARGS__);}while(false)
#define THROWS(...) do{bool caught=false;try{(void)(__VA_ARGS__);}catch(const Error&){caught=true;}CHECK(caught);}while(false)
struct Node:CObject{std::shared_ptr<Node> child,alias;std::weak_ptr<Node> parent;Node* raw=nullptr;LORRS_DECLARE_CLASS(Node,CObject);};
struct Future:Node{int extra=42;LORRS_DECLARE_CLASS(Future,Node);};
LORRS_DEFINE_UNKNOWN_OBJECT(Node,UnknownNode,"Unknown Address Node")
LORRS_BEGIN_CLASS(Node,"Address Node")
 LORRS_PROPERTY(child,"Child",shared_object_type<Node>());LORRS_PROPERTY(alias,"Alias",shared_object_type<Node>());LORRS_PROPERTY(parent,"Parent",weak_object_type<Node>());LORRS_PROPERTY(raw,"Raw",object_pointer_type<Node>());
LORRS_END_CLASS()
LORRS_BEGIN_CLASS(Future,"Future Address Node") LORRS_PROPERTY(extra,"Extra",integer_type<int>());LORRS_END_CLASS()
int main(){try{
 serialization::detail::AddressIdentity32 allocator;
 CHECK(allocator.assign(0x0000000100000002ull)==3);
 CHECK(allocator.assign(0x0000000200000001ull)==4); // same folded value
 CHECK(allocator.assign(0x0000000100000001ull)==1); // zero is reserved
 allocator.reserve(UINT32_MAX);CHECK(allocator.assign(UINT32_MAX)==2); // wraps, skips zero and occupied ids
 THROWS(allocator.reserve(0));THROWS(allocator.reserve(3));
 auto root=std::make_shared<Node>();auto child=std::make_shared<Future>();root->child=root->alias=child;root->raw=root.get();child->parent=root;child->raw=root.get();
 Context c;c.object_identity=ObjectIdentityEncoding::address32;
 for(auto f:formats()){
  std::stringstream s;write_graph(s,*root,*f,c);auto bytes=s.str();auto graph=read_graph(s,*f,c);auto& r=dynamic_cast<Node&>(graph.root());CHECK(r.child&&r.alias==r.child&&r.raw==&r&&r.child->parent.lock().get()==&r&&r.child->raw==&r);CHECK(dynamic_cast<Future&>(*r.child).extra==42);CHECK(graph.size()==2&&graph.identity(0)!=graph.identity(1));
  serialization::detail::AddressIdentity32 expected;CHECK(graph.identity(0)==std::to_string(expected.assign(reinterpret_cast<std::uintptr_t>(static_cast<CObject*>(root.get())))));CHECK(graph.identity(1)==std::to_string(expected.assign(reinterpret_cast<std::uintptr_t>(static_cast<CObject*>(child.get())))));
  std::stringstream again;write_graph(again,graph,*f,c);CHECK(again.str()==bytes);
  std::stringstream concat;write_graph(concat,*root,*f,c);write_graph(concat,*root,*f,c);CHECK(read_graph(concat,*f,c).size()==2&&read_graph(concat,*f,c).size()==2);
  if(f->human_readable){
   auto unknown=bytes;unknown.replace(unknown.find("Future Address Node"),19,"Unrecognized Address Node");auto preserve=c;preserve.unknown_classes=UnknownClassPolicy::preserve;std::istringstream u(unknown);auto g=read_graph(u,*f,preserve);auto& n=dynamic_cast<Node&>(g.root());CHECK(dynamic_cast<UnknownNode*>(n.child.get())&&n.child==n.alias&&n.child->parent.lock().get()==&n);std::stringstream round;write_graph(round,g,*f,preserve);CHECK(round.str()==unknown);std::stringstream wrong;THROWS(write_graph(wrong,g,*f));
   auto table=bytes.find("\"Identities\"");CHECK(table!=std::string::npos);auto duplicate=bytes;auto first=duplicate.find(graph.identity(0),duplicate.find('[',table));CHECK(first!=std::string::npos);auto pos=duplicate.find(graph.identity(1),first+graph.identity(0).size());CHECK(pos!=std::string::npos);duplicate.replace(pos,graph.identity(1).size(),graph.identity(0));std::istringstream dup(duplicate);THROWS(read_graph(dup,*f,c));auto zero=bytes;pos=first;zero.replace(pos,graph.identity(0).size(),"0");std::istringstream z(zero);THROWS(read_graph(z,*f,c));
  }
 }
 // The packed binary reference itself is a four-byte unsigned token, not a string.
 Context bound=c;bound.bind("305419896",*root);std::stringstream direct;Codec<Node*,Binary>::write(direct,root.get(),bound);CHECK(direct.str()==std::string("\x78\x56\x34\x12",4));CHECK(Codec<Node*,Binary>::read(direct,bound)==root.get());std::stringstream null;Codec<Node*,Binary>::write(null,nullptr,bound);CHECK(null.str()==std::string(4,'\0')&&Codec<Node*,Binary>::read(null,bound)==nullptr);
 for(auto bad:{"0","01","4294967296","-1","x"}){Context invalid=c;invalid.bind(bad,*root);std::stringstream out;THROWS(Codec<Node*,Binary>::write(out,root.get(),invalid));}
 std::stringstream missing(std::string("\x01\0\0\0",4));THROWS(Codec<Node*,Binary>::read(missing,bound));
 std::cout<<"address identity PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
