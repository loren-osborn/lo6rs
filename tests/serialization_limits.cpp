#include <lorrs/lorrs.hpp>
#include <iostream>
using namespace lorrs;using namespace lorrs::serialization;
#define CHECK(...) do{if(!(__VA_ARGS__))throw std::runtime_error(#__VA_ARGS__);}while(false)
#define THROWS(...) do{bool caught=false;try{(void)(__VA_ARGS__);}catch(const Error&){caught=true;}CHECK(caught);}while(false)
using Data=std::vector<std::optional<std::array<int,2>>>;
struct Values:CObject{Data data{std::array<int,2>{1,2}};LORRS_DECLARE_CLASS(Values,CObject);};
LORRS_BEGIN_CLASS(Values,"Values") LORRS_PROPERTY(data,"Data",sequence_type<std::optional<std::array<int,2>>>(optional_type(array_type<int,2>(integer_type<int>()))));LORRS_END_CLASS()
template<class F> void direct(){Context normal;Data v{std::array<int,2>{3,4}};std::stringstream stream;Codec<Data,F>::write(stream,v,normal);Context shallow;shallow.max_depth=2;THROWS(Codec<Data,F>::read(stream,shallow));std::ostringstream out;THROWS(Codec<Data,F>::write(out,v,shallow));Context zero;zero.max_collection=0;std::optional<int> value=4;std::stringstream opt;Codec<std::optional<int>,F>::write(opt,value,normal);THROWS(Codec<std::optional<int>,F>::read(opt,zero));std::ostringstream optout;THROWS(Codec<std::optional<int>,F>::write(optout,value,zero));}
int main(){try{
 direct<Text>();direct<Binary>();direct<Wire>();Values x;for(auto f:formats()){Context full;full.max_depth=4;std::stringstream s;write_object(s,x,*f,full);Values y;y.data.clear();read_object(s,y,*f,full);CHECK(y.data==x.data);Context shallow;shallow.max_depth=3;std::stringstream out;THROWS(write_object(out,x,*f,shallow));std::stringstream valid;write_object(valid,x,*f,full);y.data.clear();THROWS(read_object(valid,y,*f,shallow));CHECK(y.data.empty());}
 std::cout<<"serialization nesting limits PASS\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
