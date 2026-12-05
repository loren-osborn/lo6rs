#include <lo6rs/lo6rs.hpp>
#include <iostream>
#include <random>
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
struct LeafTag {
    using dependencies = CDependencies<>;
};
struct CycleTag {
    using dependencies = CDependencies<LeafTag>;
    static constexpr auto same_list = SameList::CYCLIC;
};
struct TopTag {
    using dependencies = CDependencies<CycleTag, LeafTag>;
};
using Leaves = StaticResourceList<int, LeafTag>;
Leaves& leaves() {
    static Leaves l({"leaf", "Leaf"});
    return l;
}
struct Payload;
using Cycles = DynamicResourceList<Payload, CycleTag>;
Cycles& cycles();
using Link = CResourceIndex<cycles, true, CycleTag>;
using LeafRef = CResourceIndex<leaves, false, CycleTag>;
struct Payload {
    std::vector<Link> links;
    LeafRef leaf;
};
Cycles& cycles() {
    static Cycles l({"cycle", "Cycle"}, [](const Payload& p, const Cycles::Visit& visit) {
        for (auto& link : p.links)
            if (link)
                visit(link.index());
    });
    return l;
}
using TopLink = CResourceIndex<cycles, false, TopTag>;
using Top = StaticResourceList<TopLink, TopTag>;
int main() {
    try {
        auto& l = leaves();
        l.append({"zero", "Zero"}, [] { return std::make_unique<int>(0); });
        l.seal();
        auto& c = cycles();
        constexpr int n = 16;
        std::mt19937 rng(42);
        std::vector<std::vector<int>> edges(n);
        for (auto& row : edges) {
            for (int k = 0; k < 3; ++k)
                row.push_back(rng() % n);
        }
        for (int i = 0; i < n; ++i) {
            c.append({std::to_string(i), std::to_string(i)}, [&, i] {
                auto p = std::make_unique<Payload>();
                for (auto d : edges[i])
                    p->links.emplace_back(d);
                return p;
            });
        }
        c.seal();
        std::vector<bool> resident(n);
        std::vector<unsigned> external(n);
        std::vector<std::vector<Link>> holds(n);
        auto verify = [&] {
            std::vector<unsigned> counts = external;
            unsigned leaf_count = 0;
            for (int i = 0; i < n; ++i)
                if (resident[i]) {
                    ++leaf_count;
                    for (int j : edges[i])
                        ++counts[j];
                }
            for (int i = 0; i < n; ++i)
                CHECK(c.count(i) == counts[i] && c.resident(i) == resident[i]);
            CHECK(l.count(0) == leaf_count);
        };
        auto expected_purge = [&] {
            std::vector<bool> live(n);
            auto visit = [&](auto&& self, int i) -> void {
                if (live[i])
                    return;
                live[i] = true;
                if (resident[i])
                    for (auto d : edges[i])
                        self(self, d);
            };
            for (int i = 0; i < n; ++i)
                if (external[i])
                    visit(visit, i);
            std::size_t removed = 0;
            for (int i = 0; i < n; ++i)
                if (resident[i] && !live[i]) {
                    resident[i] = false;
                    ++removed;
                }
            return removed;
        };
        for (int step = 0; step < 1000; ++step) {
            int i = rng() % n;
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
                CHECK(c.purge() == expected_purge());
            }
            verify();
        }
        for (int i = 0; i < n; ++i) {
            holds[i].clear();
            external[i] = 0;
        }
        CHECK(c.purge() == expected_purge());
        verify();
        Top top({"top", "Top"});
        top.append({"root", "Root"}, [] { return std::make_unique<TopLink>(0); });
        top.seal();
        CMasterResourceList master(top, c, l);
        CHECK(master.order()[0] == &l && master.order()[1] == &c && master.order()[2] == &top);
        master.preload_all();
        CHECK(top.resident(0) && c.resident(0) && l.resident(0));
        CHECK(master.purge() == n + 2);
        CHECK(l.count(0) == 0 && !l.resident(0));
        for (int i = 0; i < n; ++i)
            CHECK(c.count(i) == 0 && !c.resident(i));
        auto recursive = c.append({"recursive", "Recursive"}, [&] {
            c.preload(n);
            return std::make_unique<Payload>();
        });
        CHECK(recursive == n);
        THROWS(c.preload(recursive));
        CHECK(!c.resident(recursive) && !c.count(recursive) && !l.count(0));
        auto during_load = c.append({"bad-purge", "Bad Purge"}, [&] {
            l.purge();
            return std::make_unique<Payload>();
        });
        THROWS(c.preload(during_load));
        CHECK(!c.resident(during_load));
        auto undeclared = top.valid_id(1);
        CHECK(!undeclared);
        CHECK(catalog_detail::increment_count(deleted_refcount - 2) == deleted_refcount - 1);
        THROWS(catalog_detail::increment_count(deleted_refcount - 1));
        THROWS(catalog_detail::increment_count(deleted_refcount));
        THROWS(catalog_detail::decrement_count(0));
        THROWS(catalog_detail::decrement_count(deleted_refcount));
        std::cout << "catalog graph model PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
