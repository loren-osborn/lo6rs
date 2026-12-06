#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::resources;
#define LO6RS_TEST_THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::logic_error&) {                                                        \
            caught_bool = true;                                                                         \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                                             \
    } while (false)
#define LO6RS_TEST_CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
struct CTag {
    using Dependencies = CDependencies<>;
    static constexpr auto SAME_LIST = SameList::CYCLIC;
};
struct CTestNode;
using Catalog = DynamicResourceList<CTestNode, CTag>;
Catalog& catalog();
using Ref = CResourceIndex<catalog, true, CTag>;
struct CNested : CObject {
    std::optional<Ref> m_link;
    CNested() = default;
    CNested(const CNested&) = default;
    CNested& operator=(const CNested& other) {
        auto copy = other.m_link;
        m_link.reset();
        if (copy)
            m_link.emplace(std::move(*copy));
        return *this;
    }
    LO6RS_DECLARE_CLASS(CNested, CObject);
};
struct CTestNode : CObject {
    Ref m_direct;
    std::vector<Ref> m_more;
    CNested m_nested;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CNested, "Nested", "Nested")
LO6RS_PROPERTY_NAMED(m_link, "link", "Link", optional_type<Ref>(resource_index_type<Ref>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Node") LO6RS_RESOURCE_PROPERTY_NAMED(m_direct, "direct", "Direct");
LO6RS_PROPERTY_NAMED(m_more, "more", "More", sequence_type<Ref>(resource_index_type<Ref>()));
LO6RS_PROPERTY_NAMED(m_nested, "nested", "Nested", object_type<CNested>());
LO6RS_END_CLASS()
Catalog& catalog() {
    static Catalog c({"catalog", "Catalog"});
    return c;
}
struct CForeignTag {
    using Dependencies = CDependencies<>;
};
using Foreign = DynamicResourceList<int, CForeignTag>;
Foreign& foreign() {
    static Foreign c({"foreign", "Foreign"});
    return c;
}
using ForeignRef = CResourceIndex<foreign, true>;
struct CUnchecked : CObject {
    std::vector<ForeignRef> m_links;
    LO6RS_DECLARE_CLASS(CUnchecked, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CUnchecked, "Unchecked", "Unchecked")
LO6RS_PROPERTY_NAMED(m_links, "links", "Links", sequence_type<ForeignRef>(resource_index_type<ForeignRef>()));
LO6RS_END_CLASS()
struct COwnerTag {
    using Dependencies = CDependencies<>;
};
struct CAllowedTag {
    using Dependencies = CDependencies<CForeignTag>;
};
static void dependency_publication() {
    auto& f = foreign();
    f.append({"a", "A"}, [] { return std::make_unique<int>(42); });
    DynamicResourceList<CUnchecked, COwnerTag> bad({"bad-owner", "Bad owner"});
    // Moving a preconstructed payload into a loader can bypass the retain-time guard.
    auto prepared_ptr = std::make_unique<CUnchecked>();
    prepared_ptr->m_links.emplace_back(0);
    bad.append({"a", "A"}, [&] { return std::move(prepared_ptr); });
    LO6RS_TEST_THROWS(bad.preload(0));
    LO6RS_TEST_CHECK(!bad.resident(0) && f.count(0) == 0 && !f.resident(0));
    bad.validateDependencies(0);
    LO6RS_TEST_CHECK(!bad.resident(0));
    bad.append({"b", "B"}, [] { return std::make_unique<CUnchecked>(); });
    bad.preload(1);
    bad.get(1).m_links.emplace_back(0);
    LO6RS_TEST_THROWS(bad.validateDependencies(1));
    LO6RS_TEST_CHECK(f.count(0) == 1 && !f.resident(0));
    bad.get(1).m_links.clear();
    bad.validateDependencies(1);
    LO6RS_TEST_CHECK(bad.purge() == 1 && f.count(0) == 0);
    DynamicResourceList<CUnchecked, CAllowedTag> good({"good-owner", "Good owner"});
    auto allowed_ptr = std::make_unique<CUnchecked>();
    allowed_ptr->m_links.emplace_back(0);
    good.append({"a", "A"}, [&] { return std::move(allowed_ptr); });
    good.preload(0);
    good.validateDependencies(0);
    LO6RS_TEST_CHECK(good.resident(0) && f.count(0) == 1 && !f.resident(0));
    LO6RS_TEST_CHECK(good.purge() == 1 && f.count(0) == 0);
}
int main() {
    try {
        dependency_publication();
        auto& c = catalog();
        c.append({"a", "A"}, [] {
            auto n_ptr = std::make_unique<CTestNode>();
            n_ptr->m_direct.trySet(1, [](auto&, auto, auto) {});
            n_ptr->m_more.emplace_back(1);
            n_ptr->m_nested.m_link.emplace(1);
            return n_ptr;
        });
        c.append({"b", "B"}, [] {
            auto n_ptr = std::make_unique<CTestNode>();
            n_ptr->m_direct.trySet(0, [](auto&, auto, auto) {});
            return n_ptr;
        });
        c.seal();
        c.preload(0);
        c.preload(1);
        LO6RS_TEST_CHECK(c.count(0) == 1 && c.count(1) == 3);
        {
            Ref external(0);
            LO6RS_TEST_CHECK(c.purge() == 0);
        }
        LO6RS_TEST_CHECK(c.purge() == 2 && !c.resident(0) && !c.resident(1) && !c.count(0) && !c.count(1));
        std::cout << "reflected edge visitor PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
