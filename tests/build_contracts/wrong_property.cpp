#include <lorrs/reflection.hpp>
struct Wrong:lorrs::CObject {int value;LORRS_DECLARE_CLASS(Wrong,lorrs::CObject);};
LORRS_BEGIN_CLASS(Wrong,"Wrong")
 LORRS_PROPERTY(value,"Value",lorrs::float_type<float>());
LORRS_END_CLASS()
int main(){}
