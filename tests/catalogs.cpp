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
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                         \
        }                                                                                          \
        CHECK(caught_bool);                                                                             \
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
static_assert(sizeof(ImageRef) == sizeof(std::int32_t));
static_assert(!RvalueBorrowGet<CResourceBorrow<Images>>);
static_assert(!std::is_assignable_v<ImageRef&, int> && !std::is_copy_assignable_v<ImageRef> &&
              !std::is_move_assignable_v<ImageRef>);
static_assert(dependency_allowed<CModelTag, CImageTag> && !dependency_allowed<CImageTag, CModelTag>);
struct COwner {
    ModelRef m_model;
    int m_calls = 0;
    bool m_bFail = false;
    // Compatibility contract: the historical macro still finds its token-pasted hook.
    void on_m_model_changing(const ModelRef& property, int old, int next) {
        CHECK(property.index() == old);
        CHECK(models().count(next) > 0);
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
        CHECK(im.append({"none", "!None"}, [&] {
            ++loads;
            return std::make_unique<int>(0);
        }) == 0);
        CHECK(im.append({"z", "Zebra"}, [] { return std::make_unique<int>(7); }) == 1);
        CHECK(im.append({"a", "Apple"}, [] { return std::make_unique<int>(8); }) == 2);
        im.seal();
        THROWS(im.append({"x", "X"}, [] { return std::make_unique<int>(0); }));
        CHECK(im.ids() == std::vector<std::int32_t>({0, 2, 1}));
        CHECK(im.findId("a") == 2 && im.findId("Apple", true) == 2);
        {
            ImageRef a;
            CHECK(a.index() == 0 && im.count(0) == 1 && !im.resident(0) && loads == 0);
            {
                auto b = a;
                CHECK(im.count(0) == 2);
                auto c = std::move(b);
                CHECK(im.count(0) == 2);
                auto invalid = b.try_set(-1, [](auto&, int, int) {});
                CHECK(!invalid.m_bSuccess && invalid.m_error && invalid.m_index == -1);
                CHECK(*c == 0 && loads == 1);
            }
            CHECK(im.count(0) == 1 && im.purge() == 0);
        }
        CHECK(im.count(0) == 0 && im.resident(0) && im.purge() == 1 && !im.resident(0));
        THROWS(im.release(0));
        CHECK(im.count(0) == 0);
        im.preload(0);
        CHECK(im.count(0) == 0 && loads == 2);
        im.purge();
        auto& m = models();
        auto a = m.append({"a", "Alpha"}, [] { return std::make_unique<int>(1); });
        auto b = m.append({"b", "Beta"}, [] { return std::make_unique<int>(2); });
        m.seal();
        CHECK(m.ids() == std::vector<std::int32_t>({b, a}));
        THROWS(m.append({"a", "Other"}, [] { return std::make_unique<int>(); }));
        {
            COwner o;
            CHECK(!o.m_model);
            o.set(a);
            CHECK(o.m_model.index() == a && m.count(a) == 1 && !m.resident(a) && o.m_calls == 1);
            o.m_bFail = true;
            auto r = o.change(b);
            CHECK(!r.m_bSuccess && r.m_index == a && r.m_error && m.count(a) == 1 && m.count(b) == 0);
            THROWS(o.set(b));
            o.m_bFail = false;
            {
                ModelRef other(b);
                o.copyFrom(other);
                CHECK(m.count(b) == 2 && m.count(a) == 0);
            }
            CHECK(m.count(b) == 1);
            THROWS(m.erase(b));
            o.set(b);
            CHECK(o.m_calls == 2);
        }
        m.erase(b);
        CHECK(!m.validId(b) && m.deleted(b) && m.count(b) == DELETED_REFCOUNT);
        THROWS(m.retain(b));
        THROWS(m.release(b));
        THROWS(m.findId("b"));
        auto c = m.append({"b", "Beta"}, [] { return std::make_unique<int>(3); });
        CHECK(c == b && m.ids() == std::vector<std::int32_t>({c, a}));
        auto broken = m.append({"bad", "Bad"}, []() -> std::unique_ptr<int> {
            throw std::runtime_error("load error");
        });
        {
            ModelRef r(broken);
            THROWS(*r);
            CHECK(m.count(broken) == 1 && !m.resident(broken));
        }
        {
            bool fail_bool = false;
            DynamicResourceList<int, CModelTag, CThrowingOrder> rollback({"rollback", "Rollback"}, {},
                                                                       CThrowingOrder{&fail_bool});
            auto loader = [] { return std::make_unique<int>(1); };
            auto old = rollback.append({"old", "Old"}, loader);
            auto other = rollback.append({"other", "Other"}, loader);
            rollback.erase(old);
            fail_bool = true;
            THROWS(rollback.append({"fresh", "Fresh"}, loader));
            CHECK(rollback.extent() == 2 && rollback.ids() == std::vector<std::int32_t>{other});
            THROWS(rollback.findId("fresh"));
            THROWS(rollback.findCanonicalId("Fresh"));
            THROWS(rollback.append({"new_alias", "Old"}, loader));
            CHECK(rollback.deleted(old) && rollback.count(old) == DELETED_REFCOUNT &&
                  rollback.extent() == 2 && rollback.ids() == std::vector<std::int32_t>{other});
            THROWS(rollback.findCanonicalId("Old"));
            THROWS(rollback.findId("new_alias"));
            fail_bool = false;
            CHECK(rollback.append({"new_alias", "Old"}, loader) == old);
            CHECK(rollback.ids() == std::vector<std::int32_t>({old, other}));
            CHECK(rollback.append({"fresh", "Fresh"}, loader) == 2);
            CHECK(rollback.ids() == std::vector<std::int32_t>({2, old, other}));
        }
        // A borrow retains the slot, not shared ownership of the payload.
        // It is independent of a ResourceIndex that can subsequently change.
        {
            ModelRef source(a);
            auto hold = source.borrow();
            CHECK(m.count(a) == 2 && *hold == 1);
            CHECK(source.try_set(c, [](auto&, int, int) {}).m_bSuccess);
            CHECK(m.count(a) == 1 && m.count(c) == 1);
            CHECK(m.purge() == 0 && *hold == 1);
            THROWS(m.erase(a));
            auto moved = std::move(hold);
            CHECK(!hold && moved && *moved == 1 && m.count(a) == 1);
            THROWS(hold.get());
        }
        CHECK(m.count(a) == 0 && m.purge() == 1 && !m.resident(a));
        {
            auto hold = m.borrow(a);
            CHECK(m.count(a) == 1 && *hold == 1);
            CHECK(m.purge() == 0);
            static_assert(!std::is_copy_constructible_v<decltype(hold)>);
        }
        CHECK(m.count(a) == 0 && m.purge() == 1);
        THROWS(m.borrow(broken));
        CHECK(m.count(broken) == 0 && !m.resident(broken));
        THROWS(m.borrow(-1));
        {
            ModelRef empty;
            THROWS(empty.borrow());
        }
        CMasterResourceList master(m, im);
        CHECK(master.order()[0] == &im && master.order()[1] == &m);
        auto& cy = cycles();
        cy.append({"zero", "Zero"}, [] {
            auto p_ptr = std::make_unique<CCycle>();
            p_ptr->m_links.emplace_back(1);
            return p_ptr;
        });
        cy.append({"one", "One"}, [] {
            auto p_ptr = std::make_unique<CCycle>();
            p_ptr->m_links.emplace_back(0);
            return p_ptr;
        });
        cy.seal();
        {
            CycleRef root(0);
            cy.preload(0);
            cy.preload(1);
            CHECK(cy.count(0) == 2 && cy.count(1) == 1 && cy.purge() == 0);
        }
        {
            auto hold = cy.borrow(0);
            CHECK(cy.count(0) == 2 && cy.purge() == 0);
            CHECK(hold->m_links.size() == 1);
        }
        CHECK(cy.count(0) == 1 && cy.count(1) == 1);
        CHECK(cy.purge() == 2 && cy.count(0) == 0 && cy.count(1) == 0 && !cy.resident(0) &&
              !cy.resident(1));
        // Matching tags do not make two distinct catalog instances a single list.
        Cycles impostor({"impostor", "Impostor"}, [](const CCycle&, const Cycles::Visit&) {});
        impostor.append({"x", "X"}, [] { return std::make_unique<CCycle>(); });
        auto cross = cy.append({"cross", "Cross"}, [&] {
            impostor.preload(0);
            return std::make_unique<CCycle>();
        });
        THROWS(cy.preload(cross));
        CHECK(!cy.resident(cross) && !impostor.resident(0));
        std::cout << "catalogs PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
