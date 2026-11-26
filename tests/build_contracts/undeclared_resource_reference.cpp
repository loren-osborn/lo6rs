#include <lorrs/catalogs.hpp>
using namespace lorrs::resources;
struct A{using dependencies=Dependencies<>;};struct B{using dependencies=Dependencies<>;};
StaticResourceList<int,A>& catalog(){static StaticResourceList<int,A> v({"a","A"});return v;}
int main(){ResourceIndex<catalog,true,B> invalid;}
