#include <lo6rs/lo6rs.hpp>
#include <iostream>

namespace lo6rs_test_class_catalog {
using namespace lo6rs;
using namespace lo6rs::resources;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CParent : CObject {
    LO6RS_DECLARE_CLASS(CParent, CObject);
};
struct CChild : CParent {
    LO6RS_DECLARE_CLASS(CChild, CParent);
};
LO6RS_BEGIN_CLASS_NAMED(CChild, "Child", "Child")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CParent, "Parent", "Parent") LO6RS_END_CLASS() struct COtherTag {
    using Dependencies = CDependencies<CClassListTag>;
};
int run() {
    try {
        auto& list = class_list();
        static_assert(std::derived_from<std::remove_reference_t<decltype(list)>, CResourceList>);
        auto root = list.findId("lo6rs::CObject"), unknown = list.findId("lo6rs::CUnknownObject");
        LO6RS_TEST_CHECK(root < unknown && list.resident(unknown));
        auto parent = list.findId("Parent"), child = list.findId("Child", true);
        LO6RS_TEST_CHECK(parent < child && list.resident(child) && list.count(child) == 0);
        LO6RS_TEST_CHECK(list.ids().size() == list.extent());
        LO6RS_TEST_CHECK(&list.get(child) == &CChild::GetStaticClassInfo());
        const auto entry = memory::any_cast<CClassReference>(list.copyItem(child));
        LO6RS_TEST_CHECK(entry.accessor() == &CChild::GetStaticClassInfo &&
                         entry.get() == &CChild::GetStaticClassInfo());
        LO6RS_TEST_CHECK(list.findId("Child") == child);
        LO6RS_TEST_CHECK(list.permits(ilcpl::type_id<CClassListTag>()));
        {
            CResourceIndex<class_list> ref(child);
            LO6RS_TEST_CHECK(list.count(child) == 1 && &*ref == &CChild::GetStaticClassInfo());
            LO6RS_TEST_CHECK(list.purge() == 0);
        }
        LO6RS_TEST_CHECK(list.count(child) == 0 && list.resident(child));
        LO6RS_TEST_THROWS(list.release(child));
        LO6RS_TEST_THROWS(list.preload(-1));
        LO6RS_TEST_THROWS(list.findId("not present"));
        StaticResourceList<int, COtherTag> other({"other", "Other"});
        other.append({"a", "A"}, [&] {
            CResourceIndex<class_list, false, COtherTag> r(child);
            return std::make_unique<int>(r.index());
        });
        other.seal();
        CMasterResourceList master(CName{"master", "Master Catalog"}, other, list);
        LO6RS_TEST_CHECK(master.order()[0] == &list && master.order()[1] == &other);
        LO6RS_TEST_CHECK(master.findId("lo6rs.classes") == 0 && master.findId("Other", true) == 1);
        LO6RS_TEST_CHECK(master.ids() == std::vector<std::int32_t>({0, 1}));
        LO6RS_TEST_CHECK(std::find(list_registry().begin(), list_registry().end(),
                                   static_cast<const CListBase*>(&master)) !=
                         list_registry().end());
        other.preload(0);
        LO6RS_TEST_CHECK(master.purge() == 1 && list.resident(child));
        std::cout << "class catalog PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_class_catalog

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_class_catalog::run();
}
#endif
