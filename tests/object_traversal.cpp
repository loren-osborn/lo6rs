#include <lo6rs/lo6rs.hpp>
#include <lo6rs/detail/object_traversal.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct CTraversalNode : CObject {
    int m_value = 7;
    std::vector<std::shared_ptr<CTraversalNode>> m_children;
    CTraversalNode* m_pBorrowed = nullptr;
    std::weak_ptr<CTraversalNode> m_pWeak;
    LO6RS_DECLARE_CLASS(CTraversalNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CTraversalNode, "TraversalNode", "Traversal Node")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_PROPERTY_NAMED(
    m_children, "children", "Children",
    sequence_type<std::shared_ptr<CTraversalNode>>(shared_object_type<CTraversalNode>()));
LO6RS_PROPERTY_NAMED(m_pBorrowed, "borrowed", "Borrowed", object_pointer_type<CTraversalNode>());
LO6RS_PROPERTY_NAMED(m_pWeak, "weak", "Weak", weak_object_type<CTraversalNode>());
LO6RS_END_CLASS()

template <class Operation> void rejects(Operation&& operation) {
    bool rejected_bool = false;
    try {
        operation();
    } catch (const CLegacyException&) {
        rejected_bool = true;
    }
    LO6RS_TEST_CHECK(rejected_bool);
}

void check_encounter_state() {
    using namespace lo6rs::serialization::detail;
    CTraversalNode a, b, embedded;
    CObjectWriteTraversal graph(TraversalTopology::GRAPH);
    graph.retainIdentity(a, "retained");
    int allocated = 0;
    auto allocate = [&] {
        ++allocated;
        return std::string("new");
    };
    LO6RS_TEST_CHECK(graph.discover(a, allocate) == "retained" && allocated == 0);
    LO6RS_TEST_CHECK(graph.beginDefinition(a, 1));
    LO6RS_TEST_CHECK(!graph.beginDefinition(a, 1)); // an alias does not consume a new definition
    LO6RS_TEST_CHECK(graph.discover(b, allocate) == "new" && allocated == 1);
    LO6RS_TEST_CHECK(graph.discover(b, allocate) == "new" && allocated == 1);
    LO6RS_TEST_CHECK(graph.nodeCount() == 2 && &graph.node(0) == &a && &graph.node(1) == &b);
    LO6RS_TEST_CHECK(graph.identity(0) == "retained" && graph.identity(1) == "new");
    rejects([&] { graph.beginDefinition(b, 1); });
    LO6RS_TEST_CHECK(graph.beginDefinition(b, 2)); // failed claim did not consume the definition
    LO6RS_TEST_CHECK(!graph.beginDefinition(b, 2));
    rejects([&] { graph.retainIdentity(a, "duplicate"); });
    rejects([&] { graph.rememberEmbedded(a, EmbeddedEncounter::ALLOW_REPEAT); });
    graph.rememberEmbedded(embedded, EmbeddedEncounter::ALLOW_REPEAT);
    graph.rememberEmbedded(embedded, EmbeddedEncounter::ALLOW_REPEAT);
    rejects([&] { graph.rememberEmbedded(embedded, EmbeddedEncounter::REJECT_REPEAT); });
    rejects([&] { graph.discover(embedded, allocate); });
    LO6RS_TEST_CHECK(graph.nodeCount() == 2 && allocated == 1);

    CObjectWriteTraversal tree(TraversalTopology::TREE);
    LO6RS_TEST_CHECK(tree.beginDefinition(a, 1));
    rejects([&] { tree.beginDefinition(a, 2); });
    rejects([&] { tree.beginDefinition(b, 1); });
    LO6RS_TEST_CHECK(tree.beginDefinition(b, 2));
    rejects([&] { tree.discover(a, allocate); });
    LO6RS_TEST_CHECK(tree.nodeCount() == 0 && allocated == 1);
}

void rejects_tree(const CTraversalNode& root, const CFormat& f) {
    std::ostringstream out;
    out << "prefix";
    bool rejected_bool = false;
    try {
        write_tree(out, root, f);
    } catch (const CLegacyException&) {
        rejected_bool = true;
    }
    LO6RS_TEST_CHECK(rejected_bool && out.str() == "prefix");
}

