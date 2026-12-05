#include <lo6rs/catalogs.hpp>
using namespace lo6rs::resources;
struct CA {
    using dependencies = CDependencies<>;
};
struct CB {
    using dependencies = CDependencies<>;
};
StaticResourceList<int, CA>& catalog() {
    static StaticResourceList<int, CA> v({"a", "A"});
    return v;
}
int main() {
    CResourceIndex<catalog, true, CB> invalid;
}
