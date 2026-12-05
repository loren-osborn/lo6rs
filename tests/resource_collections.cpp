#include <lo6rs/lo6rs.hpp>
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
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct Tag {
    using dependencies = Dependencies<>;
};
using Catalog = StaticResourceList<int, Tag>;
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

class FailingResource final : public std::pmr::memory_resource {
public:
    bool fail = false;

private:
    void* do_allocate(std::size_t size, std::size_t alignment) override {
        if (fail)
            throw std::bad_alloc();
        return std::pmr::new_delete_resource()->allocate(size, alignment);
    }
    void do_deallocate(void* p, std::size_t size, std::size_t alignment) override {
        std::pmr::new_delete_resource()->deallocate(p, size, alignment);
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
        auto type = value_type<NestedRefs>();
        auto snapshot = type->copy_value(&source);
        type->restore_value(&target, snapshot);
        CHECK(target.size() == 1 && target.at("source").front().index() == 0);
        CHECK(c.count(0) == 3 && c.count(1) == 0);
        auto self = type->copy_value(&target);
        type->assign_value(&target, self);
        CHECK(c.count(0) == 4 && c.count(1) == 0);
    }
    CHECK(c.count(0) == 0 && c.count(1) == 0);
    {
        NamedRefs source, target;
        source.emplace("new", Ref(0));
        target.emplace("old", Ref(1));
        auto type = unordered_map_type<std::string, Ref>(string_type(), resource_index_type<Ref>());
        auto snapshot = type->copy_value(&source);
        type->assign_value(&target, snapshot);
        CHECK(target.size() == 1 && target.at("new").index() == 0);
        CHECK(c.count(0) == 3 && c.count(1) == 0);
        // Exercise the instantiated base path as well as the descriptor override.
        const auto& native = dynamic_cast<const CNativeType<NamedRefs>&>(*type);
        native.CNativeType<NamedRefs>::restore_value(&target, snapshot);
        CHECK(c.count(0) == 3 && c.count(1) == 0);
    }
    CHECK(c.count(0) == 0 && c.count(1) == 0);
    {
        std::pmr::monotonic_buffer_resource first;
        FailingResource second;
        PmrNamedRefs source(&first), target(&second);
        source.emplace(7, Ref(0));
        target.emplace(8, Ref(1));
        auto type = value_type<PmrNamedRefs>();
        auto snapshot = type->copy_value(&source);
        type->restore_value(&target, snapshot);
        CHECK(target.get_allocator().resource() == &second && target.at(7).index() == 0);
        CHECK(c.count(0) == 3 && c.count(1) == 0);
        for (auto f : serialization::formats()) {
            std::stringstream bytes;
            type->write(bytes, &source, *f, {});
            type->read(bytes, &target, *f, {});
            CHECK(target.get_allocator().resource() == &second && target.at(7).index() == 0);
            CHECK(c.count(0) == 3 && c.count(1) == 0);
        }
        THROWS(type->restore_value(&target, memory::any(42)));
        CHECK(target.at(7).index() == 0 && c.count(0) == 3);
        target.clear();
        target.emplace(8, Ref(1));
        second.fail = true;
        bool rejected = false;
        try {
            type->restore_value(&target, snapshot);
        } catch (const std::bad_alloc&) {
            rejected = true;
        }
        CHECK(rejected && target.size() == 1 && target.at(8).index() == 1);
        CHECK(c.count(0) == 2 && c.count(1) == 1);
        std::stringstream bytes;
        type->write(bytes, &source, serialization::format<serialization::Binary>(), {});
        rejected = false;
        try {
            type->read(bytes, &target, serialization::format<serialization::Binary>(), {});
        } catch (const std::bad_alloc&) {
            rejected = true;
        }
        CHECK(rejected && target.size() == 1 && target.at(8).index() == 1);
        CHECK(c.count(0) == 2 && c.count(1) == 1);
        second.fail = false;
        type->restore_value(&target, snapshot);
        CHECK(target.at(7).index() == 0 && c.count(0) == 3 && c.count(1) == 0);
    }
    CHECK(c.count(0) == 0 && c.count(1) == 0);
}

struct Object : CObject {
    std::vector<Ref> refs;
    std::array<Ref, 2> pair;
    std::optional<Ref> maybe;
    LO6RS_DECLARE_CLASS(Object, CObject);
};
LO6RS_BEGIN_CLASS(Object, "Object With Resources")
LO6RS_PROPERTY(refs, "References", sequence_type<Ref>(resource_index_type<Ref>()));
LO6RS_PROPERTY(pair, "Pair", array_type<Ref, 2>(resource_index_type<Ref>()));
LO6RS_PROPERTY(maybe, "Maybe", optional_type<Ref>(resource_index_type<Ref>()));
LO6RS_END_CLASS()
int main() {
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
        CHECK(loads == 0);
        {
            Object a;
            a.refs.emplace_back(0);
            a.refs.emplace_back(1);
            a.pair[0].try_set(0, [](auto&, int, int) {});
            a.maybe.emplace(1);
            CHECK(c.count(0) == 2 && c.count(1) == 2 && loads == 0);
            for (auto f : serialization::formats()) {
                std::stringstream stream;
                serialization::write_object(stream, a, *f);
                Object b;
                serialization::read_object(stream, b, *f);
                CHECK(b.refs[0].index() == 0 && b.refs[1].index() == 1 && b.pair[0].index() == 0 &&
                      b.maybe->index() == 1);
                CHECK(c.count(0) == 4 && c.count(1) == 4 && loads == 0);
            }
            {
                editor::Session s;
                s.select(a);
                s.edit_text("refs", R"(["B";"B";])");
                CHECK(a.refs[0].index() == 1 && a.refs[1].index() == 1);
                CHECK(s.undo() && a.refs[0].index() == 0);
                s.edit_text("pair", R"(["B";"A";])");
                CHECK(a.pair[0].index() == 1 && a.pair[1].index() == 0);
                CHECK(s.undo() && !a.pair[1]);
                s.edit_text("maybe", "[]");
                CHECK(!a.maybe);
                CHECK(s.undo() && a.maybe->index() == 1);
                THROWS(s.edit_text("refs", R"(["missing";])"));
                CHECK(a.refs[0].index() == 0);
            }
            CHECK(c.count(0) == 2 && c.count(1) == 2 && loads == 0);
        }
        CHECK(c.count(0) == 0 && c.count(1) == 0 && loads == 0);
        std::cout << "resource collections PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
