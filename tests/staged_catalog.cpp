#include <lorrs/catalogs.hpp>
#include <iostream>
using namespace lorrs; using namespace lorrs::resources;
#define CHECK(...) do {if(!(__VA_ARGS__))throw std::runtime_error(#__VA_ARGS__);}while(false)
#define THROWS(...) do {bool caught=false;try{(void)(__VA_ARGS__);}catch(const std::exception&){caught=true;}CHECK(caught);}while(false)
struct Tag {using dependencies=Dependencies<>;static constexpr auto same_list=SameList::cyclic;};
struct Payload;
using List=DynamicResourceList<Payload,Tag>;
List& catalog();
using Ref=ResourceIndex<catalog,true,Tag>;
struct Payload {int value;bool ready=false;std::vector<Ref> refs;};
List& catalog(){static List list({"staged","Staged"},[](const Payload& p,const List::Visit& visit){for(auto& r:p.refs)visit(r.index());});return list;}
int main(){try{
 auto& l=catalog();bool fail=true,swallow=false;int allocations=0;
 l.append_staged({"a","A"},[&]{++allocations;return std::make_unique<Payload>(Payload{10,false,{}});},[&](Payload& p,auto& links){CHECK(!l.resident(0));p.refs.emplace_back(1);auto& peer=links.link(1);CHECK(peer.value==20);p.ready=true;});
 l.append_staged({"b","B"},[&]{++allocations;return std::make_unique<Payload>(Payload{20,false,{}});},[&](Payload& p,auto& links){CHECK(!l.resident(1)&&!l.resident(0));p.refs.emplace_back(0);THROWS(l.get(0));THROWS(l.item_address(0));CHECK(links.link(0).value==10);if(fail)throw std::runtime_error("failed B");p.ready=true;});
 // Ordinary dereference of an unfinished peer fails, but explicit staged link is allowed.
 // An expected rejected get does not poison the transaction; a failed actual load does.
 {Ref root(0);THROWS(root.get());CHECK(!l.resident(0)&&!l.resident(1)&&l.count(0)==1&&l.count(1)==0);fail=false;CHECK(root.get().ready);CHECK(l.resident(0)&&l.resident(1)&&l.get(1).ready&&allocations==4);CHECK(l.count(0)==2&&l.count(1)==1);CHECK(l.purge()==0);}
 CHECK(l.purge()==2&&l.count(0)==0&&l.count(1)==0);
 l.append_staged({"c","C"},[]{return std::make_unique<Payload>(Payload{30,false,{}});},[&](Payload& p,auto& links){try{(void)links.link(3);}catch(...){if(!swallow)throw;}p.ready=true;});
 l.append_staged({"d","D"},[]{return std::make_unique<Payload>(Payload{40,false,{}});},[](Payload&,auto&){throw std::runtime_error("failed D");});
 swallow=true;THROWS(l.get(2));CHECK(!l.resident(2)&&!l.resident(3));
 // A pre-existing resident must survive a failing transaction.
 l.preload(0);l.append_staged({"e","E"},[]{return std::make_unique<Payload>(Payload{50,false,{}});},[&](Payload&,auto& links){CHECK(links.link(0).ready);throw std::runtime_error("failed E");});
 THROWS(l.get(4));CHECK(l.resident(0)&&l.resident(1)&&!l.resident(4));CHECK(l.purge()==2);
 std::cout<<"staged catalog PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
