#include <lo6rs/catalogs.hpp>
using namespace lo6rs::resources;
struct Missing {
    using dependencies = Dependencies<>;
};
struct Tag {
    using dependencies = Dependencies<Missing>;
};
int main() {
    StaticResourceList<int, Tag> list({"list", "List"});
    CMasterResourceList master(list);
}
