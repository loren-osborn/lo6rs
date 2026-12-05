#include "cases.hpp"
#include <lo6rs/catalogs.hpp>
using namespace lo6rs;
using namespace lo6rs::resources;
struct Tag {
    using dependencies = CDependencies<>;
};
using Catalog = DynamicResourceList<int, Tag>;
static Catalog* active = nullptr;
static Catalog& catalog() {
    return *active;
}
using Ref = CResourceIndex<catalog, true>;
using Required = CResourceIndex<catalog>;
struct Fixture {
    int loads = 0;
    Catalog list{{"resources", "Resources"}};
    Fixture() {
        active = &list;
        append("alpha", "Alpha");
        append("beta", "Beta");
    }
    ~Fixture() {
        active = nullptr;
    }
    int append(std::string p, std::string h) {
        return list.append({std::move(p), std::move(h)}, [this] {
            ++loads;
            return std::make_unique<int>(42);
        });
    }
};
CASE(lookup_is_nonloading) {
    Fixture f;
    CHECK(f.list.find_id("alpha") == 0 && f.list.find_id("Beta", true) == 1);
    CHECK(f.list.item_name(0).human == "Alpha" && f.loads == 0 && f.list.count(0) == 0);
}
CASE(duplicate_programmatic_name_does_not_mutate_catalog) {
    Fixture f;
    REJECTS(f.append("alpha", "Different"));
    CHECK(f.list.size() == 2 && f.list.find_id("alpha") == 0 && f.loads == 0);
    REJECTS(f.list.find_id("Different", true));
}
CASE(duplicate_human_name_does_not_mutate_catalog) {
    Fixture f;
    REJECTS(f.append("different", "Alpha"));
    CHECK(f.list.size() == 2 && f.list.find_id("Alpha", true) == 0);
    REJECTS(f.list.find_id("different"));
}
CASE(unknown_name_and_case_sensitivity) {
    Fixture f;
    REJECTS(f.list.find_id("Alpha"));
    REJECTS(f.list.find_id("alpha", true));
    REJECTS(f.list.find_id("absent"));
    CHECK(f.loads == 0);
}
CASE(append_does_not_reorder_existing_indices) {
    Fixture f;
    auto i = f.append("aardvark", "Aardvark");
    CHECK(f.list.find_id("alpha") == 0 && f.list.find_id("beta") == 1 && i != 0 && i != 1);
    CHECK(f.list.ids().front() == i);
}
CASE(empty_loader_rejected_without_entry) {
    Fixture f;
    REJECTS(f.list.append({"bad", "Bad"}, {}));
    CHECK(f.list.size() == 2);
    REJECTS(f.list.find_id("bad"));
}
CASE(nullable_default_retains_nothing) {
    Fixture f;
    Ref r;
    CHECK(!r && f.list.count(0) == 0 && f.loads == 0);
    REJECTS(*r);
}
CASE(required_default_retains_index_zero) {
    Fixture f;
    {
        Required r;
        CHECK(r.index() == 0 && f.list.count(0) == 1 && f.loads == 0);
    }
    CHECK(f.list.count(0) == 0);
}
CASE(required_rejects_null) {
    Fixture f;
    REJECTS(Required(-1));
    CHECK(f.list.count(0) == 0);
}
CASE(negative_and_out_of_range_indices) {
    Fixture f;
    for (int n : {-2, 2, 100000}) {
        REJECTS(Ref(n));
        REJECTS(f.list.preload(n));
    }
    CHECK(f.loads == 0);
}
CASE(copy_and_move_preserve_retention) {
    Fixture f;
    {
        Ref a(1);
        Ref b(a);
        Ref c(std::move(b));
        CHECK(a.index() == 1 && c.index() == 1 && f.list.count(1) == 2 && f.loads == 0);
    }
    CHECK(f.list.count(1) == 0);
}
CASE(retained_but_unloaded_is_not_purged) {
    Fixture f;
    Ref a(0);
    CHECK(f.list.purge() == 0 && !f.list.resident(0) && f.loads == 0);
}
CASE(preload_is_idempotent_without_retention) {
    Fixture f;
    f.list.preload(0);
    f.list.preload(0);
    CHECK(f.loads == 1 && f.list.count(0) == 0 && f.list.resident(0));
}
CASE(release_does_not_unload) {
    Fixture f;
    {
        Ref r(0);
        CHECK(*r == 42);
    }
    CHECK(f.list.resident(0) && f.list.count(0) == 0 && f.loads == 1);
    CHECK(f.list.purge() == 1 && !f.list.resident(0));
}
CASE(reacquire_before_purge_preserves_payload) {
    Fixture f;
    f.list.preload(0);
    {
        Ref r(0);
        CHECK(f.list.purge() == 0 && *r == 42 && f.loads == 1);
    }
    CHECK(f.list.purge() == 1);
}
CASE(purged_resource_reloads_on_dereference) {
    Fixture f;
    f.list.preload(1);
    CHECK(f.list.purge() == 1);
    Ref r(1);
    CHECK(f.loads == 1);
    CHECK(*r == 42 && f.loads == 2);
}
CASE(underflow_rejected_without_count_change) {
    Fixture f;
    REJECTS(f.list.release(0));
    CHECK(f.list.count(0) == 0 && f.loads == 0);
}
CASE(deletion_rejected_while_unloaded_but_retained) {
    Fixture f;
    Ref r(0);
    REJECTS(f.list.erase(0));
    CHECK(f.list.valid_id(0) && f.list.find_id("alpha") == 0 && f.list.count(0) == 1 &&
          f.loads == 0);
}
CASE(deletion_destroys_resident_unreferenced_payload) {
    Fixture f;
    f.list.preload(0);
    f.list.erase(0);
    CHECK(f.list.deleted(0) && !f.list.valid_id(0) && !f.list.resident(0) && f.list.purge() == 0);
}
CASE(deleted_index_never_reassigned) {
    Fixture f;
    f.list.erase(0);
    auto n = f.append("new", "New");
    CHECK(n != 0 && n != 1 && !f.list.valid_id(0));
    REJECTS(Ref(0));
    REJECTS(f.list.find_id("alpha"));
}
CASE(null_loader_result_is_not_published) {
    Fixture f;
    auto i = f.list.append({"bad", "Bad"}, [] { return std::unique_ptr<int>{}; });
    Ref r(i);
    REJECTS(*r);
    CHECK(!f.list.resident(i) && f.list.count(i) == 1);
}
CASE(failed_load_can_be_retried) {
    Fixture f;
    int calls = 0;
    auto i = f.list.append({"retry", "Retry"}, [&] {
        if (++calls == 1)
            throw std::runtime_error("temporary");
        return std::make_unique<int>(7);
    });
    Ref r(i);
    REJECTS(*r);
    CHECK(!f.list.resident(i));
    CHECK(*r == 7 && calls == 2 && f.list.count(i) == 1);
}
CASE(failed_setter_keeps_both_counts) {
    Fixture f;
    Ref r(0);
    auto result = r.try_set(1, [](auto&, int, int) { throw std::runtime_error("veto"); });
    CHECK(!result.success && result.error && r.index() == 0 && f.list.count(0) == 1 &&
          f.list.count(1) == 0 && f.loads == 0);
}
CASE(invalid_setter_does_not_invoke_callback) {
    Fixture f;
    Ref r(0);
    bool called = false;
    auto result = r.try_set(7, [&](auto&, int, int) { called = true; });
    CHECK(!result.success && !called && r.index() == 0 && f.list.count(0) == 1);
}
CASE(same_index_assignment_is_noop) {
    Fixture f;
    Ref r(0);
    bool called = false;
    auto result = r.try_set(0, [&](auto&, int, int) { called = true; });
    CHECK(result.success && !called && f.list.count(0) == 1 && f.loads == 0);
}
CASE(setter_retains_new_before_releasing_old) {
    Fixture f;
    Ref r(0);
    auto result = r.try_set(1, [&](auto& property, int old, int next) {
        CHECK(property.index() == old && old == 0 && next == 1 && f.list.count(0) == 1 &&
              f.list.count(1) == 1);
    });
    CHECK(result.success && r.index() == 1 && f.list.count(0) == 0 && f.list.count(1) == 1 &&
          f.loads == 0);
}
CASE(null_assignment_releases_without_unloading) {
    Fixture f;
    Ref r(0);
    f.list.preload(0);
    auto result = r.try_set(-1, [](auto&, int, int) {});
    CHECK(result.success && !r && f.list.count(0) == 0 && f.list.resident(0));
}
CASE(static_seal_preserves_catalog) {
    StaticResourceList<int, Tag> list({"static", "Static"});
    list.append({"one", "One"}, [] { return std::make_unique<int>(1); });
    list.seal();
    REJECTS(list.append({"two", "Two"}, [] { return std::make_unique<int>(2); }));
    CHECK(list.size() == 1 && list.find_id("one") == 0);
}
CASE(dynamic_append_after_seal) {
    Fixture f;
    f.list.seal();
    auto n = f.append("new", "New");
    CHECK(f.list.find_id("new") == n && f.list.size() == 3 && f.loads == 0);
}
int main(int argc, char** argv) {
    return contracts::run(argc, argv);
}
