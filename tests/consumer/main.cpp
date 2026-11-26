#include <lorrs/lorrs.hpp>
#include <iostream>
LORRS_DEFINE_DEFAULT_ALLOCATOR()
using namespace lorrs;
struct ConsumerObject:CObject {int value=7;LORRS_DECLARE_CLASS(ConsumerObject,CObject);};
LORRS_BEGIN_CLASS(ConsumerObject,"Consumer Object")
 LORRS_PROPERTY(value,"Value",integer_type<int>(0,10));
LORRS_END_CLASS()
int main(){try{ConsumerObject object;for(auto f:serialization::formats()){std::stringstream s;serialization::write_object(s,object,*f);ConsumerObject loaded;loaded.value=0;serialization::read_object(s,loaded,*f);if(loaded.value!=7)return 1;}return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
