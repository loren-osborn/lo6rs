#include <lo6rs/catalogs.hpp>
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
struct CLeafTag {
    using dependencies = CDependencies<>;
};
using Leaves = DynamicResourceList<int, CLeafTag>;
Leaves& leaves() {
    static Leaves list({"cross.leaf", "Cross Leaf"});
    return list;
}
struct CMidTag {
    using dependencies = CDependencies<CLeafTag>;
};
using LeafRef = CResourceIndex<leaves, false, CMidTag>;
struct CMid {
    LeafRef leaf;
};
using Mids = DynamicResourceList<CMid, CMidTag>;
Mids& mids() {
    static Mids list({"cross.mid", "Cross Mid"});
    return list;
}
struct CRootTag {
    using dependencies = CDependencies<CLeafTag, CMidTag>;
};
using MidRef = CResourceIndex<mids, false, CRootTag>;
using Roots = DynamicResourceList<MidRef, CRootTag>;
struct CLogged {
    int id;
    std::vector<int>& log;
    CLogged(int value, std::vector<int>& out) : id(value), log(out) {}
    ~CLogged() {
        log.push_back(id);
    }
};
int main() {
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
            auto result = std::make_unique<CMid>();
            CHECK(result->leaf.get() == 1);
            return result;
        });
        mid.append({"bad", "Bad"}, [&] {
            leaf.preload(2);
            return std::make_unique<CMid>();
        });
        bool fail = true;
        root.append({"a", "A"}, [&] {
            leaf.preload(1);
            auto r = std::make_unique<MidRef>(0);
            CHECK(r->get().leaf.get() == 1);
            CHECK(leaf.resident(0) && leaf.resident(1) && mid.resident(0));
            if (fail)
                throw std::runtime_error("root failure");
            return r;
        });
        // Successfully loaded prerequisites are cached even if a dependent fails.
        THROWS(root.get(0));
        CHECK(!root.resident(0) && mid.resident(0) && leaf.resident(0) && leaf.resident(1));
        CHECK(!mid.count(0) && leaf.count(0) == 1);
        fail = false;
        CHECK(root.get(0).index() == 0);
        CHECK(root.resident(0) && mid.resident(0) && leaf.resident(0) && leaf.resident(1));
        CHECK(loads == 2);
        CHECK(mid.count(0) == 1 && leaf.count(0) == 1);
        CMasterResourceList all(root, mid, leaf);
        CHECK(all.purge() == 4);
        leaf.preload(1);
        fail = true;
        THROWS(root.get(0));
        CHECK(leaf.resident(1) && leaf.resident(0) && mid.resident(0) && !root.resident(0));
        root.append({"catch", "Catch"}, [&] {
            try {
                mid.preload(1);
            } catch (const std::runtime_error&) {
            }
            return std::make_unique<MidRef>(0);
        });
        CHECK(root.get(1).index() == 0);
        CHECK(root.resident(1) && !mid.resident(1) && !leaf.resident(2) && mid.count(0) == 1);
        CHECK(leaf.resident(1));
        CHECK(all.purge() == 4);
        // Failed root is destroyed immediately; successful prerequisites are
        // destroyed only by the subsequent explicit dependent-first purge.
        std::vector<int> destroyed;
        destroyed.reserve(3);
        DynamicResourceList<CLogged, CLeafTag> logged_leaf({"logged.leaf", "Logged Leaf"});
        DynamicResourceList<CLogged, CMidTag> logged_mid({"logged.mid", "Logged Mid"});
        DynamicResourceList<CLogged, CRootTag> logged_root({"logged.root", "Logged Root"});
        logged_leaf.append({"a", "A"}, [&] { return std::make_unique<CLogged>(1, destroyed); });
        logged_mid.append({"a", "A"}, [&] {
            auto p = std::make_unique<CLogged>(2, destroyed);
            logged_leaf.preload(0);
            return p;
        });
        logged_root.append({"a", "A"}, [&] {
            auto p = std::make_unique<CLogged>(3, destroyed);
            logged_leaf.preload(0);
            logged_mid.preload(0);
            throw std::runtime_error("load failed");
            return p;
        });
        THROWS(logged_root.preload(0));
        CHECK(destroyed == std::vector<int>({3}));
        CHECK(!logged_root.resident(0) && logged_mid.resident(0) && logged_leaf.resident(0));
        CMasterResourceList logged_all(CName{"logged.master", "Logged Master"}, logged_root,
                                      logged_mid, logged_leaf);
        CHECK(logged_all.purge() == 2);
        CHECK(destroyed == std::vector<int>({3, 2, 1}));
        std::cout << "cross catalog loading PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
