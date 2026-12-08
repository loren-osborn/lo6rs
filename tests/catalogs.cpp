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
struct CImageTag {
    using Dependencies = CDependencies<>;
};
struct CModelTag {
    using Dependencies = CDependencies<CImageTag>;
};
struct CCycleTag {
    using Dependencies = CDependencies<>;
    static constexpr auto SAME_LIST = SameList::CYCLIC;
};
struct CReverse {
    bool operator()(const CName& a, const CName& b) const {
        return a.m_human > b.m_human;
    }
};
struct CThrowingOrder {
    bool* m_pFail;
    bool operator()(const CName& a, const CName& b) const {
        if (*m_pFail)
            throw std::runtime_error("ordering failed");
        return a.m_human < b.m_human;
    }
};
using Images = StaticResourceList<int, CImageTag>;
using Models = DynamicResourceList<int, CModelTag, CReverse>;
Images& images() {
    static Images l({"images", "Images"});
    return l;
}
Models& models() {
    static Models l({"models", "Models"});
    return l;
}
using ImageRef = CResourceIndex<images>;
using ModelRef = CResourceIndex<models, true>;
struct CCycle;
using Cycles = DynamicResourceList<CCycle, CCycleTag>;
Cycles& cycles();
using CycleRef = CResourceIndex<cycles, true, CCycleTag>;
struct CCycle {
    std::vector<CycleRef> m_links;
};
Cycles& cycles() {
    static Cycles l({"cycles", "Cycles"}, [](const CCycle& c, const Cycles::Visit& visit) {
        for (auto& r : c.m_links)
            if (r)
                visit(r.index());
    });
    return l;
}
template <class T>
concept RvalueBorrowGet = requires(T&& value) { std::move(value).get(); };
static_assert(
    std::is_nothrow_move_constructible_v<ImageRef>); // Contextual handles retain catalog identity.
static_assert(!RvalueBorrowGet<CResourceBorrow<Images>>);
static_assert(!std::is_assignable_v<ImageRef&, int> && !std::is_copy_assignable_v<ImageRef> &&
              !std::is_move_assignable_v<ImageRef>);
static_assert(dependency_allowed<CModelTag, CImageTag> &&
              !dependency_allowed<CImageTag, CModelTag>);
