#include <lo6rs/catalogs.hpp>
using namespace lo6rs::resources;
struct Missing {
    using dependencies = CDependencies<>;
};
struct Tag {
    using dependencies = CDependencies<Missing>;
};
int main() {
    StaticResourceList<int, Tag> list({"list", "List"});
    CMasterResourceList master(list);
}
