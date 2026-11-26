#include <lorrs/lorrs.hpp>
#include <iostream>
using namespace lorrs;using namespace lorrs::resources;
#define CHECK(...) do{if(!(__VA_ARGS__))throw std::runtime_error(#__VA_ARGS__);}while(false)
struct Tag{using dependencies=Dependencies<>;static constexpr auto same_list=SameList::cyclic;};
struct Node;using Catalog=DynamicResourceList<Node,Tag>;Catalog& catalog();using Ref=ResourceIndex<catalog,true,Tag>;
struct Nested:CObject{std::optional<Ref> link;Nested()=default;Nested(const Nested&)=default;Nested& operator=(const Nested& other){auto copy=other.link;link.reset();if(copy)link.emplace(std::move(*copy));return *this;}LORRS_DECLARE_CLASS(Nested,CObject);};
struct Node:CObject{Ref direct;std::vector<Ref> more;Nested nested;LORRS_DECLARE_CLASS(Node,CObject);};
LORRS_BEGIN_CLASS(Nested,"Nested") LORRS_PROPERTY(link,"Link",optional_type<Ref>(resource_index_type<Ref>()));LORRS_END_CLASS()
LORRS_BEGIN_CLASS(Node,"Node") LORRS_RESOURCE_PROPERTY(direct,"Direct");LORRS_PROPERTY(more,"More",sequence_type<Ref>(resource_index_type<Ref>()));LORRS_PROPERTY(nested,"Nested",object_type<Nested>());LORRS_END_CLASS()
Catalog& catalog(){static Catalog c({"catalog","Catalog"});return c;}
int main(){try{auto& c=catalog();c.append({"a","A"},[]{auto n=std::make_unique<Node>();n->direct.try_set(1,[](auto&,auto,auto){});n->more.emplace_back(1);n->nested.link.emplace(1);return n;});c.append({"b","B"},[]{auto n=std::make_unique<Node>();n->direct.try_set(0,[](auto&,auto,auto){});return n;});c.seal();c.preload(0);c.preload(1);CHECK(c.count(0)==1&&c.count(1)==3);{Ref external(0);CHECK(c.purge()==0);}CHECK(c.purge()==2&&!c.resident(0)&&!c.resident(1)&&!c.count(0)&&!c.count(1));std::cout<<"reflected edge visitor PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
