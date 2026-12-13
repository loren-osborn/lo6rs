#include <lo6rs/catalogs.hpp>
#include <iostream>

namespace lo6rs_test_cross_catalog_loading {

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
struct CLeafTag {
    using Dependencies = CDependencies<>;
};
using Leaves = DynamicResourceList<int, CLeafTag>;
Leaves& leaves() {
    static Leaves list({"cross.leaf", "Cross Leaf"});
    return list;
}
struct CMidTag {
    using Dependencies = CDependencies<CLeafTag>;
};
using LeafRef = CResourceIndex<leaves, false, CMidTag>;
struct CMid {
    LeafRef m_leaf;
};
using Mids = DynamicResourceList<CMid, CMidTag>;
Mids& mids() {
    static Mids list({"cross.mid", "Cross Mid"});
    return list;
}
struct CRootTag {
    using Dependencies = CDependencies<CLeafTag, CMidTag>;
};
using MidRef = CResourceIndex<mids, false, CRootTag>;
using Roots = DynamicResourceList<MidRef, CRootTag>;
struct CLogged {
    int m_id;
    std::vector<int>& m_log;
    CLogged(int value, std::vector<int>& out) : m_id(value), m_log(out) {}
    ~CLogged() {
        m_log.push_back(m_id);
    }
};
int run() {
    try {
        auto& leaf = leaves();
        auto& mid = mids();
        Roots root({"cross.root", "Cross Root"});
        int loads = 0;
        leaf.append({"a", "A"}, [&] {
            ++loads;
            return std::make_unique<int>(1);
        });
        leaf.append({"b", "B"}, [&] {
            ++loads;
            return std::make_unique<int>(2);
        });
        leaf.append({"bad", "Bad"},
                    []() -> std::unique_ptr<int> { throw std::runtime_error("leaf failure"); });
        mid.append({"a", "A"}, [] {
            auto result_ptr = std::make_unique<CMid>();
            LO6RS_TEST_CHECK(result_ptr->m_leaf.get() == 1);
            return result_ptr;
        });
        mid.append({"bad", "Bad"}, [&] {
            leaf.preload(2);
            return std::make_unique<CMid>();
        });
        bool fail_bool = true;
        root.append({"a", "A"}, [&] {
            leaf.preload(1);
            auto r_ptr = std::make_unique<MidRef>(0);
            LO6RS_TEST_CHECK(r_ptr->get().m_leaf.get() == 1);
            LO6RS_TEST_CHECK(leaf.resident(0) && leaf.resident(1) && mid.resident(0));
            if (fail_bool)
                throw std::runtime_error("root failure");
            return r_ptr;
        });
        // Successfully loaded prerequisites are cached even if a dependent fails.
        LO6RS_TEST_THROWS(root.get(0));
        LO6RS_TEST_CHECK(!root.resident(0) && mid.resident(0) && leaf.resident(0) &&
                         leaf.resident(1));
        LO6RS_TEST_CHECK(!mid.count(0) && leaf.count(0) == 1);
        fail_bool = false;
        LO6RS_TEST_CHECK(root.get(0).index() == 0);
        LO6RS_TEST_CHECK(root.resident(0) && mid.resident(0) && leaf.resident(0) &&
                         leaf.resident(1));
        LO6RS_TEST_CHECK(loads == 2);
        LO6RS_TEST_CHECK(mid.count(0) == 1 && leaf.count(0) == 1);
        CMasterResourceList all(root, mid, leaf);
        LO6RS_TEST_CHECK(all.purge() == 4);
        leaf.preload(1);
        fail_bool = true;
        LO6RS_TEST_THROWS(root.get(0));
        LO6RS_TEST_CHECK(leaf.resident(1) && leaf.resident(0) && mid.resident(0) &&
                         !root.resident(0));
        root.append({"catch", "Catch"}, [&] {
            try {
                mid.preload(1);
            } catch (const std::runtime_error&) {
            }
            return std::make_unique<MidRef>(0);
        });
        LO6RS_TEST_CHECK(root.get(1).index() == 0);
        LO6RS_TEST_CHECK(root.resident(1) && !mid.resident(1) && !leaf.resident(2) &&
                         mid.count(0) == 1);
        LO6RS_TEST_CHECK(leaf.resident(1));
        LO6RS_TEST_CHECK(all.purge() == 4);
        // Failed root is destroyed immediately; successful prerequisites are
        // destroyed only by the subsequent explicit dependent-first purge.
        std::vector<int> destroyed;
        destroyed.reserve(3);
        DynamicResourceList<CLogged, CLeafTag> logged_leaf({"logged.leaf", "Logged Leaf"});
        DynamicResourceList<CLogged, CMidTag> logged_mid({"logged.mid", "Logged Mid"});
        DynamicResourceList<CLogged, CRootTag> logged_root({"logged.root", "Logged Root"});
        logged_leaf.append({"a", "A"}, [&] { return std::make_unique<CLogged>(1, destroyed); });
        logged_mid.append({"a", "A"}, [&] {
            auto logged_ptr = std::make_unique<CLogged>(2, destroyed);
            logged_leaf.preload(0);
            return logged_ptr;
        });
        logged_root.append({"a", "A"}, [&]() -> std::unique_ptr<CLogged> {
            auto logged_ptr = std::make_unique<CLogged>(3, destroyed);
            logged_leaf.preload(0);
            logged_mid.preload(0);
            throw std::runtime_error("load failed");
        });
        LO6RS_TEST_THROWS(logged_root.preload(0));
        LO6RS_TEST_CHECK(destroyed == std::vector<int>({3}));
        LO6RS_TEST_CHECK(!logged_root.resident(0) && logged_mid.resident(0) &&
                         logged_leaf.resident(0));
        CMasterResourceList logged_all(CName{"logged.master", "Logged Master"}, logged_root,
                                       logged_mid, logged_leaf);
        LO6RS_TEST_CHECK(logged_all.purge() == 2);
        LO6RS_TEST_CHECK(destroyed == std::vector<int>({3, 2, 1}));
        std::cout << "cross catalog loading PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_cross_catalog_loading

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_cross_catalog_loading::run();
}
#endif
