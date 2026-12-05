#include <lo6rs/catalogs.hpp>
using namespace lo6rs::resources;
struct CB;
struct CA {
    using dependencies = CDependencies<CB>;
};
struct CB {
    using dependencies = CDependencies<CA>;
};
int main() {
    StaticResourceList<int, CA> a({"a", "A"});
    StaticResourceList<int, CB> b({"b", "B"});
    CMasterResourceList master(a, b);
}
