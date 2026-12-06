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
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        CHECK(caught_bool);                                                                        \
    } while (false)
struct CParent : CObject {
    LO6RS_DECLARE_CLASS(CParent, CObject);
};
struct CChild : CParent {
    LO6RS_DECLARE_CLASS(CChild, CParent);
};
LO6RS_BEGIN_CLASS_NAMED(CChild, "Child", "Child")
LO6RS_END_CLASS() LO6RS_BEGIN_CLASS_NAMED(CParent, "Parent", "Parent") LO6RS_END_CLASS() struct COtherTag {
    using Dependencies = CDependencies<CClassListTag>;
};
int main() {
    try {
        auto& list = class_list();
        static_assert(std::derived_from<std::remove_reference_t<decltype(list)>, CResourceList>);
        auto root = list.findId("lo6rs::CObject"), unknown = list.findId("lo6rs::CUnknownObject");
        CHECK(root < unknown && list.resident(unknown));
        auto parent = list.findId("Parent"), child = list.findId("Child", true);
        CHECK(parent < child && list.resident(child) && list.count(child) == 0);
        CHECK(list.ids().size() == list.extent());
        CHECK(&list.get(child) == &CChild::staticClassInfo());
        CHECK(list.findId("Child") == child);
        CHECK(list.permits(typeid(CClassListTag)));
        {
            CResourceIndex<class_list> ref(child);
            CHECK(list.count(child) == 1 && &*ref == &CChild::staticClassInfo());
            CHECK(list.purge() == 0);
        }
        CHECK(list.count(child) == 0 && list.resident(child));
        THROWS(list.release(child));
        THROWS(list.preload(-1));
        THROWS(list.findId("not present"));
        StaticResourceList<int, COtherTag> other({"other", "Other"});
        other.append({"a", "A"}, [&] {
            CResourceIndex<class_list, false, COtherTag> r(child);
            return std::make_unique<int>(r.index());
        });
        other.seal();
        CMasterResourceList master(CName{"master", "Master Catalog"}, other, list);
        CHECK(master.order()[0] == &list && master.order()[1] == &other);
        CHECK(master.findId("lo6rs.classes") == 0 && master.findId("Other", true) == 1);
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
