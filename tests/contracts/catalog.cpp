#include "cases.hpp"
#include <lo6rs/catalogs.hpp>
using namespace lo6rs;
using namespace lo6rs::resources;
struct CTag {
    using Dependencies = CDependencies<>;
};
using Catalog = DynamicResourceList<int, CTag>;
static Catalog* g_pActive = nullptr;
static Catalog& catalog() {
    return *g_pActive;
}
using Ref = CResourceIndex<catalog, true>;
using Required = CResourceIndex<catalog>;
struct CFixture {
    int m_loads = 0;
    Catalog m_list{{"resources", "Resources"}};
    CFixture() {
        g_pActive = &m_list;
        append("alpha", "Alpha");
        append("beta", "Beta");
    }
    ~CFixture() {
        g_pActive = nullptr;
    }
    int append(std::string p, std::string h) {
        return m_list.append({std::move(p), std::move(h)}, [this] {
            ++m_loads;
            return std::make_unique<int>(42);
        });
    }
};
CASE(lookup_is_nonloading) {
    CFixture f;
    CHECK(f.m_list.findId("alpha") == 0 && f.m_list.findId("Beta", true) == 1);
    CHECK(f.m_list.itemName(0).m_human == "Alpha" && f.m_loads == 0 && f.m_list.count(0) == 0);
}
CASE(duplicate_programmatic_name_does_not_mutate_catalog) {
    CFixture f;
    REJECTS(f.append("alpha", "Different"));
    CHECK(f.m_list.size() == 2 && f.m_list.findId("alpha") == 0 && f.m_loads == 0);
    REJECTS(f.m_list.findId("Different", true));
}
CASE(duplicate_human_name_does_not_mutate_catalog) {
    CFixture f;
    REJECTS(f.append("different", "Alpha"));
    CHECK(f.m_list.size() == 2 && f.m_list.findId("Alpha", true) == 0);
    REJECTS(f.m_list.findId("different"));
}
CASE(unknown_name_and_case_sensitivity) {
    CFixture f;
    REJECTS(f.m_list.findId("Alpha"));
    REJECTS(f.m_list.findId("alpha", true));
    REJECTS(f.m_list.findId("absent"));
    CHECK(f.m_loads == 0);
}
CASE(append_does_not_reorder_existing_indices) {
    CFixture f;
    auto i = f.append("aardvark", "Aardvark");
    CHECK(f.m_list.findId("alpha") == 0 && f.m_list.findId("beta") == 1 && i != 0 && i != 1);
    CHECK(f.m_list.ids().front() == i);
}
CASE(empty_loader_rejected_without_entry) {
    CFixture f;
    REJECTS(f.m_list.append({"bad", "Bad"}, {}));
    CHECK(f.m_list.size() == 2);
    REJECTS(f.m_list.findId("bad"));
}
CASE(nullable_default_retains_nothing) {
    CFixture f;
    Ref r;
    CHECK(!r && f.m_list.count(0) == 0 && f.m_loads == 0);
    REJECTS(*r);
}
CASE(required_default_retains_index_zero) {
    CFixture f;
    {
        Required r;
        CHECK(r.index() == 0 && f.m_list.count(0) == 1 && f.m_loads == 0);
    }
    CHECK(f.m_list.count(0) == 0);
}
CASE(required_rejects_null) {
    CFixture f;
    REJECTS(Required(-1));
    CHECK(f.m_list.count(0) == 0);
}
CASE(negative_and_out_of_range_indices) {
    CFixture f;
    for (int n : {-2, 2, 100000}) {
        REJECTS(Ref(n));
        REJECTS(f.m_list.preload(n));
    }
    CHECK(f.m_loads == 0);
}
CASE(copy_and_move_preserve_retention) {
    CFixture f;
    {
        Ref a(1);
        Ref b(a);
        Ref c(std::move(b));
        CHECK(a.index() == 1 && c.index() == 1 && f.m_list.count(1) == 2 && f.m_loads == 0);
    }
    CHECK(f.m_list.count(1) == 0);
}
CASE(retained_but_unloaded_is_not_purged) {
    CFixture f;
    Ref a(0);
    CHECK(f.m_list.purge() == 0 && !f.m_list.resident(0) && f.m_loads == 0);
}
CASE(preload_is_idempotent_without_retention) {
    CFixture f;
    f.m_list.preload(0);
    f.m_list.preload(0);
    CHECK(f.m_loads == 1 && f.m_list.count(0) == 0 && f.m_list.resident(0));
}
CASE(release_does_not_unload) {
    CFixture f;
    {
        Ref r(0);
        CHECK(*r == 42);
    }
    CHECK(f.m_list.resident(0) && f.m_list.count(0) == 0 && f.m_loads == 1);
    CHECK(f.m_list.purge() == 1 && !f.m_list.resident(0));
}
CASE(reacquire_before_purge_preserves_payload) {
    CFixture f;
    f.m_list.preload(0);
    {
        Ref r(0);
        CHECK(f.m_list.purge() == 0 && *r == 42 && f.m_loads == 1);
    }
    CHECK(f.m_list.purge() == 1);
}
CASE(purged_resource_reloads_on_dereference) {
    CFixture f;
    f.m_list.preload(1);
    CHECK(f.m_list.purge() == 1);
    Ref r(1);
    CHECK(f.m_loads == 1);
    CHECK(*r == 42 && f.m_loads == 2);
}
CASE(underflow_rejected_without_count_change) {
    CFixture f;
    REJECTS(f.m_list.release(0));
    CHECK(f.m_list.count(0) == 0 && f.m_loads == 0);
}
CASE(deletion_rejected_while_unloaded_but_retained) {
    CFixture f;
    Ref r(0);
    REJECTS(f.m_list.erase(0));
    CHECK(f.m_list.validId(0) && f.m_list.findId("alpha") == 0 && f.m_list.count(0) == 1 &&
          f.m_loads == 0);
}
CASE(deletion_destroys_resident_unreferenced_payload) {
    CFixture f;
    f.m_list.preload(0);
    f.m_list.erase(0);
    CHECK(f.m_list.deleted(0) && !f.m_list.validId(0) && !f.m_list.resident(0) && f.m_list.purge() == 0);
}
CASE(deleted_index_never_reassigned) {
    CFixture f;
    f.m_list.erase(0);
    auto n = f.append("new", "New");
    CHECK(n != 0 && n != 1 && !f.m_list.validId(0));
    REJECTS(Ref(0));
    REJECTS(f.m_list.findId("alpha"));
}
CASE(null_loader_result_is_not_published) {
    CFixture f;
    auto i = f.m_list.append({"bad", "Bad"}, [] { return std::unique_ptr<int>{}; });
    Ref r(i);
    REJECTS(*r);
    CHECK(!f.m_list.resident(i) && f.m_list.count(i) == 1);
}
CASE(failed_load_can_be_retried) {
    CFixture f;
    int calls = 0;
    auto i = f.m_list.append({"retry", "Retry"}, [&] {
        if (++calls == 1)
            throw std::runtime_error("temporary");
        return std::make_unique<int>(7);
    });
    Ref r(i);
    REJECTS(*r);
    CHECK(!f.m_list.resident(i));
    CHECK(*r == 7 && calls == 2 && f.m_list.count(i) == 1);
}
CASE(failed_setter_keeps_both_counts) {
    CFixture f;
    Ref r(0);
    auto result = r.trySet(1, [](auto&, int, int) { throw std::runtime_error("veto"); });
    CHECK(!result.m_bSuccess && result.m_error && r.index() == 0 && f.m_list.count(0) == 1 &&
          f.m_list.count(1) == 0 && f.m_loads == 0);
}
CASE(invalid_setter_does_not_invoke_callback) {
    CFixture f;
    Ref r(0);
    bool called_bool = false;
    auto result = r.trySet(7, [&](auto&, int, int) { called_bool = true; });
    CHECK(!result.m_bSuccess && !called_bool && r.index() == 0 && f.m_list.count(0) == 1);
}
CASE(same_index_assignment_is_noop) {
    CFixture f;
    Ref r(0);
    bool called_bool = false;
    auto result = r.trySet(0, [&](auto&, int, int) { called_bool = true; });
    CHECK(result.m_bSuccess && !called_bool && f.m_list.count(0) == 1 && f.m_loads == 0);
}
CASE(setter_retains_new_before_releasing_old) {
    CFixture f;
    Ref r(0);
    auto result = r.trySet(1, [&](auto& property, int old, int next) {
        CHECK(property.index() == old && old == 0 && next == 1 && f.m_list.count(0) == 1 &&
              f.m_list.count(1) == 1);
    });
    CHECK(result.m_bSuccess && r.index() == 1 && f.m_list.count(0) == 0 && f.m_list.count(1) == 1 &&
          f.m_loads == 0);
}
CASE(null_assignment_releases_without_unloading) {
    CFixture f;
    Ref r(0);
    f.m_list.preload(0);
    auto result = r.trySet(-1, [](auto&, int, int) {});
    CHECK(result.m_bSuccess && !r && f.m_list.count(0) == 0 && f.m_list.resident(0));
}
CASE(static_seal_preserves_catalog) {
    StaticResourceList<int, CTag> list({"static", "Static"});
    list.append({"one", "One"}, [] { return std::make_unique<int>(1); });
    list.seal();
    REJECTS(list.append({"two", "Two"}, [] { return std::make_unique<int>(2); }));
    CHECK(list.size() == 1 && list.findId("one") == 0);
}
CASE(dynamic_append_after_seal) {
    CFixture f;
    f.m_list.seal();
    auto n = f.append("new", "New");
    CHECK(f.m_list.findId("new") == n && f.m_list.size() == 3 && f.m_loads == 0);
}
int main(int argc, char** argv_ptr) {
    return contracts::run(argc, argv_ptr);
}
