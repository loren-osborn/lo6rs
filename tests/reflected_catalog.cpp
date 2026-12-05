#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::resources;
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::logic_error&) {                                                        \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
struct Tag {
    using dependencies = CDependencies<>;
    static constexpr auto same_list = SameList::CYCLIC;
};
struct Node;
using Catalog = DynamicResourceList<Node, Tag>;
Catalog& catalog();
using Ref = CResourceIndex<catalog, true, Tag>;
struct Nested : CObject {
    std::optional<Ref> link;
    Nested() = default;
    Nested(const Nested&) = default;
    Nested& operator=(const Nested& other) {
        auto copy = other.link;
        link.reset();
        if (copy)
            link.emplace(std::move(*copy));
        return *this;
    }
    LO6RS_DECLARE_CLASS(Nested, CObject);
};
struct Node : CObject {
    Ref direct;
    std::vector<Ref> more;
    Nested nested;
    LO6RS_DECLARE_CLASS(Node, CObject);
};
LO6RS_BEGIN_CLASS(Nested, "Nested")
LO6RS_PROPERTY(link, "Link", optional_type<Ref>(resource_index_type<Ref>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Node, "Node") LO6RS_RESOURCE_PROPERTY(direct, "Direct");
LO6RS_PROPERTY(more, "More", sequence_type<Ref>(resource_index_type<Ref>()));
LO6RS_PROPERTY(nested, "Nested", object_type<Nested>());
LO6RS_END_CLASS()
Catalog& catalog() {
    static Catalog c({"catalog", "Catalog"});
    return c;
}
struct ForeignTag {
    using dependencies = CDependencies<>;
};
using Foreign = DynamicResourceList<int, ForeignTag>;
Foreign& foreign() {
    static Foreign c({"foreign", "Foreign"});
    return c;
}
using ForeignRef = CResourceIndex<foreign, true>;
struct Unchecked : CObject {
    std::vector<ForeignRef> links;
    LO6RS_DECLARE_CLASS(Unchecked, CObject);
};
LO6RS_BEGIN_CLASS(Unchecked, "Unchecked")
LO6RS_PROPERTY(links, "Links", sequence_type<ForeignRef>(resource_index_type<ForeignRef>()));
LO6RS_END_CLASS()
struct OwnerTag {
    using dependencies = CDependencies<>;
};
struct AllowedTag {
    using dependencies = CDependencies<ForeignTag>;
};
static void dependency_publication() {
    auto& f = foreign();
    f.append({"a", "A"}, [] { return std::make_unique<int>(42); });
    DynamicResourceList<Unchecked, OwnerTag> bad({"bad-owner", "Bad owner"});
    // Moving a preconstructed payload into a loader can bypass the retain-time guard.
    auto prepared = std::make_unique<Unchecked>();
    prepared->links.emplace_back(0);
    bad.append({"a", "A"}, [&] { return std::move(prepared); });
    THROWS(bad.preload(0));
    CHECK(!bad.resident(0) && f.count(0) == 0 && !f.resident(0));
    bad.validate_dependencies(0);
    CHECK(!bad.resident(0));
    bad.append({"b", "B"}, [] { return std::make_unique<Unchecked>(); });
    bad.preload(1);
    bad.get(1).links.emplace_back(0);
    THROWS(bad.validate_dependencies(1));
    CHECK(f.count(0) == 1 && !f.resident(0));
    bad.get(1).links.clear();
    bad.validate_dependencies(1);
    CHECK(bad.purge() == 1 && f.count(0) == 0);
    DynamicResourceList<Unchecked, AllowedTag> good({"good-owner", "Good owner"});
    auto allowed = std::make_unique<Unchecked>();
    allowed->links.emplace_back(0);
    good.append({"a", "A"}, [&] { return std::move(allowed); });
    good.preload(0);
    good.validate_dependencies(0);
    CHECK(good.resident(0) && f.count(0) == 1 && !f.resident(0));
    CHECK(good.purge() == 1 && f.count(0) == 0);
}
int main() {
    try {
        dependency_publication();
        auto& c = catalog();
        c.append({"a", "A"}, [] {
            auto n = std::make_unique<Node>();
            n->direct.try_set(1, [](auto&, auto, auto) {});
            n->more.emplace_back(1);
            n->nested.link.emplace(1);
            return n;
        });
        c.append({"b", "B"}, [] {
            auto n = std::make_unique<Node>();
            n->direct.try_set(0, [](auto&, auto, auto) {});
            return n;
        });
        c.seal();
        c.preload(0);
        c.preload(1);
        CHECK(c.count(0) == 1 && c.count(1) == 3);
        {
            Ref external(0);
            CHECK(c.purge() == 0);
        }
        CHECK(c.purge() == 2 && !c.resident(0) && !c.resident(1) && !c.count(0) && !c.count(1));
        std::cout << "reflected edge visitor PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
