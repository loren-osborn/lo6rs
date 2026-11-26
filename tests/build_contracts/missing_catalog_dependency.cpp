#include <lorrs/catalogs.hpp>
using namespace lorrs::resources;
struct Missing {using dependencies=Dependencies<>;};struct Tag{using dependencies=Dependencies<Missing>;};
int main(){StaticResourceList<int,Tag> list({"list","List"});MasterResourceList master(list);}