void check_topologies(const CFormat& f) {
    CTraversalNode root;
    auto a_ptr = std::make_shared<CTraversalNode>();
    auto b_ptr = std::make_shared<CTraversalNode>();
    // Equal values are not equal identities. Repeated visits to a are aliases.
    root.m_children = {a_ptr, a_ptr, b_ptr, nullptr};
    root.m_pBorrowed = b_ptr.get();
    root.m_pWeak = a_ptr;
    a_ptr->m_pBorrowed = &root;
    std::stringstream out;
    write_graph(out, root, f);
    auto graph = read_graph(out, f);
    auto& r = dynamic_cast<CTraversalNode&>(graph.root());
    LO6RS_TEST_CHECK(graph.size() == 3 && r.m_children.size() == 4 && !r.m_children[3]);
    LO6RS_TEST_CHECK(r.m_children[0] == r.m_children[1] && r.m_children[0] != r.m_children[2]);
    LO6RS_TEST_CHECK(r.m_children[0]->m_value == r.m_children[2]->m_value);
    LO6RS_TEST_CHECK(r.m_pBorrowed == r.m_children[2].get() && r.m_pWeak.lock() == r.m_children[0]);
    LO6RS_TEST_CHECK(r.m_children[0]->m_pBorrowed == &r);
    LO6RS_TEST_CHECK(graph.identity(0) != graph.identity(1) &&
                     graph.identity(1) != graph.identity(2));
    std::ostringstream again;
    write_graph(again, graph, f);
    LO6RS_TEST_CHECK(again.str() == out.str());

    a_ptr->m_pBorrowed = nullptr;
    root.m_pBorrowed = nullptr;
    root.m_pWeak.reset();
    rejects_tree(root, f); // repeated owning edge
    root.m_children = {a_ptr, b_ptr, nullptr};
    a_ptr->m_children = {a_ptr};
    rejects_tree(root, f); // owning self-cycle
    a_ptr->m_children.clear();
    root.m_pBorrowed = b_ptr.get();
    rejects_tree(root, f); // borrowed edge even though b has a structural owner
    root.m_pBorrowed = nullptr;
    root.m_pWeak = a_ptr;
    rejects_tree(root, f); // weak edge even though a has a structural owner
    root.m_pWeak.reset();
    {
        auto expired_ptr = std::make_shared<CTraversalNode>();
        root.m_pWeak = expired_ptr;
    }
    std::stringstream tree;
    write_tree(tree, root, f);
    auto copy_ptr = read_tree(tree, f);
    auto& t = dynamic_cast<CTraversalNode&>(*copy_ptr);
    LO6RS_TEST_CHECK(t.m_children.size() == 3 && t.m_children[0] != t.m_children[1] &&
                     !t.m_children[2]);
    LO6RS_TEST_CHECK(t.m_children[0]->m_value == t.m_children[1]->m_value && t.m_pWeak.expired());
    const CObject* roots[]{&root, a_ptr.get()};
    bool rejected_bool = false;
    try {
        (void)encode_tree_section(roots, f);
    } catch (const CLegacyException&) {
        rejected_bool = true;
    }
    LO6RS_TEST_CHECK(rejected_bool); // identity tracking spans all roots
}

