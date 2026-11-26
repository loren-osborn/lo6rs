#include <lorrs/serialization.hpp>
using namespace lorrs;
struct Base:CObject {LORRS_DECLARE_CLASS(Base,CObject);};
struct Holder:CObject {std::shared_ptr<Base> value; LORRS_DECLARE_CLASS(Holder,CObject);};
LORRS_BEGIN_CLASS(Base,"Base") LORRS_END_CLASS()
LORRS_BEGIN_CLASS(Holder,"Holder") LORRS_PROPERTY(value,"Value",shared_object_type<Base>()); LORRS_END_CLASS()
int main(){return Holder::static_class_info().properties().size()!=1;}
