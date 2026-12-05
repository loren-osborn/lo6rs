#include <lo6rs/catalogs.hpp>
using namespace lo6rs::resources;
struct B;
struct A {
    using dependencies = Dependencies<B>;
};
struct B {
    using dependencies = Dependencies<A>;
};
int main() {
    StaticResourceList<int, A> a({"a", "A"});
    StaticResourceList<int, B> b({"b", "B"});
    CMasterResourceList master(a, b);
}