struct COwner {
    ModelRef m_model;
    int m_calls = 0;
    bool m_bFail = false;
    // Compatibility contract: the historical macro still finds its token-pasted hook.
    void on_m_model_changing(const ModelRef& property, int old, int next) {
        LO6RS_TEST_CHECK(property.index() == old);
        LO6RS_TEST_CHECK(models().count(next) > 0);
        if (m_bFail)
            throw std::runtime_error("veto");
        ++m_calls;
    }
    auto change(int i) {
        return LO6RS_TRY_SET_RESOURCE(m_model, i);
    }
    void set(int i) {
        LO6RS_SET_RESOURCE(m_model, i);
    }
    void copyFrom(const ModelRef& r) {
        LO6RS_SET_RESOURCE(m_model, r);
    }
};
int main() {
    try {
        int loads = 0;
        auto& im = images();
        LO6RS_TEST_CHECK(im.append({"none", "!None"}, [&] {
            ++loads;
            return std::make_unique<int>(0);
        }) == 0);
        LO6RS_TEST_CHECK(im.append({"z", "Zebra"}, [] { return std::make_unique<int>(7); }) == 1);
        LO6RS_TEST_CHECK(im.append({"a", "Apple"}, [] { return std::make_unique<int>(8); }) == 2);
        im.seal();
        LO6RS_TEST_THROWS(im.append({"x", "X"}, [] { return std::make_unique<int>(0); }));
        LO6RS_TEST_CHECK(im.ids() == std::vector<std::int32_t>({0, 2, 1}));
        LO6RS_TEST_CHECK(im.findId("a") == 2 && im.findId("Apple", true) == 2);
        {
            ImageRef a;
            LO6RS_TEST_CHECK(a.index() == 0 && im.count(0) == 1 && !im.resident(0) && loads == 0);
            {
                auto b = a;
                LO6RS_TEST_CHECK(im.count(0) == 2);
                auto c = std::move(b);
                LO6RS_TEST_CHECK(im.count(0) == 2);
                auto invalid = b.trySet(-1, [](auto&, int, int) {});
                LO6RS_TEST_CHECK(!invalid.m_bSuccess && invalid.m_error && invalid.m_index == -1);
                LO6RS_TEST_CHECK(*c == 0 && loads == 1);
            }
            LO6RS_TEST_CHECK(im.count(0) == 1 && im.purge() == 0);
        }
        LO6RS_TEST_CHECK(im.count(0) == 0 && im.resident(0) && im.purge() == 1 && !im.resident(0));
        LO6RS_TEST_THROWS(im.release(0));
        LO6RS_TEST_CHECK(im.count(0) == 0);
        im.preload(0);
        LO6RS_TEST_CHECK(im.count(0) == 0 && loads == 2);
        im.purge();
        auto& m = models();
        auto a = m.append({"a", "Alpha"}, [] { return std::make_unique<int>(1); });
        auto b = m.append({"b", "Beta"}, [] { return std::make_unique<int>(2); });
        m.seal();
        LO6RS_TEST_CHECK(m.ids() == std::vector<std::int32_t>({b, a}));
        LO6RS_TEST_THROWS(m.append({"a", "Other"}, [] { return std::make_unique<int>(); }));
        {
            COwner o;
            LO6RS_TEST_CHECK(!o.m_model);
            o.set(a);
            LO6RS_TEST_CHECK(o.m_model.index() == a && m.count(a) == 1 && !m.resident(a) &&
                             o.m_calls == 1);
            o.m_bFail = true;
            auto r = o.change(b);
            LO6RS_TEST_CHECK(!r.m_bSuccess && r.m_index == a && r.m_error && m.count(a) == 1 &&
                             m.count(b) == 0);
            LO6RS_TEST_THROWS(o.set(b));
            o.m_bFail = false;
            {
                ModelRef other(b);
                o.copyFrom(other);
                LO6RS_TEST_CHECK(m.count(b) == 2 && m.count(a) == 0);
            }
            LO6RS_TEST_CHECK(m.count(b) == 1);
            LO6RS_TEST_THROWS(m.erase(b));
            o.set(b);
            LO6RS_TEST_CHECK(o.m_calls == 2);
        }
        m.erase(b);
        LO6RS_TEST_CHECK(!m.validId(b) && m.deleted(b) && m.count(b) == DELETED_REFCOUNT);
        LO6RS_TEST_THROWS(m.retain(b));
        LO6RS_TEST_THROWS(m.release(b));
        LO6RS_TEST_THROWS(m.findId("b"));
        auto c = m.append({"b", "Beta"}, [] { return std::make_unique<int>(3); });
        LO6RS_TEST_CHECK(c == b && m.ids() == std::vector<std::int32_t>({c, a}));
        auto broken = m.append({"bad", "Bad"}, []() -> std::unique_ptr<int> {
            throw std::runtime_error("load error");
        });
        {
            ModelRef r(broken);
            LO6RS_TEST_THROWS(*r);
            LO6RS_TEST_CHECK(m.count(broken) == 1 && !m.resident(broken));
        }
        {
            bool fail_bool = false;
            DynamicResourceList<int, CModelTag, CThrowingOrder> rollback(
                {"rollback", "Rollback"}, {}, CThrowingOrder{&fail_bool});
            auto loader = [] { return std::make_unique<int>(1); };
            auto old = rollback.append({"old", "Old"}, loader);
            auto other = rollback.append({"other", "Other"}, loader);
            rollback.erase(old);
            fail_bool = true;
            LO6RS_TEST_THROWS(rollback.append({"fresh", "Fresh"}, loader));
            LO6RS_TEST_CHECK(rollback.extent() == 2 &&
                             rollback.ids() == std::vector<std::int32_t>{other});
            LO6RS_TEST_THROWS(rollback.findId("fresh"));
            LO6RS_TEST_THROWS(rollback.findCanonicalId("Fresh"));
            LO6RS_TEST_THROWS(rollback.append({"new_alias", "Old"}, loader));
            LO6RS_TEST_CHECK(rollback.deleted(old) && rollback.count(old) == DELETED_REFCOUNT &&
                             rollback.extent() == 2 &&
                             rollback.ids() == std::vector<std::int32_t>{other});
            LO6RS_TEST_THROWS(rollback.findCanonicalId("Old"));
            LO6RS_TEST_THROWS(rollback.findId("new_alias"));
            fail_bool = false;
            LO6RS_TEST_CHECK(rollback.append({"new_alias", "Old"}, loader) == old);
            LO6RS_TEST_CHECK(rollback.ids() == std::vector<std::int32_t>({old, other}));
            LO6RS_TEST_CHECK(rollback.append({"fresh", "Fresh"}, loader) == 2);
            LO6RS_TEST_CHECK(rollback.ids() == std::vector<std::int32_t>({2, old, other}));
        }
        // A borrow retains the slot, not shared ownership of the payload.
        // It is independent of a ResourceIndex that can subsequently change.
        {
            ModelRef source(a);
            auto hold = source.borrow();
            LO6RS_TEST_CHECK(m.count(a) == 2 && *hold == 1);
            LO6RS_TEST_CHECK(source.trySet(c, [](auto&, int, int) {}).m_bSuccess);
            LO6RS_TEST_CHECK(m.count(a) == 1 && m.count(c) == 1);
            LO6RS_TEST_CHECK(m.purge() == 0 && *hold == 1);
            LO6RS_TEST_THROWS(m.erase(a));
            auto moved = std::move(hold);
            LO6RS_TEST_CHECK(!hold && moved && *moved == 1 && m.count(a) == 1);
            LO6RS_TEST_THROWS(hold.get());
        }
        LO6RS_TEST_CHECK(m.count(a) == 0 && m.purge() == 1 && !m.resident(a));
        {
            auto hold = m.borrow(a);
            LO6RS_TEST_CHECK(m.count(a) == 1 && *hold == 1);
            LO6RS_TEST_CHECK(m.purge() == 0);
            static_assert(!std::is_copy_constructible_v<decltype(hold)>);
        }
        LO6RS_TEST_CHECK(m.count(a) == 0 && m.purge() == 1);
        LO6RS_TEST_THROWS(m.borrow(broken));
        LO6RS_TEST_CHECK(m.count(broken) == 0 && !m.resident(broken));
        LO6RS_TEST_THROWS(m.borrow(-1));
        {
            ModelRef empty;
            LO6RS_TEST_THROWS(empty.borrow());
        }
        CMasterResourceList master(m, im);
        LO6RS_TEST_CHECK(master.order()[0] == &im && master.order()[1] == &m);
        auto& cy = cycles();
        cy.append({"zero", "Zero"}, [] {
            auto cycle_ptr = std::make_unique<CCycle>();
            cycle_ptr->m_links.emplace_back(1);
            return cycle_ptr;
        });
        cy.append({"one", "One"}, [] {
            auto cycle_ptr = std::make_unique<CCycle>();
            cycle_ptr->m_links.emplace_back(0);
            return cycle_ptr;
        });
        cy.seal();
        {
            CycleRef root(0);
            cy.preload(0);
            cy.preload(1);
            LO6RS_TEST_CHECK(cy.count(0) == 2 && cy.count(1) == 1 && cy.purge() == 0);
        }
        {
            auto hold = cy.borrow(0);
            LO6RS_TEST_CHECK(cy.count(0) == 2 && cy.purge() == 0);
            LO6RS_TEST_CHECK(hold->m_links.size() == 1);
        }
        LO6RS_TEST_CHECK(cy.count(0) == 1 && cy.count(1) == 1);
        LO6RS_TEST_CHECK(cy.purge() == 2 && cy.count(0) == 0 && cy.count(1) == 0 &&
                         !cy.resident(0) && !cy.resident(1));
        // Matching tags do not make two distinct catalog instances a single list.
        Cycles impostor({"impostor", "Impostor"}, [](const CCycle&, const Cycles::Visit&) {});
        impostor.append({"x", "X"}, [] { return std::make_unique<CCycle>(); });
        auto cross = cy.append({"cross", "Cross"}, [&] {
            impostor.preload(0);
            return std::make_unique<CCycle>();
        });
        LO6RS_TEST_THROWS(cy.preload(cross));
        LO6RS_TEST_CHECK(!cy.resident(cross) && !impostor.resident(0));
        std::cout << "catalogs PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
