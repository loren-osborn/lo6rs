#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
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
struct CTestNode : CObject {
    int value = 0;
    std::vector<std::shared_ptr<CTestNode>> children;
    std::weak_ptr<CTestNode> parent;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
struct CDerived : CTestNode {
    LO6RS_DECLARE_CLASS(CDerived, CTestNode);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CTestNode, CUnknownNode, "UnknownNode", "Unknown Node")
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Node")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_PROPERTY(children, "Children",
               sequence_type<std::shared_ptr<CTestNode>>(shared_object_type<CTestNode>()));
LO6RS_PROPERTY(parent, "Parent", weak_object_type<CTestNode>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CDerived, "Derived", "Derived") LO6RS_END_CLASS() int main() {
    try {
        auto root = std::make_shared<CTestNode>();
        auto child = std::make_shared<CDerived>();
        child->value = 7;
        root->children = {child, child};
        child->parent = root;
        for (auto f : formats()) {
            std::stringstream s;
            write_graph(s, *root, *f);
            auto graph = read_graph(s, *f);
            auto r = std::dynamic_pointer_cast<CTestNode>(graph.sharedRoot());
            CHECK(r && r->children.size() == 2 && r->children[0] == r->children[1]);
            CHECK(dynamic_cast<CDerived*>(r->children[0].get()) && r->children[0]->value == 7 &&
                  r->children[0]->parent.lock() == r);
            std::stringstream ss;
            write_graph(ss, *r, *f);
            CHECK(ss.str() == s.str());
            auto hold = r->children[0];
            r->children.clear();
            CHECK(hold->value == 7);
        }
        std::weak_ptr<CTestNode> observed;
        {
            auto owned = std::make_shared<CTestNode>();
            observed = owned;
            std::vector<std::shared_ptr<CTestNode>> list{owned};
            owned.reset();
            CHECK(!observed.expired());
            list.clear();
            CHECK(observed.expired());
        }
        auto strong = shared_object_type<CTestNode>();
        auto weak = weak_object_type<CTestNode>();
        auto a = strong->objectValue(child.get());
        CHECK(memory::any_cast<std::shared_ptr<CTestNode>>(a) == child);
        auto old = child.use_count();
        auto w = weak->objectValue(child.get());
        CHECK(child.use_count() == old && memory::any_cast<std::weak_ptr<CTestNode>>(w).lock() == child);
        CTestNode stack;
        THROWS(strong->objectValue(&stack));
        THROWS(weak->objectValue(&stack));
        editor::CSession session;
        session.bind("root", *root);
        session.bind("child", *child);
        session.select(*child);
        session.follow("parent");
        CHECK(&session.inspect() == root.get());
        session.select(*child);
        session.chooseObject("parent", std::string_view("child"));
        CHECK(child->parent.lock() == child);
        CHECK(session.undo() && child->parent.lock() == root);
        // Removing ordinary collection membership releases that owner. History
        // deliberately retains snapshots until explicitly discarded; weak values
        // and a navigation view must not add ownership themselves.
        auto holder = std::make_shared<CTestNode>();
        auto member = std::make_shared<CTestNode>();
        std::weak_ptr<CTestNode> lifetime = member;
        holder->children = {member};
        holder->parent = member;
        editor::CSession list_editor;
        list_editor.select(*holder);
        list_editor.follow("parent");
        CHECK(member.use_count() == 2);
        CHECK(list_editor.back());
        list_editor.eraseElement("children", 0);
        CHECK(holder->children.empty() && !lifetime.expired());
        CHECK(list_editor.undo() && holder->children[0] == member);
        CHECK(list_editor.redo() && holder->children.empty());
        list_editor.clearHistory();
        CHECK(member.use_count() == 1);
        member.reset();
        CHECK(lifetime.expired() && holder->parent.expired());
        THROWS(list_editor.follow("parent"));
        std::cout << "smart objects PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
