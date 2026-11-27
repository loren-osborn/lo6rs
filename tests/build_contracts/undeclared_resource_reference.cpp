#include <lo6rs/catalogs.hpp>
using namespace lo6rs::resources;
struct A {
    using dependencies = Dependencies<>;
};
struct B {
    using dependencies = Dependencies<>;
};
StaticResourceList<int, A>& catalog() {
    static StaticResourceList<int, A> v({"a", "A"});
    return v;
}
int main() {
    ResourceIndex<catalog, true, B> invalid;
}
