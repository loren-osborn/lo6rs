#include <lo6rs/catalogs.hpp>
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
struct Tag {
    using dependencies = CDependencies<>;
};
int main() {
    try {
        DynamicResourceList<int, Tag> list({"candidates", "Candidates"});
        struct CEntry {
            unsigned count{};
            bool resident{}, deleted{};
        };
        std::vector<CEntry> expected;
        std::mt19937 rng(723);
        auto add = [&] {
            auto n = std::to_string(expected.size());
            CHECK(list.append({n, n}, [] { return std::make_unique<int>(42); }) ==
                  static_cast<int>(expected.size()));
            expected.push_back({});
        };
        for (int i = 0; i < 25; ++i)
            add();
        auto verify = [&] {
            std::size_t candidates = 0;
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(expected.size()); ++i) {
                auto& e = expected[i];
                CHECK(list.valid_id(i) == !e.deleted);
                if (e.deleted) {
                    CHECK(list.count(i) == deleted_refcount && !list.resident(i));
                    continue;
                }
                CHECK(list.count(i) == e.count && list.resident(i) == e.resident);
                candidates += e.resident && !e.count;
            }
            CHECK(list.purge_candidate_count() == candidates);
        };
        for (int step = 0; step < 3000; ++step) {
            auto i = static_cast<std::int32_t>(rng() % expected.size());
            auto action = rng() % 6;
            if (action == 5) {
                add();
                verify();
                continue;
            }
            if (action == 4) {
                std::size_t n = 0;
                for (auto& e : expected)
                    if (!e.deleted && e.resident && !e.count) {
                        e.resident = false;
                        ++n;
                    }
                CHECK(list.purge() == n);
                verify();
                continue;
            }
            auto& e = expected[i];
            if (e.deleted)
                continue;
            switch (action) {
            case 0:
                list.retain(i);
                ++e.count;
                break;
            case 1:
                if (e.count) {
                    list.release(i);
                    --e.count;
                } else
                    THROWS(list.release(i));
                break;
            case 2:
                list.preload(i);
                e.resident = true;
                break;
            case 3:
                if (!e.count) {
                    list.erase(i);
                    e.resident = false;
                    e.deleted = true;
                } else
                    THROWS(list.erase(i));
                break;
            }
            verify();
        }
        auto bad = list.append({"bad", "Bad"}, [] { return std::unique_ptr<int>{}; });
        auto before = list.purge_candidate_count();
        THROWS(list.preload(bad));
        CHECK(list.purge_candidate_count() == before && !list.resident(bad));
        std::cout << "catalog candidates PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
