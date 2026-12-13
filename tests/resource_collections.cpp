#include <lo6rs/lo6rs.hpp>
#include <iostream>

namespace lo6rs_test_resource_collections {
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
using Catalog = StaticResourceList<int, CTag>;
Catalog& catalog() {
    static Catalog c({"catalog", "Catalog"});
    return c;
}
using Ref = CResourceIndex<catalog, true>;
using NestedRefs = std::map<std::string, std::vector<Ref>>;
using NamedRefs = std::unordered_map<std::string, Ref>;
using PmrNamedRefs = std::pmr::unordered_map<int, Ref>;
static_assert(std::is_copy_constructible_v<Ref> && !std::is_copy_assignable_v<Ref> &&
              !std::is_move_assignable_v<Ref>);
// The standard container assignment declarations can appear viable even
// though their implementation requires an unavailable element assignment.
static_assert(!lo6rs::detail::CSafeCopyAssignment<NestedRefs>::value);
static_assert(!lo6rs::detail::CSafeCopyAssignment<NamedRefs>::value);
static_assert(!lo6rs::detail::CSafeCopyAssignment<PmrNamedRefs>::value);
static_assert(!lo6rs::detail::CSafeCopyAssignment<std::optional<NestedRefs>>::value);
static_assert(lo6rs::detail::CSafeCopyAssignment<std::map<int, int>>::value);

class CFailingResource final : public std::pmr::memory_resource {
public:
    bool m_bFail = false;

private:
    void* do_allocate(std::size_t size, std::size_t alignment) override {
        if (m_bFail)
            throw std::bad_alloc();
        return std::pmr::new_delete_resource()->allocate(size, alignment);
    }
    void do_deallocate(void* allocation_ptr, std::size_t size, std::size_t alignment) override {
        std::pmr::new_delete_resource()->deallocate(allocation_ptr, size, alignment);
    }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

static void associative_replacement() {
    auto& c = catalog();
    {
        NestedRefs source, target;
        source["source"].emplace_back(0);
        target["old"].emplace_back(1);
        auto type_ptr = value_type<NestedRefs>();
        auto snapshot = type_ptr->copyValue(&source);
        type_ptr->restoreValue(&target, snapshot);
        LO6RS_TEST_CHECK(target.size() == 1 && target.at("source").front().index() == 0);
        LO6RS_TEST_CHECK(c.count(0) == 3 && c.count(1) == 0);
        auto self = type_ptr->copyValue(&target);
        type_ptr->assignValue(&target, self);
        LO6RS_TEST_CHECK(c.count(0) == 4 && c.count(1) == 0);
    }
    LO6RS_TEST_CHECK(c.count(0) == 0 && c.count(1) == 0);
    {
        NamedRefs source, target;
        source.emplace("new", Ref(0));
        target.emplace("old", Ref(1));
        auto type_ptr =
            unordered_map_type<std::string, Ref>(string_type(), resource_index_type<Ref>());
        auto snapshot = type_ptr->copyValue(&source);
        type_ptr->assignValue(&target, snapshot);
        LO6RS_TEST_CHECK(target.size() == 1 && target.at("new").index() == 0);
        LO6RS_TEST_CHECK(c.count(0) == 3 && c.count(1) == 0);
        // Exercise the instantiated base path as well as the descriptor override.
        const auto& native = dynamic_cast<const CNativeTypeBase<NamedRefs>&>(*type_ptr);
        native.CNativeTypeBase<NamedRefs>::restoreValue(&target, snapshot);
        LO6RS_TEST_CHECK(c.count(0) == 3 && c.count(1) == 0);
    }
    LO6RS_TEST_CHECK(c.count(0) == 0 && c.count(1) == 0);
    {
        std::pmr::monotonic_buffer_resource first;
        CFailingResource second;
        PmrNamedRefs source(&first), target(&second);
        source.emplace(7, Ref(0));
        target.emplace(8, Ref(1));
        auto type_ptr = value_type<PmrNamedRefs>();
        auto snapshot = type_ptr->copyValue(&source);
        type_ptr->restoreValue(&target, snapshot);
        LO6RS_TEST_CHECK(target.get_allocator().resource() == &second && target.at(7).index() == 0);
        LO6RS_TEST_CHECK(c.count(0) == 3 && c.count(1) == 0);
        for (auto f_ptr : serialization::formats()) {
            std::stringstream bytes;
            type_ptr->write(bytes, &source, *f_ptr, {});
            type_ptr->read(bytes, &target, *f_ptr, {});
            LO6RS_TEST_CHECK(target.get_allocator().resource() == &second &&
                             target.at(7).index() == 0);
            LO6RS_TEST_CHECK(c.count(0) == 3 && c.count(1) == 0);
        }
        LO6RS_TEST_THROWS(type_ptr->restoreValue(&target, memory::any(42)));
        LO6RS_TEST_CHECK(target.at(7).index() == 0 && c.count(0) == 3);
        target.clear();
        target.emplace(8, Ref(1));
        second.m_bFail = true;
        bool rejected_bool = false;
        try {
            type_ptr->restoreValue(&target, snapshot);
        } catch (const std::bad_alloc&) {
            rejected_bool = true;
        }
        LO6RS_TEST_CHECK(rejected_bool && target.size() == 1 && target.at(8).index() == 1);
        LO6RS_TEST_CHECK(c.count(0) == 2 && c.count(1) == 1);
        std::stringstream bytes;
        type_ptr->write(bytes, &source, serialization::format<serialization::CBinary>(), {});
        rejected_bool = false;
        try {
            type_ptr->read(bytes, &target, serialization::format<serialization::CBinary>(), {});
        } catch (const std::bad_alloc&) {
            rejected_bool = true;
        }
        LO6RS_TEST_CHECK(rejected_bool && target.size() == 1 && target.at(8).index() == 1);
        LO6RS_TEST_CHECK(c.count(0) == 2 && c.count(1) == 1);
        second.m_bFail = false;
        type_ptr->restoreValue(&target, snapshot);
        LO6RS_TEST_CHECK(target.at(7).index() == 0 && c.count(0) == 3 && c.count(1) == 0);
    }
    LO6RS_TEST_CHECK(c.count(0) == 0 && c.count(1) == 0);
}

struct CTestObject : CObject {
    std::vector<Ref> m_refs;
    std::array<Ref, 2> m_pair;
    std::optional<Ref> m_maybe;
    LO6RS_DECLARE_CLASS(CTestObject, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CTestObject, "Object", "Object With Resources")
LO6RS_PROPERTY_NAMED(m_refs, "refs", "References", sequence_type<Ref>(resource_index_type<Ref>()));
LO6RS_PROPERTY_NAMED(m_pair, "pair", "Pair", array_type<Ref, 2>(resource_index_type<Ref>()));
LO6RS_PROPERTY_NAMED(m_maybe, "maybe", "Maybe", optional_type<Ref>(resource_index_type<Ref>()));
LO6RS_END_CLASS()
int run() {
    try {
        int loads = 0;
        auto& c = catalog();
        c.append({"a", "A"}, [&] {
            ++loads;
            return std::make_unique<int>(1);
        });
        c.append({"b", "B"}, [&] {
            ++loads;
            return std::make_unique<int>(2);
        });
        c.seal();
        associative_replacement();
        LO6RS_TEST_CHECK(loads == 0);
        {
            CTestObject a;
            a.m_refs.emplace_back(0);
            a.m_refs.emplace_back(1);
            a.m_pair[0].trySet(0, [](auto&, int, int) {});
            a.m_maybe.emplace(1);
            LO6RS_TEST_CHECK(c.count(0) == 2 && c.count(1) == 2 && loads == 0);
            for (auto f_ptr : serialization::formats()) {
                std::stringstream stream;
                serialization::write_object(stream, a, *f_ptr);
                CTestObject b;
                serialization::read_object(stream, b, *f_ptr);
                LO6RS_TEST_CHECK(b.m_refs[0].index() == 0 && b.m_refs[1].index() == 1 &&
                                 b.m_pair[0].index() == 0 && b.m_maybe->index() == 1);
                LO6RS_TEST_CHECK(c.count(0) == 4 && c.count(1) == 4 && loads == 0);
            }
            {
                editor::CSession s;
                s.select(a);
                s.editText("refs", R"(["B";"B";])");
                LO6RS_TEST_CHECK(a.m_refs[0].index() == 1 && a.m_refs[1].index() == 1);
                LO6RS_TEST_CHECK(s.undo() && a.m_refs[0].index() == 0);
                s.editText("pair", R"(["B";"A";])");
                LO6RS_TEST_CHECK(a.m_pair[0].index() == 1 && a.m_pair[1].index() == 0);
                LO6RS_TEST_CHECK(s.undo() && !a.m_pair[1]);
                s.editText("maybe", "[]");
                LO6RS_TEST_CHECK(!a.m_maybe);
                LO6RS_TEST_CHECK(s.undo() && a.m_maybe->index() == 1);
                LO6RS_TEST_THROWS(s.editText("refs", R"(["missing";])"));
                LO6RS_TEST_CHECK(a.m_refs[0].index() == 0);
            }
            LO6RS_TEST_CHECK(c.count(0) == 2 && c.count(1) == 2 && loads == 0);
        }
        LO6RS_TEST_CHECK(c.count(0) == 0 && c.count(1) == 0 && loads == 0);
        std::cout << "resource collections PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_resource_collections

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_resource_collections::run();
}
#endif
