#include <lorrs/editor.hpp>
#include <iostream>
using namespace lorrs;using namespace lorrs::editor;
#define CHECK(...) do{if(!(__VA_ARGS__))throw std::runtime_error(#__VA_ARGS__);}while(false)
#define THROWS(...) do{bool caught=false;try{(void)(__VA_ARGS__);}catch(const std::exception&){caught=true;}CHECK(caught);}while(false)
struct Sample:CObject{int x=1,y=2;LORRS_DECLARE_CLASS(Sample,CObject);};
LORRS_BEGIN_CLASS(Sample,"Sample") LORRS_PROPERTY(x,"X",integer_type<int>(0,10));LORRS_PROPERTY(y,"Y",integer_type<int>(0,10));LORRS_END_CLASS()
struct First:Backend{int prompts=0;std::optional<std::string> text="5";void present(Session&)override{}std::optional<std::string> prompt(const CProperty&,std::string_view)override{++prompts;return text;}};
struct Second:First{};
int main(){try{
 EditorRegistry registry;First a;Second b;Sample x;Session session(&a,&registry);session.select(x);auto& p=x.class_info().property("x");auto& q=x.class_info().property("y");auto type=integer_type<int>(0,10);std::vector<int> visited;
 auto record=[&](int level,int value,bool accept){return [&,level,value,accept](Session& s,Backend&,const CProperty& field){visited.push_back(level);if(accept)s.edit(field.name().programmatic,value);return accept;};};
 registry.type(type,record(4,4,true));registry.type_for<First>(type,record(3,3,true));registry.property(p,record(2,2,true));registry.property_for<First>(p,[&](Session& s,Backend&,const CProperty& f){visited.push_back(1);if(!std::any_cast<bool>(s.application_context()))return false;s.edit(f.name().programmatic,9);return true;});
 session.application_context()=true;CHECK(session.edit_interactively("x",a)&&x.x==9&&visited==std::vector<int>{1});
 visited.clear();session.application_context()=false;CHECK(session.edit_interactively("x",a)&&x.x==2&&visited==std::vector<int>({1,2}));
 visited.clear();CHECK(session.edit_interactively("x",b)&&x.x==2&&visited==std::vector<int>{2});
 visited.clear();CHECK(session.edit_interactively("y",a)&&x.y==3&&visited==std::vector<int>{3});visited.clear();CHECK(session.edit_interactively("y",b)&&x.y==4&&visited==std::vector<int>{4});
 THROWS(registry.property(p,record(2,2,true)));CHECK(session.undo()&&x.y==3);
 EditorRegistry empty;Session fallback(&a,&empty);fallback.select(x);CHECK(fallback.edit_interactively("y",a)&&x.y==5&&a.prompts==1);a.text="99";THROWS(fallback.edit_interactively("y",a));CHECK(x.y==5);a.text.reset();CHECK(!fallback.edit_interactively("y",a)&&x.y==5);fallback.select(static_cast<const Sample&>(x));THROWS(fallback.edit_interactively("y",a));
 std::istringstream commands("edit y\n6\nquit\n");std::ostringstream output;StreamBackend stream(commands,output);fallback.select(x);fallback.present(stream);CHECK(x.y==6&&output.str().find("Y [5]")!=std::string::npos);
 (void)q;std::cout<<"editor overrides PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
