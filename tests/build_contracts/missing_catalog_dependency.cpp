#include <lo6rs/resources/basic_list.hpp>
#include <lo6rs/resources/master.hpp>
using namespace lo6rs::resources;
struct CMissing {
    using Dependencies = CDependencies<>;
};
struct CTag {
    using Dependencies = CDependencies<CMissing>;
};
int main() {
    StaticResourceList<int, CTag> list({"list", "List"});
    CMasterResourceList master(list);
}
