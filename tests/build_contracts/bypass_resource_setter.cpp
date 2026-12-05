#include <lo6rs/catalogs.hpp>
using namespace lo6rs::resources;
struct A {
    using dependencies = CDependencies<>;
};
StaticResourceList<int, A>& catalog() {
    static StaticResourceList<int, A> v({"a", "A"});
    return v;
}
int main() {
    CResourceIndex<catalog, true> a, b;
    a = b;
}
