#include <lo6rs/resources/basic_list.hpp>
#include <lo6rs/resources/macros.hpp>
using namespace lo6rs::resources;
struct CTag {
    using Dependencies = CDependencies<>;
};
StaticResourceList<int, CTag>& catalog() {
    static StaticResourceList<int, CTag> result({"callback", "Callback"});
    return result;
}
struct COwner {
    CResourceIndex<catalog, true> m_value;
    void change(int index) {
        // Unlike the optional historical callback, an explicitly requested
        // callback must not silently disappear when its name is wrong.
        LO6RS_SET_RESOURCE_WITH_CALLBACK(m_value, index, onMissingCallback);
    }
};
int main() {
    COwner owner;
    owner.change(0);
}