// The first serialized relationship need not own the target. Keep the native
// population alive even when a target has no owning property at all.
struct CNonOwningFirst : CObject {
    CTraversalNode* m_pBorrowed = nullptr;
    std::weak_ptr<CTraversalNode> m_pWeak;
    std::shared_ptr<CTraversalNode> m_pOwned;
    LO6RS_DECLARE_CLASS(CNonOwningFirst, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CNonOwningFirst, "NonOwningFirst", "Non Owning First")
LO6RS_PROPERTY_NAMED(m_pBorrowed, "borrowed", "Borrowed", object_pointer_type<CTraversalNode>());
LO6RS_PROPERTY_NAMED(m_pWeak, "weak", "Weak", weak_object_type<CTraversalNode>());
LO6RS_PROPERTY_NAMED(m_pOwned, "owned", "Owned", shared_object_type<CTraversalNode>());
LO6RS_END_CLASS()

template <class F> void check_direct_bindings() {
    auto target_ptr = std::make_shared<CTraversalNode>();
    CTraversalNode stack;
    CContext context;
    context.bind("shared", *target_ptr);
    context.bind("stack", stack);
    CContext readonly;
    readonly.bind("const", std::as_const(*target_ptr));
    auto token = [&](std::string_view id) {
        std::stringstream bytes;
        lo6rs::serialization::detail::write_object_identity<F>(bytes, std::string(id), context);
        return bytes;
    };
    auto raw = token("stack");
    LO6RS_TEST_CHECK((CCodec<CTraversalNode*, F>::read(raw, context) == &stack));
    auto shared = token("shared");
    LO6RS_TEST_CHECK(
        (CCodec<std::shared_ptr<CTraversalNode>, F>::read(shared, context) == target_ptr));
    auto weak = token("shared");
    LO6RS_TEST_CHECK(
        (CCodec<std::weak_ptr<CTraversalNode>, F>::read(weak, context).lock() == target_ptr));
    auto const_raw = token("const");
    LO6RS_TEST_CHECK(
        (CCodec<const CTraversalNode*, F>::read(const_raw, readonly) == target_ptr.get()));
    auto const_shared = token("const");
    LO6RS_TEST_CHECK((CCodec<std::shared_ptr<const CTraversalNode>, F>::read(
                          const_shared, readonly) == target_ptr));
    auto wrong_const = token("const");
    rejects([&] { (void)CCodec<CTraversalNode*, F>::read(wrong_const, readonly); });
    auto wrong_owner = token("stack");
    rejects([&] { (void)CCodec<std::shared_ptr<CTraversalNode>, F>::read(wrong_owner, context); });
    auto wrong_weak = token("stack");
    rejects([&] { (void)CCodec<std::weak_ptr<CTraversalNode>, F>::read(wrong_weak, context); });
    auto missing = token("missing");
    rejects([&] { (void)CCodec<CTraversalNode*, F>::read(missing, context); });
}
void check_nonowning_first(const CFormat& f) {
    auto target_ptr = std::make_shared<CTraversalNode>();
    for (auto first : {ObjectEdgeKind::BORROWED, ObjectEdgeKind::WEAK}) {
        CNonOwningFirst root;
        if (first == ObjectEdgeKind::BORROWED)
            root.m_pBorrowed = target_ptr.get();
        root.m_pWeak = target_ptr;
        root.m_pOwned = target_ptr;
        std::stringstream bytes;
        write_graph(bytes, root, f);
        std::shared_ptr<CNonOwningFirst> copy_ptr;
        {
            auto graph = read_graph(bytes, f);
            LO6RS_TEST_CHECK(graph.size() == 2);
            copy_ptr = std::dynamic_pointer_cast<CNonOwningFirst>(graph.sharedRoot());
            LO6RS_TEST_CHECK(copy_ptr && copy_ptr->m_pOwned &&
                             copy_ptr->m_pWeak.lock() == copy_ptr->m_pOwned);
            LO6RS_TEST_CHECK(copy_ptr->m_pBorrowed ==
                             (root.m_pBorrowed ? copy_ptr->m_pOwned.get() : nullptr));
            LO6RS_TEST_CHECK(copy_ptr->m_pOwned == graph.sharedAt(1));
        }
        LO6RS_TEST_CHECK(copy_ptr->m_pWeak.lock() ==
                         copy_ptr->m_pOwned); // ownership survives the document
        copy_ptr->m_pBorrowed = nullptr;
        copy_ptr->m_pOwned.reset();
        LO6RS_TEST_CHECK(copy_ptr->m_pWeak.expired());
    }
    CNonOwningFirst root;
    root.m_pWeak = target_ptr;
    std::stringstream bytes;
    write_graph(bytes, root, f);
    std::shared_ptr<CNonOwningFirst> copy_ptr;
    {
        auto graph = read_graph(bytes, f);
        copy_ptr = std::dynamic_pointer_cast<CNonOwningFirst>(graph.sharedRoot());
        LO6RS_TEST_CHECK(copy_ptr && !copy_ptr->m_pOwned &&
                         copy_ptr->m_pWeak.lock() == graph.sharedAt(1));
    }
    LO6RS_TEST_CHECK(copy_ptr->m_pWeak.expired()); // the graph population was its only owner
}

int main() {
    try {
        check_encounter_state();
        check_direct_bindings<CText>();
        check_direct_bindings<CBinary>();
        check_direct_bindings<CWire>();
        for (auto f_ptr : formats()) {
            check_topologies(*f_ptr);
            check_nonowning_first(*f_ptr);
        }
        std::cout << "object traversal PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
