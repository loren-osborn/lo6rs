#include <lo6rs/lo6rs.hpp>
#include <iostream>
#include <random>

namespace lo6rs_test_catalog_graph {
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
struct CCycleTag {
    using Dependencies = CDependencies<CLeafTag>;
    static constexpr auto SAME_LIST = SameList::CYCLIC;
};
struct CTopTag {
    using Dependencies = CDependencies<CCycleTag, CLeafTag>;
};
using Leaves = StaticResourceList<int, CLeafTag>;
Leaves& leaves() {
    static Leaves l({"leaf", "Leaf"});
    return l;
}
struct CPayload;
using Cycles = DynamicResourceList<CPayload, CCycleTag>;
Cycles& cycles();
using Link = CResourceIndex<cycles, true, CCycleTag>;
using LeafRef = CResourceIndex<leaves, false, CCycleTag>;
struct CPayload {
    std::vector<Link> m_links;
    LeafRef m_leaf;
};
Cycles& cycles() {
    static Cycles l({"cycle", "Cycle"}, [](const CPayload& p, const Cycles::Visit& visit) {
        for (auto& link : p.m_links)
            if (link)
                visit(link.index());
    });
    return l;
}
using TopLink = CResourceIndex<cycles, false, CTopTag>;
using Top = StaticResourceList<TopLink, CTopTag>;
int run() {
    try {
        auto& l = leaves();
        l.append({"zero", "Zero"}, [] { return std::make_unique<int>(0); });
        l.seal();
        auto& c = cycles();
        constexpr int N = 16;
        std::mt19937 rng(42);
        std::vector<std::vector<int>> edges(N);
        for (auto& row : edges) {
            for (int k = 0; k < 3; ++k)
                row.push_back(rng() % N);
        }
        for (int i = 0; i < N; ++i) {
            c.append({std::to_string(i), std::to_string(i)}, [&, i] {
                auto payload_ptr = std::make_unique<CPayload>();
                for (auto d : edges[i])
                    payload_ptr->m_links.emplace_back(d);
                return payload_ptr;
            });
        }
        c.seal();
        std::vector<bool> resident(N);
        std::vector<unsigned> external(N);
        std::vector<std::vector<Link>> holds(N);
        auto verify = [&] {
            std::vector<unsigned> counts = external;
            unsigned leaf_count = 0;
            for (int i = 0; i < N; ++i)
                if (resident[i]) {
                    ++leaf_count;
                    for (int j : edges[i])
                        ++counts[j];
                }
            for (int i = 0; i < N; ++i)
                LO6RS_TEST_CHECK(c.count(i) == counts[i] && c.resident(i) == resident[i]);
            LO6RS_TEST_CHECK(l.count(0) == leaf_count);
        };
        auto expected_purge = [&] {
            std::vector<bool> live(N);
            auto visit = [&](auto&& self, int i) -> void {
                if (live[i])
                    return;
                live[i] = true;
                if (resident[i])
                    for (auto d : edges[i])
                        self(self, d);
            };
            for (int i = 0; i < N; ++i)
                if (external[i])
                    visit(visit, i);
            std::size_t removed = 0;
            for (int i = 0; i < N; ++i)
                if (resident[i] && !live[i]) {
                    resident[i] = false;
                    ++removed;
                }
            return removed;
        };
        for (int step = 0; step < 1000; ++step) {
            int i = rng() % N;
            switch (rng() % 4) {
            case 0:
                holds[i].emplace_back(i);
                ++external[i];
                break;
            case 1:
                if (external[i]) {
                    holds[i].pop_back();
                    --external[i];
                }
                break;
            case 2:
                c.preload(i);
                resident[i] = true;
                break;
            default:
                LO6RS_TEST_CHECK(c.purge() == expected_purge());
            }
            verify();
        }
        for (int i = 0; i < N; ++i) {
            holds[i].clear();
            external[i] = 0;
        }
        LO6RS_TEST_CHECK(c.purge() == expected_purge());
        verify();
        Top top({"top", "Top"});
        top.append({"root", "Root"}, [] { return std::make_unique<TopLink>(0); });
        top.seal();
        CMasterResourceList master(top, c, l);
        LO6RS_TEST_CHECK(master.order()[0] == &l && master.order()[1] == &c &&
                         master.order()[2] == &top);
        master.preloadAll();
        LO6RS_TEST_CHECK(top.resident(0) && c.resident(0) && l.resident(0));
        LO6RS_TEST_CHECK(master.purge() == N + 2);
        LO6RS_TEST_CHECK(l.count(0) == 0 && !l.resident(0));
        for (int i = 0; i < N; ++i)
            LO6RS_TEST_CHECK(c.count(i) == 0 && !c.resident(i));
        auto recursive = c.append({"recursive", "Recursive"}, [&] {
            c.preload(N);
            return std::make_unique<CPayload>();
        });
        LO6RS_TEST_CHECK(recursive == N);
        LO6RS_TEST_THROWS(c.preload(recursive));
        LO6RS_TEST_CHECK(!c.resident(recursive) && !c.count(recursive) && !l.count(0));
        auto during_load = c.append({"bad-purge", "Bad Purge"}, [&] {
            l.purge();
            return std::make_unique<CPayload>();
        });
        LO6RS_TEST_THROWS(c.preload(during_load));
        LO6RS_TEST_CHECK(!c.resident(during_load));
        auto undeclared_bool = top.validId(1);
        LO6RS_TEST_CHECK(!undeclared_bool);
        LO6RS_TEST_CHECK(catalog_detail::increment_count(DELETED_REFCOUNT - 2) ==
                         DELETED_REFCOUNT - 1);
        LO6RS_TEST_THROWS(catalog_detail::increment_count(DELETED_REFCOUNT - 1));
        LO6RS_TEST_THROWS(catalog_detail::increment_count(DELETED_REFCOUNT));
        LO6RS_TEST_THROWS(catalog_detail::decrement_count(0));
        LO6RS_TEST_THROWS(catalog_detail::decrement_count(DELETED_REFCOUNT));
        std::cout << "catalog graph model PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_catalog_graph

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_catalog_graph::run();
}
#endif
