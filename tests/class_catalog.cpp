#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::resources;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct Parent : CObject {
    LO6RS_DECLARE_CLASS(Parent, CObject);
};
struct Child : Parent {
    LO6RS_DECLARE_CLASS(Child, Parent);
};
LO6RS_BEGIN_CLASS(Child, "Child")
LO6RS_END_CLASS() LO6RS_BEGIN_CLASS(Parent, "Parent") LO6RS_END_CLASS() struct OtherTag {
    using dependencies = Dependencies<CClassListTag>;
};
int main() {
    try {
        auto& list = class_list();
        static_assert(std::derived_from<std::remove_reference_t<decltype(list)>, CResourceList>);
        auto root = list.find_id("lo6rs::CObject"), unknown = list.find_id("lo6rs::CUnknownObject");
        CHECK(root < unknown && list.resident(unknown));
        auto parent = list.find_id("Parent"), child = list.find_id("Child", true);
        CHECK(parent < child && list.resident(child) && list.count(child) == 0);
        CHECK(list.ids().size() == list.extent());
        CHECK(&list.get(child) == &Child::static_class_info());
        CHECK(list.find_id("Child") == child);
        CHECK(list.permits(typeid(CClassListTag)));
        {
            CResourceIndex<class_list> ref(child);
            CHECK(list.count(child) == 1 && &*ref == &Child::static_class_info());
            CHECK(list.purge() == 0);
        }
        CHECK(list.count(child) == 0 && list.resident(child));
        THROWS(list.release(child));
        THROWS(list.preload(-1));
        THROWS(list.find_id("not present"));
        StaticResourceList<int, OtherTag> other({"other", "Other"});
        other.append({"a", "A"}, [&] {
            CResourceIndex<class_list, false, OtherTag> r(child);
            return std::make_unique<int>(r.index());
        });
        other.seal();
        CMasterResourceList master(Name{"master", "Master Catalog"}, other, list);
        CHECK(master.order()[0] == &list && master.order()[1] == &other);
        CHECK(master.find_id("lo6rs.classes") == 0 && master.find_id("Other", true) == 1);
        CHECK(master.ids() == std::vector<std::int32_t>({0, 1}));
        CHECK(std::find(list_registry().begin(), list_registry().end(),
                        static_cast<const CListBase*>(&master)) != list_registry().end());
        other.preload(0);
        CHECK(master.purge() == 1 && list.resident(child));
        std::cout << "class catalog PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
