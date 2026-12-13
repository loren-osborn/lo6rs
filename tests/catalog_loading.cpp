#include <lo6rs/catalogs.hpp>
#include <iostream>

namespace lo6rs_test_catalog_loading {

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
    int m_value{};
    std::vector<Ref> m_refs;
};
List& catalog() {
    static List list({"loading", "Loading"}, [](const CPayload& p, const List::Visit& visit) {
        for (auto& r : p.m_refs)
            if (r)
                visit(r.index());
    });
    return list;
}
int run() {
    try {
        auto& l = catalog();
        int allocations = 0;
        bool fail_bool = true;
        l.append({"a", "A"}, [&] {
            ++allocations;
            auto payload_ptr = std::make_unique<CPayload>();
            payload_ptr->m_refs.emplace_back(1);
            LO6RS_TEST_CHECK(l.get(1).m_value == 20);
            LO6RS_TEST_CHECK(l.resident(1));
            if (fail_bool)
                throw std::runtime_error("failed A");
            payload_ptr->m_value = 10;
            return payload_ptr;
        });
        l.append({"b", "B"}, [&] {
            ++allocations;
            auto payload_ptr = std::make_unique<CPayload>();
            payload_ptr->m_value = 20;
            payload_ptr->m_refs.emplace_back(0);
            LO6RS_TEST_CHECK(!l.resident(0));
            LO6RS_TEST_THROWS(l.itemAddress(0));
            return payload_ptr;
        });
        // A failed dependent must not evict a completed prerequisite, even in its own catalog.
        {
            Ref root(0);
            LO6RS_TEST_THROWS(root.get());
            LO6RS_TEST_CHECK(!l.resident(0) && l.resident(1));
            LO6RS_TEST_CHECK(l.count(0) == 2 && l.count(1) == 0);
            fail_bool = false;
            LO6RS_TEST_CHECK(root.get().m_value == 10);
            LO6RS_TEST_CHECK(allocations == 3 && l.count(0) == 2 && l.count(1) == 1);
            LO6RS_TEST_CHECK(l.purge() == 0);
        }
        LO6RS_TEST_CHECK(l.purge() == 2 && l.count(0) == 0 && l.count(1) == 0);
        // Circular retention alone never recursively loads a payload.
        int cyclic_loads = 0;
        l.append({"c", "C"}, [&] {
            ++cyclic_loads;
            auto payload_ptr = std::make_unique<CPayload>();
            payload_ptr->m_refs.emplace_back(3);
            return payload_ptr;
        });
        l.append({"d", "D"}, [&] {
            ++cyclic_loads;
            auto payload_ptr = std::make_unique<CPayload>();
            payload_ptr->m_refs.emplace_back(2);
            return payload_ptr;
        });
        {
            Ref root(2);
            root.get();
            LO6RS_TEST_CHECK(cyclic_loads == 1 && l.resident(2) && !l.resident(3));
            l.preload(3);
            LO6RS_TEST_CHECK(cyclic_loads == 2 && l.count(2) == 2 && l.count(3) == 1 &&
                             l.purge() == 0);
        }
        LO6RS_TEST_CHECK(l.purge() == 2);
        // Recursive dereferencing is an error, not access to an unfinished object.
        bool recurse_bool = true;
        l.append({"e", "E"}, [&] {
            auto payload_ptr = std::make_unique<CPayload>();
            payload_ptr->m_refs.emplace_back(5);
            if (recurse_bool)
                l.preload(5);
            return payload_ptr;
        });
        l.append({"f", "F"}, [&] {
            auto payload_ptr = std::make_unique<CPayload>();
            payload_ptr->m_refs.emplace_back(4);
            if (recurse_bool)
                l.preload(4);
            return payload_ptr;
        });
        LO6RS_TEST_THROWS(l.get(4));
        LO6RS_TEST_CHECK(!l.resident(4) && !l.resident(5) && l.count(4) == 0 && l.count(5) == 0);
        recurse_bool = false;
        l.preload(4);
        l.preload(5);
        LO6RS_TEST_CHECK(l.purge() == 2);
        // A loader may handle a failed prerequisite and return a valid fallback.
        l.append({"fallback", "Fallback"}, [&] {
            LO6RS_TEST_THROWS(l.get(7));
            LO6RS_TEST_THROWS(l.get(6));
            LO6RS_TEST_THROWS(l.purge());
            LO6RS_TEST_THROWS(l.erase(7));
            auto payload_ptr = std::make_unique<CPayload>();
            payload_ptr->m_value = 42;
            return payload_ptr;
        });
        l.append({"null", "Null"}, [] { return std::unique_ptr<CPayload>{}; });
        LO6RS_TEST_CHECK(l.get(6).m_value == 42 && l.resident(6) && !l.resident(7));
        LO6RS_TEST_CHECK(l.purge() == 1);
        // A previously loaded resource survives another failure unchanged.
        l.preload(2);
        l.append({"broken", "Broken"}, [&]() -> std::unique_ptr<CPayload> {
            LO6RS_TEST_CHECK(l.resident(2));
            l.preload(3);
            throw std::runtime_error("failed");
        });
        LO6RS_TEST_THROWS(l.get(8));
        LO6RS_TEST_CHECK(l.resident(2) && l.resident(3) && !l.resident(8));
        LO6RS_TEST_CHECK(l.purge() == 2);
        std::cout << "catalog loading PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_catalog_loading

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_catalog_loading::run();
}
#endif
