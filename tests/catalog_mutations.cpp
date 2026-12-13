#include <lo6rs/catalogs.hpp>
#include <iostream>
#include <random>

namespace lo6rs_test_catalog_mutations {

using namespace lo6rs;
using namespace lo6rs::resources;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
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
    std::array<Ref, 2> m_refs;
};
List& catalog() {
    static List l({"mutable", "Mutable"}, [](const CPayload& p, const List::Visit& visit) {
        for (auto& r : p.m_refs)
            if (r)
                visit(r.index());
    });
    return l;
}
int run() {
    try {
        struct CExpected {
            bool m_bResident = false, m_bDeleted = false;
            std::array<int, 2> m_edges{-1, -1};
            unsigned m_external = 0;
        };
        auto& l = catalog();
        std::vector<CExpected> model;
        std::vector<std::vector<Ref>> roots;
        std::mt19937 rng(137);
        auto append = [&] {
            auto name = std::to_string(model.size());
            LO6RS_TEST_CHECK(l.append({name, name}, [] { return std::make_unique<CPayload>(); }) ==
                             static_cast<int>(model.size()));
            model.emplace_back();
            roots.emplace_back();
        };
        for (int i = 0; i < 16; ++i)
            append();
        auto counts = [&] {
            std::vector<unsigned> result;
            for (auto& e : model)
                result.push_back(e.m_external);
            for (auto& e : model)
                if (e.m_bResident)
                    for (auto j : e.m_edges)
                        if (j >= 0)
                            ++result[j];
            return result;
        };
        auto verify = [&] {
            auto expected = counts();
            std::size_t resident = 0;
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(model.size()); ++i) {
                auto& e = model[i];
                LO6RS_TEST_CHECK(l.validId(i) != e.m_bDeleted);
                LO6RS_TEST_CHECK(l.resident(i) == e.m_bResident);
                LO6RS_TEST_CHECK(l.count(i) == (e.m_bDeleted ? DELETED_REFCOUNT : expected[i]));
                if (e.m_bResident)
                    ++resident;
            }
            LO6RS_TEST_CHECK(l.residentCount() == resident);
        };
        auto purge = [&] {
            std::vector<bool> marked(model.size());
            std::vector<int> work;
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(model.size()); ++i)
                if (model[i].m_external) {
                    marked[i] = true;
                    work.push_back(i);
                }
            while (!work.empty()) {
                auto i = work.back();
                work.pop_back();
                if (model[i].m_bResident)
                    for (auto d : model[i].m_edges)
                        if (d >= 0 && !marked[d]) {
                            marked[d] = true;
                            work.push_back(d);
                        }
            }
            std::size_t removed = 0;
            for (std::size_t i = 0; i < model.size(); ++i)
                if (model[i].m_bResident && !marked[i]) {
                    model[i].m_bResident = false;
                    model[i].m_edges = {-1, -1};
                    ++removed;
                }
            LO6RS_TEST_CHECK(l.purge() == removed);
        };
        for (int step = 0; step < 2500; ++step) {
            int i = rng() % model.size();
            int action = rng() % 7;
            if (action == 5) {
                purge();
                verify();
                continue;
            }
            if (action == 6) {
                append();
                verify();
                continue;
            }
            auto& e = model[i];
            if (e.m_bDeleted)
                continue;
            switch (action) {
            case 0:
                roots[i].emplace_back(i);
                ++e.m_external;
                break;
            case 1:
                if (e.m_external) {
                    roots[i].pop_back();
                    --e.m_external;
                }
                break;
            case 2:
                l.preload(i);
                e.m_bResident = true;
                break;
            case 3:
                if (e.m_bResident) {
                    auto edge = rng() % 2;
                    int next = static_cast<int>(rng() % (model.size() + 1)) - 1;
                    auto outcome = l.get(i).m_refs[edge].trySet(next, [](auto&, auto, auto) {});
                    if (next >= 0 && model[next].m_bDeleted)
                        LO6RS_TEST_CHECK(!outcome.m_bSuccess && outcome.m_index == e.m_edges[edge]);
                    else {
                        LO6RS_TEST_CHECK(outcome.m_bSuccess && outcome.m_index == next);
                        e.m_edges[edge] = next;
                    }
                }
                break;
            case 4:
                if (!counts()[i]) {
                    l.erase(i);
                    e.m_bDeleted = true;
                    e.m_bResident = false;
                    e.m_edges = {-1, -1};
                } else {
                    bool rejected_bool = false;
                    try {
                        l.erase(i);
                    } catch (const std::logic_error&) {
                        rejected_bool = true;
                    }
                    LO6RS_TEST_CHECK(rejected_bool);
                }
                break;
            }
            verify();
        }
        for (std::size_t i = 0; i < model.size(); ++i) {
            roots[i].clear();
            model[i].m_external = 0;
        }
        purge();
        verify();
        LO6RS_TEST_CHECK(l.residentCount() == 0);
        std::cout << "catalog mutations PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_catalog_mutations

#undef LO6RS_TEST_CHECK

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_catalog_mutations::run();
}
#endif
