#include <lorrs/resources.hpp>
#include <iostream>
#include <random>
using namespace lorrs; using namespace lorrs::resources;
#define CHECK(...) do { if(!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while(false)
#define THROWS(...) do {bool caught=false;try{(void)(__VA_ARGS__);}catch(const std::exception&){caught=true;} CHECK(caught);}while(false)
struct TextureTag{};
int main(){try {
 ResourceManager rm; int loads=0, destroys=0;
 struct Payload { int* destroyed; explicit Payload(int* d):destroyed(d){} ~Payload(){++*destroyed;} };
 auto texture=rm.add<Payload>({"tex","Texture"},4,[&]{++loads;return std::make_unique<Payload>(&destroys);});
 auto soldier=rm.add<int>({"soldier","Soldier"},10,[]{return std::make_unique<int>(42);},{texture.id()});
 auto officer=rm.add<int>({"officer","Officer"},10,[]{return std::make_unique<int>(43);},{texture.id()});
 {auto a=rm.acquire(soldier); auto b=rm.acquire(soldier); auto c=rm.acquire(officer); CHECK(*a==42); CHECK(rm.count(texture.id())==2); CHECK(rm.count(soldier.id())==2); CHECK(loads==1); CHECK(rm.resident_bytes()==24); a.reset(); CHECK(rm.count(soldier.id())==1); b.reset(); CHECK(rm.count(soldier.id())==0); CHECK(rm.resident(soldier.id())); CHECK(rm.count(texture.id())==2); auto d=rm.acquire(soldier); CHECK(rm.count(texture.id())==2); CHECK(loads==1); d.reset(); CHECK(rm.evict_one()); CHECK(!rm.resident(soldier.id())); CHECK(rm.count(texture.id())==1); CHECK(rm.resident(texture.id())); }
 auto snapshot=rm.snapshot();CHECK(snapshot.size()==3);CHECK(snapshot[0].id==texture.id()&&snapshot[0].resident&&snapshot[0].retain_count==1&&snapshot[0].external_count==0);CHECK(snapshot[2].queued&&snapshot[2].dependencies==std::vector<ResourceId>{texture.id()});
 CHECK(rm.evict_until(0)==2); CHECK(rm.resident_bytes()==0); CHECK(destroys==1); CHECK(!rm.evict_one());
 auto fail=rm.add<int>({"fail","Fail"},2,[]{throw std::runtime_error("loader failed");return std::make_unique<int>(1);},{texture.id()});
 THROWS(rm.acquire(fail)); CHECK(rm.count(fail.id())==0); CHECK(rm.count(texture.id())==0); CHECK(!rm.resident(fail.id())); CHECK(!rm.resident(texture.id()));
 ResourceManager other; THROWS(other.acquire(soldier)); THROWS(rm.add<int>({"dup","Dup"},1,[]{return std::make_unique<int>(1);},{ResourceId{99,99}}));
 // Catalog exposes stable list-item identity independently of loaded payloads.
 ResourceManager catalog_manager; ResourceCatalog<int,TextureTag> catalog(catalog_manager,{"textures","Textures"});
 auto key=catalog.add({"brick","Brick"},4,[]{return std::make_unique<int>(9);});
 CHECK(!catalog.list().editable());CHECK(catalog.list().find("brick")==key);CHECK(!catalog_manager.resident(catalog.handle(key).id()));
 {auto lease=catalog.acquire(key);CHECK(*lease==9);CHECK(catalog_manager.resident(catalog.handle(key).id()));}
 CHECK(catalog_manager.resident(catalog.handle(key).id()));catalog_manager.drain();CHECK(!catalog_manager.resident(catalog.handle(key).id()));CHECK(catalog.list().valid(key));
 // Model-based test: when the cache is drained, live resources equal the reachability closure of leases.
 ResourceManager graph; std::vector<ResourceHandle<int>> handles; std::vector<std::vector<int>> edges; std::mt19937 rng(42);
 for(int i=0;i<30;++i){std::vector<ResourceId> deps; std::vector<int> ids; for(int j=0;j<i;++j) if(rng()%13==0){deps.push_back(handles[j].id());ids.push_back(j);} edges.push_back(ids); handles.push_back(graph.add<int>({std::to_string(i),"Resource "+std::to_string(i)},1,[i]{return std::make_unique<int>(i);},deps));}
 std::vector<std::optional<Lease<int>>> leases(30);
 for(int step=0;step<500;++step){int i=static_cast<int>(rng()%30); if(leases[i]) leases[i].reset(); else leases[i].emplace(graph.acquire(handles[i])); graph.evict_until(0); std::vector<bool> live(30); auto mark=[&](auto&& self,int j)->void{if(live[j])return;live[j]=true;for(int k:edges[j])self(self,k);}; for(int j=0;j<30;++j)if(leases[j])mark(mark,j);auto info=graph.snapshot();for(int j=0;j<30;++j){CHECK(graph.resident(handles[j].id())==live[j]);std::size_t expected=leases[j]?1:0;for(int k=0;k<30;++k)if(live[k]&&std::find(edges[k].begin(),edges[k].end(),j)!=edges[k].end())++expected;CHECK(info[j].retain_count==expected);CHECK(info[j].external_count==(leases[j]?1u:0u));}}
 std::cout<<"resources: PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
