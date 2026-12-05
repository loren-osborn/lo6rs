#include <lo6rs/catalogs.hpp>
using namespace lo6rs::resources;
struct CMissing {
    using dependencies = CDependencies<>;
};
struct CTag {
    using dependencies = CDependencies<CMissing>;
};
int main() {
    StaticResourceList<int, CTag> list({"list", "List"});
    CMasterResourceList master(list);
}
