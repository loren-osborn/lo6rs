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
struct Tag {
    using dependencies = Dependencies<>;
    static constexpr auto same_list = SameList::cyclic;
};
struct Payload;
using List = DynamicResourceList<Payload, Tag>;
List& catalog();
using Ref = ResourceIndex<catalog, true, Tag>;
struct Payload {
    int value{};
    std::vector<Ref> refs;
};
List& catalog() {
    static List list({"loading", "Loading"}, [](const Payload& p, const List::Visit& visit) {
        for (auto& r : p.refs)
            if (r)
                visit(r.index());
    });
    return list;
}
int main() {
    try {
        auto& l = catalog();
        int allocations = 0;
        bool fail = true;
        l.append({"a", "A"}, [&] {
            ++allocations;
            auto p = std::make_unique<Payload>();
            p->refs.emplace_back(1);
            CHECK(l.get(1).value == 20);
            CHECK(l.resident(1));
            if (fail)
                throw std::runtime_error("failed A");
            p->value = 10;
            return p;
        });
        l.append({"b", "B"}, [&] {
            ++allocations;
            auto p = std::make_unique<Payload>();
            p->value = 20;
            p->refs.emplace_back(0);
            CHECK(!l.resident(0));
            THROWS(l.item_address(0));
            return p;
        });
        // A failed dependent must not evict a completed prerequisite, even in its own catalog.
        {
            Ref root(0);
            THROWS(root.get());
            CHECK(!l.resident(0) && l.resident(1));
            CHECK(l.count(0) == 2 && l.count(1) == 0);
            fail = false;
            CHECK(root.get().value == 10);
            CHECK(allocations == 3 && l.count(0) == 2 && l.count(1) == 1);
            CHECK(l.purge() == 0);
        }
        CHECK(l.purge() == 2 && l.count(0) == 0 && l.count(1) == 0);
        // Circular retention alone never recursively loads a payload.
        int cyclic_loads = 0;
        l.append({"c", "C"}, [&] {
            ++cyclic_loads;
            auto p = std::make_unique<Payload>();
            p->refs.emplace_back(3);
            return p;
        });
        l.append({"d", "D"}, [&] {
            ++cyclic_loads;
            auto p = std::make_unique<Payload>();
            p->refs.emplace_back(2);
            return p;
        });
        {
            Ref root(2);
            root.get();
            CHECK(cyclic_loads == 1 && l.resident(2) && !l.resident(3));
            l.preload(3);
            CHECK(cyclic_loads == 2 && l.count(2) == 2 && l.count(3) == 1 && l.purge() == 0);
        }
        CHECK(l.purge() == 2);
        // Recursive dereferencing is an error, not access to an unfinished object.
        bool recurse = true;
        l.append({"e", "E"}, [&] {
            auto p = std::make_unique<Payload>();
            p->refs.emplace_back(5);
            if (recurse)
                l.preload(5);
            return p;
        });
        l.append({"f", "F"}, [&] {
            auto p = std::make_unique<Payload>();
            p->refs.emplace_back(4);
            if (recurse)
                l.preload(4);
            return p;
        });
        THROWS(l.get(4));
        CHECK(!l.resident(4) && !l.resident(5) && l.count(4) == 0 && l.count(5) == 0);
        recurse = false;
        l.preload(4);
        l.preload(5);
        CHECK(l.purge() == 2);
        // A loader may handle a failed prerequisite and return a valid fallback.
        l.append({"fallback", "Fallback"}, [&] {
            THROWS(l.get(7));
            THROWS(l.get(6));
            THROWS(l.purge());
            THROWS(l.erase(7));
            auto p = std::make_unique<Payload>();
            p->value = 42;
            return p;
        });
        l.append({"null", "Null"}, [] { return std::unique_ptr<Payload>{}; });
        CHECK(l.get(6).value == 42 && l.resident(6) && !l.resident(7));
        CHECK(l.purge() == 1);
        // A previously loaded resource survives another failure unchanged.
        l.preload(2);
        l.append({"broken", "Broken"}, [&] {
            CHECK(l.resident(2));
            l.preload(3);
            throw std::runtime_error("failed");
            return std::make_unique<Payload>();
        });
        THROWS(l.get(8));
        CHECK(l.resident(2) && l.resident(3) && !l.resident(8));
        CHECK(l.purge() == 2);
        std::cout << "catalog loading PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
