#include <lo6rs/lo6rs.hpp>
#include <iostream>

namespace lo6rs_test_smart_objects {

using namespace lo6rs;
using namespace lo6rs::serialization;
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
struct CTestNode : CObject {
    int m_value = 0;
    std::vector<std::shared_ptr<CTestNode>> m_children;
    std::weak_ptr<CTestNode> m_pParent;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
struct CDerived : CTestNode {
    LO6RS_DECLARE_CLASS(CDerived, CTestNode);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CTestNode, CUnknownNode, "UnknownNode", "Unknown Node")
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Node")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_children, "children", "Children",
                     sequence_type<std::shared_ptr<CTestNode>>(shared_object_type<CTestNode>()));
LO6RS_PROPERTY_NAMED(m_pParent, "parent", "Parent", weak_object_type<CTestNode>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CDerived, "Derived", "Derived") LO6RS_END_CLASS() int run() {
    try {
        auto root_ptr = std::make_shared<CTestNode>();
        auto child_ptr = std::make_shared<CDerived>();
        child_ptr->m_value = 7;
        root_ptr->m_children = {child_ptr, child_ptr};
        child_ptr->m_pParent = root_ptr;
        for (auto f_ptr : formats()) {
            std::stringstream s;
            write_graph(s, *root_ptr, *f_ptr);
            auto graph = read_graph(s, *f_ptr);
            auto r_ptr = std::dynamic_pointer_cast<CTestNode>(graph.sharedRoot());
            LO6RS_TEST_CHECK(r_ptr && r_ptr->m_children.size() == 2 &&
                             r_ptr->m_children[0] == r_ptr->m_children[1]);
            LO6RS_TEST_CHECK(dynamic_cast<CDerived*>(r_ptr->m_children[0].get()) &&
                             r_ptr->m_children[0]->m_value == 7 &&
                             r_ptr->m_children[0]->m_pParent.lock() == r_ptr);
            std::stringstream ss;
            write_graph(ss, *r_ptr, *f_ptr);
            LO6RS_TEST_CHECK(ss.str() == s.str());
            auto hold_ptr = r_ptr->m_children[0];
            r_ptr->m_children.clear();
            LO6RS_TEST_CHECK(hold_ptr->m_value == 7);
        }
        std::weak_ptr<CTestNode> observed_ptr;
        {
            auto owned_ptr = std::make_shared<CTestNode>();
            observed_ptr = owned_ptr;
            std::vector<std::shared_ptr<CTestNode>> list{owned_ptr};
            owned_ptr.reset();
            LO6RS_TEST_CHECK(!observed_ptr.expired());
            list.clear();
            LO6RS_TEST_CHECK(observed_ptr.expired());
        }
        auto strong_ptr = shared_object_type<CTestNode>();
        auto weak_ptr = weak_object_type<CTestNode>();
        auto a = strong_ptr->objectValue(child_ptr.get());
        LO6RS_TEST_CHECK(memory::any_cast<std::shared_ptr<CTestNode>>(a) == child_ptr);
        auto old = child_ptr.use_count();
        auto w = weak_ptr->objectValue(child_ptr.get());
        LO6RS_TEST_CHECK(child_ptr.use_count() == old &&
                         memory::any_cast<std::weak_ptr<CTestNode>>(w).lock() == child_ptr);
        CTestNode stack;
        LO6RS_TEST_THROWS(strong_ptr->objectValue(&stack));
        LO6RS_TEST_THROWS(weak_ptr->objectValue(&stack));
        editor::CSession session;
        session.bind("root", *root_ptr);
        session.bind("child", *child_ptr);
        session.select(*child_ptr);
        session.follow("parent");
        LO6RS_TEST_CHECK(&session.inspect() == root_ptr.get());
        session.select(*child_ptr);
        session.chooseObject("parent", std::string_view("child"));
        LO6RS_TEST_CHECK(child_ptr->m_pParent.lock() == child_ptr);
        LO6RS_TEST_CHECK(session.undo() && child_ptr->m_pParent.lock() == root_ptr);
        // Removing ordinary collection membership releases that owner. History
        // deliberately retains snapshots until explicitly discarded; weak values
        // and a navigation view must not add ownership themselves.
        auto holder_ptr = std::make_shared<CTestNode>();
        auto member_ptr = std::make_shared<CTestNode>();
        std::weak_ptr<CTestNode> lifetime_ptr = member_ptr;
        holder_ptr->m_children = {member_ptr};
        holder_ptr->m_pParent = member_ptr;
        editor::CSession list_editor;
        list_editor.select(*holder_ptr);
        list_editor.follow("parent");
        LO6RS_TEST_CHECK(member_ptr.use_count() == 2);
        LO6RS_TEST_CHECK(list_editor.back());
        list_editor.eraseElement("children", 0);
        LO6RS_TEST_CHECK(holder_ptr->m_children.empty() && !lifetime_ptr.expired());
        LO6RS_TEST_CHECK(list_editor.undo() && holder_ptr->m_children[0] == member_ptr);
        LO6RS_TEST_CHECK(list_editor.redo() && holder_ptr->m_children.empty());
        list_editor.clearHistory();
        LO6RS_TEST_CHECK(member_ptr.use_count() == 1);
        member_ptr.reset();
        LO6RS_TEST_CHECK(lifetime_ptr.expired() && holder_ptr->m_pParent.expired());
        LO6RS_TEST_THROWS(list_editor.follow("parent"));
        std::cout << "smart objects PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_smart_objects

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_smart_objects::run();
}
#endif
