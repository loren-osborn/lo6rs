#include <lo6rs/catalogs.hpp>
#include <iostream>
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
struct CTag {
    using Dependencies = CDependencies<>;
    static constexpr auto SAME_LIST = SameList::CYCLIC;
};
struct CPayload;
using List = DynamicResourceList<CPayload, CTag>;
List& catalog();
using Ref = CResourceIndex<catalog, true, CTag>;
struct CPayload {
    std::vector<Ref> m_refs;
};
int g_visits = 0;
bool g_bBadEdges = false;
List& catalog() {
    static List list({"sparse", "Sparse"}, [](const CPayload& p, const List::Visit& visit) {
        ++g_visits;
        for (auto& r : p.m_refs) {
            visit(r.index());
            if (g_bBadEdges)
                visit(r.index());
        }
    });
    return list;
}
int main() {
    try {
        auto& l = catalog();
        l.append({"a", "A"}, [] {
            auto payload_ptr = std::make_unique<CPayload>();
            payload_ptr->m_refs.emplace_back(1);
            payload_ptr->m_refs.emplace_back(2);
            return payload_ptr;
        });
        l.append({"b", "B"}, [] {
            auto payload_ptr = std::make_unique<CPayload>();
            payload_ptr->m_refs.emplace_back(0);
            return payload_ptr;
        });
        for (int i = 2; i < 10000; ++i)
            l.append({std::to_string(i), std::to_string(i)},
                     [] { return std::make_unique<CPayload>(); });
        LO6RS_TEST_CHECK(l.residentCount() == 0);
        l.preload(0);
        l.preload(1);
        LO6RS_TEST_CHECK(l.residentCount() == 2 && !l.resident(2));
        {
            Ref root(0);
            g_visits = 0;
            LO6RS_TEST_CHECK(l.purge() == 0 && g_visits == 2 && l.residentCount() == 2);
        }
        g_bBadEdges = true;
        LO6RS_TEST_THROWS(l.purge());
        LO6RS_TEST_CHECK(l.residentCount() == 2 && l.count(0) == 1 && l.count(1) == 1 &&
                         l.count(2) == 1);
        g_bBadEdges = false;
        g_visits = 0;
        LO6RS_TEST_CHECK(l.purge() == 2 && g_visits == 2 && l.residentCount() == 0 &&
                         l.count(2) == 0);
        l.preload(9999);
        LO6RS_TEST_CHECK(l.residentCount() == 1);
        l.erase(9999);
        LO6RS_TEST_CHECK(l.residentCount() == 0);
        auto broken = l.append({"broken", "Broken"}, [&]() -> std::unique_ptr<CPayload> {
            auto payload_ptr = std::make_unique<CPayload>();
            payload_ptr->m_refs.emplace_back(2);
            l.preload(2);
            throw std::runtime_error("fail");
        });
        LO6RS_TEST_THROWS(l.preload(broken));
        LO6RS_TEST_CHECK(l.residentCount() == 1 && l.resident(2) && !l.resident(broken) &&
                         l.count(2) == 0);
        LO6RS_TEST_CHECK(l.purge() == 1);
        std::cout << "sparse cycles PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
