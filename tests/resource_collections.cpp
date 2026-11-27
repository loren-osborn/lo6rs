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
using Ref = ResourceIndex<catalog, true>;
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
                s.edit_text("refs", R"([2;"B";"B";])");
                CHECK(a.refs[0].index() == 1 && a.refs[1].index() == 1);
                CHECK(s.undo() && a.refs[0].index() == 0);
                s.edit_text("pair", R"([2;"B";"A";])");
                CHECK(a.pair[0].index() == 1 && a.pair[1].index() == 0);
                CHECK(s.undo() && !a.pair[1]);
                s.edit_text("maybe", "[0;]");
                CHECK(!a.maybe);
                CHECK(s.undo() && a.maybe->index() == 1);
                THROWS(s.edit_text("refs", R"([1;"missing";])"));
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
