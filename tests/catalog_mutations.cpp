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
struct CTag {
    using dependencies = CDependencies<>;
    static constexpr auto SAME_LIST = SameList::CYCLIC;
};
struct CPayload;
using List = DynamicResourceList<CPayload, CTag>;
List& catalog();
using Ref = CResourceIndex<catalog, true, CTag>;
struct CPayload {
    std::array<Ref, 2> refs;
};
List& catalog() {
    static List l({"mutable", "Mutable"}, [](const CPayload& p, const List::Visit& visit) {
        for (auto& r : p.refs)
            if (r)
                visit(r.index());
    });
    return l;
}
int main() {
    try {
        struct CExpected {
            bool resident = false, deleted = false;
            std::array<int, 2> edges{-1, -1};
            unsigned external = 0;
        };
        auto& l = catalog();
        std::vector<CExpected> model;
        std::vector<std::vector<Ref>> roots;
        std::mt19937 rng(137);
        auto append = [&] {
            auto name = std::to_string(model.size());
            CHECK(l.append({name, name}, [] { return std::make_unique<CPayload>(); }) ==
                  static_cast<int>(model.size()));
            model.emplace_back();
            roots.emplace_back();
        };
        for (int i = 0; i < 16; ++i)
            append();
        auto counts = [&] {
            std::vector<unsigned> result;
            for (auto& e : model)
                result.push_back(e.external);
            for (auto& e : model)
                if (e.resident)
                    for (auto j : e.edges)
                        if (j >= 0)
                            ++result[j];
            return result;
        };
        auto verify = [&] {
            auto expected = counts();
            std::size_t resident = 0;
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(model.size()); ++i) {
                auto& e = model[i];
                CHECK(l.validId(i) != e.deleted);
                CHECK(l.resident(i) == e.resident);
                CHECK(l.count(i) == (e.deleted ? DELETED_REFCOUNT : expected[i]));
                if (e.resident)
                    ++resident;
            }
            CHECK(l.residentCount() == resident);
        };
        auto purge = [&] {
            std::vector<bool> marked(model.size());
            std::vector<int> work;
            for (std::int32_t i = 0; i < static_cast<std::int32_t>(model.size()); ++i)
                if (model[i].external) {
                    marked[i] = true;
                    work.push_back(i);
                }
            while (!work.empty()) {
                auto i = work.back();
                work.pop_back();
                if (model[i].resident)
                    for (auto d : model[i].edges)
                        if (d >= 0 && !marked[d]) {
                            marked[d] = true;
                            work.push_back(d);
                        }
            }
            std::size_t removed = 0;
            for (std::size_t i = 0; i < model.size(); ++i)
                if (model[i].resident && !marked[i]) {
                    model[i].resident = false;
                    model[i].edges = {-1, -1};
                    ++removed;
                }
            CHECK(l.purge() == removed);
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
            if (e.deleted)
                continue;
            switch (action) {
            case 0:
                roots[i].emplace_back(i);
                ++e.external;
                break;
            case 1:
                if (e.external) {
                    roots[i].pop_back();
                    --e.external;
                }
                break;
            case 2:
                l.preload(i);
                e.resident = true;
                break;
            case 3:
                if (e.resident) {
                    auto edge = rng() % 2;
                    int next = static_cast<int>(rng() % (model.size() + 1)) - 1;
                    auto outcome = l.get(i).refs[edge].try_set(next, [](auto&, auto, auto) {});
                    if (next >= 0 && model[next].deleted)
                        CHECK(!outcome.m_bSuccess && outcome.m_index == e.edges[edge]);
                    else {
                        CHECK(outcome.m_bSuccess && outcome.m_index == next);
                        e.edges[edge] = next;
                    }
                }
                break;
            case 4:
                if (!counts()[i]) {
                    l.erase(i);
                    e.deleted = true;
                    e.resident = false;
                    e.edges = {-1, -1};
                } else {
                    bool rejected = false;
                    try {
                        l.erase(i);
                    } catch (const std::logic_error&) {
                        rejected = true;
                    }
                    CHECK(rejected);
                }
                break;
            }
            verify();
        }
        for (std::size_t i = 0; i < model.size(); ++i) {
            roots[i].clear();
            model[i].external = 0;
        }
        purge();
        verify();
        CHECK(l.residentCount() == 0);
        std::cout << "catalog mutations PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
