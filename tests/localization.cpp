#include <lorrs/lorrs.hpp>
#include <iostream>
using namespace lorrs;using namespace lorrs::localization;using namespace lorrs::serialization;
#define CHECK(...) do{if(!(__VA_ARGS__))throw std::runtime_error(#__VA_ARGS__);}while(false)
#define THROWS(...) do{bool caught=false;try{(void)(__VA_ARGS__);}catch(const std::exception&){caught=true;}CHECK(caught);}while(false)
static const LocalizedString built_in{"Play", "button"};
struct Menu:CObject{LocalizedString label{"Play", "button"};LORRS_DECLARE_CLASS(Menu,CObject);};
LORRS_BEGIN_CLASS(Menu,"Menu") LORRS_PROPERTY(label,"Label",value_type<LocalizedString>()); LORRS_END_CLASS()
int main(){try{
 LocalizedString noun{"Play","noun"},verb{"Play","button"},plain{"Play"},empty_context{"Play",""};LanguagePack pack;pack.add(verb,"Jouer");pack.add(noun,"Pièce");pack.add(empty_context,"Context Empty");CHECK(pack.translate(noun)=="Pièce"&&pack.translate(verb)=="Jouer"&&pack.translate(plain)=="Play");CHECK(pack.translate(empty_context)=="Context Empty");THROWS(pack.add(verb,"duplicate"));
 for(auto f:formats()){std::stringstream file;pack.write(file,*f);LanguagePack loaded;loaded.read(file,*f);CHECK(loaded.translate(noun)=="Pièce"&&loaded.translate(plain)=="Play");Menu m;std::stringstream before,after;write_object(before,m,*f);select_language(&loaded);CHECK(translate(m.label)=="Jouer");write_object(after,m,*f);CHECK(before.str()==after.str());Menu result;read_object(after,result,*f);CHECK(result.label==verb);select_language(nullptr);CHECK(translate(m.label)=="Play");}
 auto& catalog=extraction_catalog();CHECK(catalog.executable().contains(built_in));{ResourceOrigin origin("levels/test.map");LocalizedString a{"Open","door"};LocalizedString b{"Open","door"};CHECK(catalog.resource("levels/test.map").size()==1);{ResourceOrigin nested("../other.map");LocalizedString c{"Close"};CHECK(catalog.resource("../other.map").contains(c));}LocalizedString d{"Exit"};CHECK(catalog.resource("levels/test.map").size()==2);}
 std::stringstream malformed("[2; {\"Source\" = \"x\"; \"Context\" = [0;]; \"Translation\" = \"y\";};");THROWS(pack.read(malformed,format<Text>()));CHECK(pack.translate(verb)=="Jouer");
 {ResourceOrigin origin("menus/loaded.menu");Menu m;std::istringstream input(R"({"Label" = {"Source" = "New Game"; "Context" = true;};})"); // invalid context must not yield a new key
 THROWS(read_object(input,m,format<Text>()));std::stringstream data;Menu source;source.label=LocalizedString("Resume","menu");write_object(data,source,format<Text>());read_object(data,m,format<Text>());CHECK(catalog.resource("menus/loaded.menu").contains(m.label));}
 auto files=catalog.source_files();CHECK(files.contains("executable.l10n"));CHECK(files.size()>=4);for(auto& [name,contents]:files){CHECK(name.find('/')==std::string::npos&&name.find("..") == std::string::npos&&!contents.empty());}
 auto directory=std::filesystem::temp_directory_path()/"lorrs-localization-test";std::filesystem::remove_all(directory);catalog.write_files(directory);for(auto& [name,contents]:files){std::ifstream in(directory/name,std::ios::binary);std::string actual((std::istreambuf_iterator<char>(in)),{});CHECK(actual==contents);}std::filesystem::remove_all(directory);
 std::cout<<"localization PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
