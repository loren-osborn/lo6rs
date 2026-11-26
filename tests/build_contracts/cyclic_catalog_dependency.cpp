#include <lorrs/catalogs.hpp>
using namespace lorrs::resources;
struct B;struct A{using dependencies=Dependencies<B>;};struct B{using dependencies=Dependencies<A>;};
int main(){StaticResourceList<int,A> a({"a","A"});StaticResourceList<int,B> b({"b","B"});MasterResourceList master(a,b);}
