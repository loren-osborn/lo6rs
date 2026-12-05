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
struct CTag {
    using dependencies = CDependencies<>;
    static constexpr auto SAME_LIST = SameList::CYCLIC;
};
struct CPayload;
using List = DynamicResourceList<CPayload, CTag>;
List& catalog();
using Ref = CResourceIndex<catalog, true, CTag>;
struct CPayload {
    std::vector<Ref> refs;
};
int visits = 0;
bool bad_edges = false;
List& catalog() {
    static List list({"sparse", "Sparse"}, [](const CPayload& p, const List::Visit& visit) {
        ++visits;
        for (auto& r : p.refs) {
            visit(r.index());
            if (bad_edges)
                visit(r.index());
        }
    });
    return list;
}
int main() {
    try {
        auto& l = catalog();
        l.append({"a", "A"}, [] {
            auto p = std::make_unique<CPayload>();
            p->refs.emplace_back(1);
            p->refs.emplace_back(2);
            return p;
        });
        l.append({"b", "B"}, [] {
            auto p = std::make_unique<CPayload>();
            p->refs.emplace_back(0);
            return p;
        });
        for (int i = 2; i < 10000; ++i)
            l.append({std::to_string(i), std::to_string(i)},
                     [] { return std::make_unique<CPayload>(); });
        CHECK(l.residentCount() == 0);
        l.preload(0);
        l.preload(1);
        CHECK(l.residentCount() == 2 && !l.resident(2));
        {
            Ref root(0);
            visits = 0;
            CHECK(l.purge() == 0 && visits == 2 && l.residentCount() == 2);
        }
        bad_edges = true;
        THROWS(l.purge());
        CHECK(l.residentCount() == 2 && l.count(0) == 1 && l.count(1) == 1 && l.count(2) == 1);
        bad_edges = false;
        visits = 0;
        CHECK(l.purge() == 2 && visits == 2 && l.residentCount() == 0 && l.count(2) == 0);
        l.preload(9999);
        CHECK(l.residentCount() == 1);
        l.erase(9999);
        CHECK(l.residentCount() == 0);
        auto broken = l.append({"broken", "Broken"}, [&] {
            auto p = std::make_unique<CPayload>();
            p->refs.emplace_back(2);
            l.preload(2);
            throw std::runtime_error("fail");
            return p;
        });
        THROWS(l.preload(broken));
        CHECK(l.residentCount() == 1 && l.resident(2) && !l.resident(broken) && l.count(2) == 0);
        CHECK(l.purge() == 1);
        std::cout << "sparse cycles PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
