#include <lo6rs/catalogs.hpp>
using namespace lo6rs::resources;
struct B;
struct A {
    using dependencies = CDependencies<B>;
};
struct B {
    using dependencies = CDependencies<A>;
};
int main() {
    StaticResourceList<int, A> a({"a", "A"});
    StaticResourceList<int, B> b({"b", "B"});
    CMasterResourceList master(a, b);
}
