#include <lorrs/lorrs.hpp>
using namespace lorrs;
struct Broken:CObject{int* address=nullptr;LORRS_DECLARE_CLASS(Broken,CObject);};
LORRS_BEGIN_CLASS(Broken,"Broken")
 LORRS_PROPERTY(address,"Address",native_pointer_type<int>(integer_type<int>()));
LORRS_END_CLASS()
int main(){}
