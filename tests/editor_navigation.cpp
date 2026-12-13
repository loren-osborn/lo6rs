#include <lo6rs/lo6rs.hpp>
#include <iostream>

namespace lo6rs_test_editor_navigation {

using namespace lo6rs;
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
struct CLeaf : CObject {
    int m_value = 5;
    LO6RS_DECLARE_CLASS(CLeaf, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CLeaf, CUnknownLeaf, "UnknownLeaf", "Unknown Leaf")
LO6RS_BEGIN_CLASS_NAMED(CLeaf, "Leaf", "Leaf")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>(0, 10));
LO6RS_END_CLASS()
struct COwner : CObject {
    CLeaf m_direct;
    std::vector<CLeaf> m_children{CLeaf{}};
    std::shared_ptr<CLeaf> m_pShared = std::make_shared<CLeaf>();
    std::weak_ptr<CLeaf> m_pWeak = m_pShared;
    CLeaf* m_pRaw = m_pShared.get();
    std::shared_ptr<const CLeaf> m_pConstant = m_pShared;
    LO6RS_DECLARE_CLASS(COwner, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(COwner, "Owner", "Owner")
LO6RS_PROPERTY_NAMED(m_direct, "direct", "Direct", object_type<CLeaf>());
LO6RS_PROPERTY_NAMED(m_children, "children", "Children",
                     sequence_type<CLeaf>(object_type<CLeaf>()));
LO6RS_PROPERTY_NAMED(m_pShared, "shared", "Shared", shared_object_type<CLeaf>());
LO6RS_PROPERTY_NAMED(m_pWeak, "weak", "Weak", weak_object_type<CLeaf>());
LO6RS_PROPERTY_NAMED(m_pRaw, "raw", "Raw", object_pointer_type<CLeaf>());
LO6RS_PROPERTY_NAMED(m_pConstant, "constant", "Constant", shared_object_type<const CLeaf>());
LO6RS_END_CLASS()
int run() {
    try {
        COwner owner;
        editor::CSession session;
        session.select(owner);
        session.follow("direct");
        LO6RS_TEST_CHECK(&session.inspect() == &owner.m_direct);
        session.edit("value", 7);
        LO6RS_TEST_CHECK(owner.m_direct.m_value == 7);
        LO6RS_TEST_CHECK(session.undo() && owner.m_direct.m_value == 5);
        LO6RS_TEST_CHECK(session.back());
        session.followPath("children", {0});
        LO6RS_TEST_CHECK(&session.inspect() == &owner.m_children[0]);
        session.edit("value", 8);
        LO6RS_TEST_CHECK(owner.m_children[0].m_value == 8);
        owner.m_children.clear();
        LO6RS_TEST_THROWS(session.inspect());
        LO6RS_TEST_CHECK(session.back());
        session.follow("shared");
        LO6RS_TEST_CHECK(&session.inspect() == owner.m_pShared.get());
        LO6RS_TEST_CHECK(session.back());
        session.follow("weak");
        LO6RS_TEST_CHECK(&session.inspect() == owner.m_pShared.get());
        LO6RS_TEST_CHECK(session.back());
        LO6RS_TEST_THROWS(session.follow("raw"));
        session.bind("shared", *owner.m_pShared);
        session.follow("raw");
        LO6RS_TEST_CHECK(&session.inspect() == owner.m_pShared.get());
        LO6RS_TEST_CHECK(session.back());
        session.follow("constant");
        LO6RS_TEST_CHECK(session.readOnly());
        LO6RS_TEST_THROWS(session.edit("value", 1));
        LO6RS_TEST_CHECK(session.back());
        session.select(std::as_const(owner));
        session.follow("direct");
        LO6RS_TEST_CHECK(session.readOnly());
        LO6RS_TEST_THROWS(session.edit("value", 1));
        LO6RS_TEST_CHECK(session.back());
        session.follow("shared");
        LO6RS_TEST_CHECK(session.readOnly());
        session.select(owner);
        owner.m_pConstant.reset();
        owner.m_pShared.reset();
        LO6RS_TEST_THROWS(session.follow("weak"));
        std::cout << "editor navigation PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_editor_navigation

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_editor_navigation::run();
}
#endif
