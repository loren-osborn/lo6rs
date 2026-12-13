#include <lo6rs/catalogs.hpp>
#include <iostream>
#include <random>

namespace lo6rs_test_catalog_candidates {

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
};
int run() {
    try {
        DynamicResourceList<int, CTag> list({"candidates", "Candidates"});
        struct CEntry {
            unsigned m_count{};
            bool m_bResident{}, m_bDeleted{};
        };
        std::vector<CEntry> expected;
        std::mt19937 rng(723);
        auto add = [&] {
            auto n = std::to_string(expected.size());
            LO6RS_TEST_CHECK(list.append({n, n}, [] { return std::make_unique<int>(42); }) ==
                             static_cast<int>(expected.size()));
            expected.push_back({});
        };
        for (int i = 0; i < 25; ++i)
            add();
        auto verify = [&] {
            std::size_t candidates = 0;
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(expected.size()); ++i) {
                auto& e = expected[i];
                LO6RS_TEST_CHECK(list.validId(i) == !e.m_bDeleted);
                if (e.m_bDeleted) {
                    LO6RS_TEST_CHECK(list.count(i) == DELETED_REFCOUNT && !list.resident(i));
                    continue;
                }
                LO6RS_TEST_CHECK(list.count(i) == e.m_count && list.resident(i) == e.m_bResident);
                candidates += e.m_bResident && !e.m_count;
            }
            LO6RS_TEST_CHECK(list.purgeCandidateCount() == candidates);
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
                    if (!e.m_bDeleted && e.m_bResident && !e.m_count) {
                        e.m_bResident = false;
                        ++n;
                    }
                LO6RS_TEST_CHECK(list.purge() == n);
                verify();
                continue;
            }
            auto& e = expected[i];
            if (e.m_bDeleted)
                continue;
            switch (action) {
            case 0:
                list.retain(i);
                ++e.m_count;
                break;
            case 1:
                if (e.m_count) {
                    list.release(i);
                    --e.m_count;
                } else
                    LO6RS_TEST_THROWS(list.release(i));
                break;
            case 2:
                list.preload(i);
                e.m_bResident = true;
                break;
            case 3:
                if (!e.m_count) {
                    list.erase(i);
                    e.m_bResident = false;
                    e.m_bDeleted = true;
                } else
                    LO6RS_TEST_THROWS(list.erase(i));
                break;
            }
            verify();
        }
        auto bad = list.append({"bad", "Bad"}, [] { return std::unique_ptr<int>{}; });
        auto before = list.purgeCandidateCount();
        LO6RS_TEST_THROWS(list.preload(bad));
        LO6RS_TEST_CHECK(list.purgeCandidateCount() == before && !list.resident(bad));
        std::cout << "catalog candidates PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_catalog_candidates

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_catalog_candidates::run();
}
#endif
