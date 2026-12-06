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
LO6RS_TEST_CASE(lookup_is_nonloading, REGISTER_LOOKUP_IS_NONLOADING) {
    CFixture f;
    LO6RS_TEST_CHECK(f.m_list.findId("alpha") == 0 && f.m_list.findId("Beta", true) == 1);
    LO6RS_TEST_CHECK(f.m_list.itemName(0).m_human == "Alpha" && f.m_loads == 0 &&
                     f.m_list.count(0) == 0);
}
LO6RS_TEST_CASE(duplicate_programmatic_name_does_not_mutate_catalog,
                REGISTER_DUPLICATE_PROGRAMMATIC_NAME_DOES_NOT_MUTATE_CATALOG) {
    CFixture f;
    LO6RS_TEST_REJECTS(f.append("alpha", "Different"));
    LO6RS_TEST_CHECK(f.m_list.size() == 2 && f.m_list.findId("alpha") == 0 && f.m_loads == 0);
    LO6RS_TEST_REJECTS(f.m_list.findId("Different", true));
}
LO6RS_TEST_CASE(duplicate_human_name_does_not_mutate_catalog,
                REGISTER_DUPLICATE_HUMAN_NAME_DOES_NOT_MUTATE_CATALOG) {
    CFixture f;
    LO6RS_TEST_REJECTS(f.append("different", "Alpha"));
    LO6RS_TEST_CHECK(f.m_list.size() == 2 && f.m_list.findId("Alpha", true) == 0);
    LO6RS_TEST_REJECTS(f.m_list.findId("different"));
}
LO6RS_TEST_CASE(unknown_name_and_case_sensitivity, REGISTER_UNKNOWN_NAME_AND_CASE_SENSITIVITY) {
    CFixture f;
    LO6RS_TEST_REJECTS(f.m_list.findId("Alpha"));
    LO6RS_TEST_REJECTS(f.m_list.findId("alpha", true));
    LO6RS_TEST_REJECTS(f.m_list.findId("absent"));
    LO6RS_TEST_CHECK(f.m_loads == 0);
}
LO6RS_TEST_CASE(append_does_not_reorder_existing_indices,
                REGISTER_APPEND_DOES_NOT_REORDER_EXISTING_INDICES) {
    CFixture f;
    auto i = f.append("aardvark", "Aardvark");
    LO6RS_TEST_CHECK(f.m_list.findId("alpha") == 0 && f.m_list.findId("beta") == 1 && i != 0 &&
                     i != 1);
    LO6RS_TEST_CHECK(f.m_list.ids().front() == i);
}
LO6RS_TEST_CASE(empty_loader_rejected_without_entry, REGISTER_EMPTY_LOADER_REJECTED_WITHOUT_ENTRY) {
    CFixture f;
    LO6RS_TEST_REJECTS(f.m_list.append({"bad", "Bad"}, {}));
    LO6RS_TEST_CHECK(f.m_list.size() == 2);
    LO6RS_TEST_REJECTS(f.m_list.findId("bad"));
}
LO6RS_TEST_CASE(nullable_default_retains_nothing, REGISTER_NULLABLE_DEFAULT_RETAINS_NOTHING) {
    CFixture f;
    Ref r;
    LO6RS_TEST_CHECK(!r && f.m_list.count(0) == 0 && f.m_loads == 0);
    LO6RS_TEST_REJECTS(*r);
}
LO6RS_TEST_CASE(required_default_retains_index_zero, REGISTER_REQUIRED_DEFAULT_RETAINS_INDEX_ZERO) {
    CFixture f;
    {
        Required r;
        LO6RS_TEST_CHECK(r.index() == 0 && f.m_list.count(0) == 1 && f.m_loads == 0);
    }
    LO6RS_TEST_CHECK(f.m_list.count(0) == 0);
}
LO6RS_TEST_CASE(required_rejects_null, REGISTER_REQUIRED_REJECTS_NULL) {
    CFixture f;
    LO6RS_TEST_REJECTS(Required(-1));
    LO6RS_TEST_CHECK(f.m_list.count(0) == 0);
}
LO6RS_TEST_CASE(negative_and_out_of_range_indices, REGISTER_NEGATIVE_AND_OUT_OF_RANGE_INDICES) {
    CFixture f;
    for (int n : {-2, 2, 100000}) {
        LO6RS_TEST_REJECTS(Ref(n));
        LO6RS_TEST_REJECTS(f.m_list.preload(n));
    }
    LO6RS_TEST_CHECK(f.m_loads == 0);
}
LO6RS_TEST_CASE(copy_and_move_preserve_retention, REGISTER_COPY_AND_MOVE_PRESERVE_RETENTION) {
    CFixture f;
    {
        Ref a(1);
        Ref b(a);
        Ref c(std::move(b));
        LO6RS_TEST_CHECK(a.index() == 1 && c.index() == 1 && f.m_list.count(1) == 2 &&
                         f.m_loads == 0);
    }
    LO6RS_TEST_CHECK(f.m_list.count(1) == 0);
}
LO6RS_TEST_CASE(retained_but_unloaded_is_not_purged, REGISTER_RETAINED_BUT_UNLOADED_IS_NOT_PURGED) {
    CFixture f;
    Ref a(0);
    LO6RS_TEST_CHECK(f.m_list.purge() == 0 && !f.m_list.resident(0) && f.m_loads == 0);
}
LO6RS_TEST_CASE(preload_is_idempotent_without_retention,
                REGISTER_PRELOAD_IS_IDEMPOTENT_WITHOUT_RETENTION) {
    CFixture f;
    f.m_list.preload(0);
    f.m_list.preload(0);
    LO6RS_TEST_CHECK(f.m_loads == 1 && f.m_list.count(0) == 0 && f.m_list.resident(0));
}
LO6RS_TEST_CASE(release_does_not_unload, REGISTER_RELEASE_DOES_NOT_UNLOAD) {
    CFixture f;
    {
        Ref r(0);
        LO6RS_TEST_CHECK(*r == 42);
    }
    LO6RS_TEST_CHECK(f.m_list.resident(0) && f.m_list.count(0) == 0 && f.m_loads == 1);
    LO6RS_TEST_CHECK(f.m_list.purge() == 1 && !f.m_list.resident(0));
}
LO6RS_TEST_CASE(reacquire_before_purge_preserves_payload,
                REGISTER_REACQUIRE_BEFORE_PURGE_PRESERVES_PAYLOAD) {
    CFixture f;
    f.m_list.preload(0);
    {
        Ref r(0);
        LO6RS_TEST_CHECK(f.m_list.purge() == 0 && *r == 42 && f.m_loads == 1);
    }
    LO6RS_TEST_CHECK(f.m_list.purge() == 1);
}
LO6RS_TEST_CASE(purged_resource_reloads_on_dereference,
                REGISTER_PURGED_RESOURCE_RELOADS_ON_DEREFERENCE) {
    CFixture f;
    f.m_list.preload(1);
    LO6RS_TEST_CHECK(f.m_list.purge() == 1);
    Ref r(1);
    LO6RS_TEST_CHECK(f.m_loads == 1);
    LO6RS_TEST_CHECK(*r == 42 && f.m_loads == 2);
}
LO6RS_TEST_CASE(underflow_rejected_without_count_change,
                REGISTER_UNDERFLOW_REJECTED_WITHOUT_COUNT_CHANGE) {
    CFixture f;
    LO6RS_TEST_REJECTS(f.m_list.release(0));
    LO6RS_TEST_CHECK(f.m_list.count(0) == 0 && f.m_loads == 0);
}
LO6RS_TEST_CASE(deletion_rejected_while_unloaded_but_retained,
                REGISTER_DELETION_REJECTED_WHILE_UNLOADED_BUT_RETAINED) {
    CFixture f;
    Ref r(0);
    LO6RS_TEST_REJECTS(f.m_list.erase(0));
    LO6RS_TEST_CHECK(f.m_list.validId(0) && f.m_list.findId("alpha") == 0 &&
                     f.m_list.count(0) == 1 && f.m_loads == 0);
}
LO6RS_TEST_CASE(deletion_destroys_resident_unreferenced_payload,
                REGISTER_DELETION_DESTROYS_RESIDENT_UNREFERENCED_PAYLOAD) {
    CFixture f;
    f.m_list.preload(0);
    f.m_list.erase(0);
    LO6RS_TEST_CHECK(f.m_list.deleted(0) && !f.m_list.validId(0) && !f.m_list.resident(0) &&
                     f.m_list.purge() == 0);
}
LO6RS_TEST_CASE(deleted_index_never_reassigned, REGISTER_DELETED_INDEX_NEVER_REASSIGNED) {
    CFixture f;
    f.m_list.erase(0);
    auto n = f.append("new", "New");
    LO6RS_TEST_CHECK(n != 0 && n != 1 && !f.m_list.validId(0));
    LO6RS_TEST_REJECTS(Ref(0));
    LO6RS_TEST_REJECTS(f.m_list.findId("alpha"));
}
LO6RS_TEST_CASE(null_loader_result_is_not_published, REGISTER_NULL_LOADER_RESULT_IS_NOT_PUBLISHED) {
    CFixture f;
    auto i = f.m_list.append({"bad", "Bad"}, [] { return std::unique_ptr<int>{}; });
    Ref r(i);
    LO6RS_TEST_REJECTS(*r);
    LO6RS_TEST_CHECK(!f.m_list.resident(i) && f.m_list.count(i) == 1);
}
LO6RS_TEST_CASE(failed_load_can_be_retried, REGISTER_FAILED_LOAD_CAN_BE_RETRIED) {
    CFixture f;
    int calls = 0;
    auto i = f.m_list.append({"retry", "Retry"}, [&] {
        if (++calls == 1)
            throw std::runtime_error("temporary");
        return std::make_unique<int>(7);
    });
    Ref r(i);
    LO6RS_TEST_REJECTS(*r);
    LO6RS_TEST_CHECK(!f.m_list.resident(i));
    LO6RS_TEST_CHECK(*r == 7 && calls == 2 && f.m_list.count(i) == 1);
}
LO6RS_TEST_CASE(failed_setter_keeps_both_counts, REGISTER_FAILED_SETTER_KEEPS_BOTH_COUNTS) {
    CFixture f;
    Ref r(0);
    auto result = r.trySet(1, [](auto&, int, int) { throw std::runtime_error("veto"); });
    LO6RS_TEST_CHECK(!result.m_bSuccess && result.m_error && r.index() == 0 &&
                     f.m_list.count(0) == 1 && f.m_list.count(1) == 0 && f.m_loads == 0);
}
LO6RS_TEST_CASE(invalid_setter_does_not_invoke_callback,
                REGISTER_INVALID_SETTER_DOES_NOT_INVOKE_CALLBACK) {
    CFixture f;
    Ref r(0);
    bool called_bool = false;
    auto result = r.trySet(7, [&](auto&, int, int) { called_bool = true; });
    LO6RS_TEST_CHECK(!result.m_bSuccess && !called_bool && r.index() == 0 &&
                     f.m_list.count(0) == 1);
}
LO6RS_TEST_CASE(same_index_assignment_is_noop, REGISTER_SAME_INDEX_ASSIGNMENT_IS_NOOP) {
    CFixture f;
    Ref r(0);
    bool called_bool = false;
    auto result = r.trySet(0, [&](auto&, int, int) { called_bool = true; });
    LO6RS_TEST_CHECK(result.m_bSuccess && !called_bool && f.m_list.count(0) == 1 && f.m_loads == 0);
}
LO6RS_TEST_CASE(setter_retains_new_before_releasing_old,
                REGISTER_SETTER_RETAINS_NEW_BEFORE_RELEASING_OLD) {
    CFixture f;
    Ref r(0);
    auto result = r.trySet(1, [&](auto& property, int old, int next) {
        LO6RS_TEST_CHECK(property.index() == old && old == 0 && next == 1 &&
                         f.m_list.count(0) == 1 && f.m_list.count(1) == 1);
    });
    LO6RS_TEST_CHECK(result.m_bSuccess && r.index() == 1 && f.m_list.count(0) == 0 &&
                     f.m_list.count(1) == 1 && f.m_loads == 0);
}
LO6RS_TEST_CASE(null_assignment_releases_without_unloading,
                REGISTER_NULL_ASSIGNMENT_RELEASES_WITHOUT_UNLOADING) {
    CFixture f;
    Ref r(0);
    f.m_list.preload(0);
    auto result = r.trySet(-1, [](auto&, int, int) {});
    LO6RS_TEST_CHECK(result.m_bSuccess && !r && f.m_list.count(0) == 0 && f.m_list.resident(0));
}
LO6RS_TEST_CASE(static_seal_preserves_catalog, REGISTER_STATIC_SEAL_PRESERVES_CATALOG) {
    StaticResourceList<int, CTag> list({"static", "Static"});
    list.append({"one", "One"}, [] { return std::make_unique<int>(1); });
    list.seal();
    LO6RS_TEST_REJECTS(list.append({"two", "Two"}, [] { return std::make_unique<int>(2); }));
    LO6RS_TEST_CHECK(list.size() == 1 && list.findId("one") == 0);
}
LO6RS_TEST_CASE(dynamic_append_after_seal, REGISTER_DYNAMIC_APPEND_AFTER_SEAL) {
    CFixture f;
    f.m_list.seal();
    auto n = f.append("new", "New");
    LO6RS_TEST_CHECK(f.m_list.findId("new") == n && f.m_list.size() == 3 && f.m_loads == 0);
}
int main(int argc, char** argv_ptr) {
    return contracts::run(argc, argv_ptr);
}
