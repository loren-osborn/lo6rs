#include <lo6rs/resources/basic_list.hpp>
#include <lo6rs/resources/index.hpp>
using namespace lo6rs::resources;
struct CA {
    using Dependencies = CDependencies<>;
};
struct CB {
    using Dependencies = CDependencies<>;
};
StaticResourceList<int, CA>& catalog() {
    static StaticResourceList<int, CA> v({"a", "A"});
    return v;
}
int main() {
    CResourceIndex<catalog, true, CB> invalid;
}
