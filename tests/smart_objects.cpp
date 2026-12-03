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
struct Node : CObject {
    int value = 0;
    std::vector<std::shared_ptr<Node>> children;
    std::weak_ptr<Node> parent;
    LO6RS_DECLARE_CLASS(Node, CObject);
};
struct Derived : Node {
    LO6RS_DECLARE_CLASS(Derived, Node);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Node, UnknownNode, "Unknown Node")
LO6RS_BEGIN_CLASS(Node, "Node")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_PROPERTY(children, "Children",
               sequence_type<std::shared_ptr<Node>>(shared_object_type<Node>()));
LO6RS_PROPERTY(parent, "Parent", weak_object_type<Node>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Derived, "Derived") LO6RS_END_CLASS() int main() {
    try {
        auto root = std::make_shared<Node>();
        auto child = std::make_shared<Derived>();
        child->value = 7;
        root->children = {child, child};
        child->parent = root;
        for (auto f : formats()) {
            std::stringstream s;
            write_graph(s, *root, *f);
            auto graph = read_graph(s, *f);
            auto r = std::dynamic_pointer_cast<Node>(graph.shared_root());
            CHECK(r && r->children.size() == 2 && r->children[0] == r->children[1]);
            CHECK(dynamic_cast<Derived*>(r->children[0].get()) && r->children[0]->value == 7 &&
                  r->children[0]->parent.lock() == r);
            std::stringstream ss;
            write_graph(ss, *r, *f);
            CHECK(ss.str() == s.str());
            auto hold = r->children[0];
            r->children.clear();
            CHECK(hold->value == 7);
        }
        std::weak_ptr<Node> observed;
        {
            auto owned = std::make_shared<Node>();
            observed = owned;
            std::vector<std::shared_ptr<Node>> list{owned};
            owned.reset();
            CHECK(!observed.expired());
            list.clear();
            CHECK(observed.expired());
        }
        auto strong = shared_object_type<Node>();
        auto weak = weak_object_type<Node>();
        auto a = strong->object_value(child.get());
        CHECK(memory::any_cast<std::shared_ptr<Node>>(a) == child);
        auto old = child.use_count();
        auto w = weak->object_value(child.get());
        CHECK(child.use_count() == old && memory::any_cast<std::weak_ptr<Node>>(w).lock() == child);
        Node stack;
        THROWS(strong->object_value(&stack));
        THROWS(weak->object_value(&stack));
        editor::Session session;
        session.bind("root", *root);
        session.bind("child", *child);
        session.select(*child);
        session.follow("parent");
        CHECK(&session.inspect() == root.get());
        session.select(*child);
        session.choose_object("parent", std::string_view("child"));
        CHECK(child->parent.lock() == child);
        CHECK(session.undo() && child->parent.lock() == root);
        // Removing ordinary collection membership releases that owner. History
        // deliberately retains snapshots until explicitly discarded; weak values
        // and a navigation view must not add ownership themselves.
        auto holder = std::make_shared<Node>();
        auto member = std::make_shared<Node>();
        std::weak_ptr<Node> lifetime = member;
        holder->children = {member};
        holder->parent = member;
        editor::Session list_editor;
        list_editor.select(*holder);
        list_editor.follow("parent");
        CHECK(member.use_count() == 2);
        CHECK(list_editor.back());
        list_editor.erase_element("children", 0);
        CHECK(holder->children.empty() && !lifetime.expired());
        CHECK(list_editor.undo() && holder->children[0] == member);
        CHECK(list_editor.redo() && holder->children.empty());
        list_editor.clear_history();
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
