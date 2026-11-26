#include <lorrs/catalogs.hpp>
#include <iostream>
using namespace lorrs; using namespace lorrs::resources;
#define CHECK(...) do {if(!(__VA_ARGS__))throw std::runtime_error(#__VA_ARGS__);}while(false)
#define THROWS(...) do {bool caught=false;try{(void)(__VA_ARGS__);}catch(const std::exception&){caught=true;}CHECK(caught);}while(false)
struct LeafTag {using dependencies=Dependencies<>;};
using Leaves=DynamicResourceList<int,LeafTag>;
Leaves& leaves(){static Leaves list({"cross.leaf","Cross Leaf"});return list;}
struct MidTag {using dependencies=Dependencies<LeafTag>;};
using LeafRef=ResourceIndex<leaves,false,MidTag>;
struct Mid {LeafRef leaf;};
using Mids=DynamicResourceList<Mid,MidTag>;
Mids& mids(){static Mids list({"cross.mid","Cross Mid"});return list;}
struct RootTag {using dependencies=Dependencies<LeafTag,MidTag>;};
using MidRef=ResourceIndex<mids,false,RootTag>;
using Roots=DynamicResourceList<MidRef,RootTag>;
int main(){try{
 auto& leaf=leaves();auto& mid=mids();Roots root({"cross.root","Cross Root"});
 int loads=0;leaf.append({"a","A"},[&]{++loads;return std::make_unique<int>(1);});
 leaf.append({"b","B"},[&]{++loads;return std::make_unique<int>(2);});
 leaf.append({"bad","Bad"},[]{throw std::runtime_error("leaf failure");return std::make_unique<int>(0);});
 mid.append({"a","A"},[]{auto result=std::make_unique<Mid>();CHECK(result->leaf.get()==1);return result;});
 mid.append({"bad","Bad"},[&]{leaf.preload(2);return std::make_unique<Mid>();});
 bool fail=true,existing=false;
 root.append({"a","A"},[&]{leaf.preload(1);auto r=std::make_unique<MidRef>(0);CHECK(r->get().leaf.get()==1);CHECK(!leaf.resident(0)&&leaf.resident(1)==existing&&!mid.resident(0));if(fail)throw std::runtime_error("root failure");return r;});
 // All newly loaded catalogs must roll back; no count leaks, no auto-purge of existing residents.
 THROWS(root.get(0));CHECK(!root.resident(0)&&!mid.resident(0)&&!leaf.resident(0)&&!leaf.resident(1));CHECK(!mid.count(0)&&!leaf.count(0));
 fail=false;CHECK(root.get(0).index()==0);CHECK(root.resident(0)&&mid.resident(0)&&leaf.resident(0)&&leaf.resident(1));CHECK(loads==4);CHECK(mid.count(0)==1&&leaf.count(0)==1);
 MasterResourceList all(root,mid,leaf);CHECK(all.purge()==4);
 leaf.preload(1);existing=true;fail=true;THROWS(root.get(0));CHECK(leaf.resident(1)&&!leaf.resident(0)&&!mid.resident(0)&&!root.resident(0));
 root.append({"catch","Catch"},[&]{try{mid.preload(1);}catch(const std::runtime_error&){}return std::make_unique<MidRef>(0);});
 THROWS(root.get(1));CHECK(!root.resident(1)&&!mid.resident(1)&&!leaf.resident(2)&&!mid.count(0));CHECK(leaf.resident(1));CHECK(all.purge()==1);
 std::cout<<"cross catalog loading PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
