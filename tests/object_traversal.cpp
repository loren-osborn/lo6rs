#include <lo6rs/lo6rs.hpp>
#include <lo6rs/detail/object_traversal.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct CTraversalNode : CObject {
    int value = 7;
    std::vector<std::shared_ptr<CTraversalNode>> children;
    CTraversalNode* borrowed = nullptr;
    std::weak_ptr<CTraversalNode> weak;
    LO6RS_DECLARE_CLASS(CTraversalNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CTraversalNode, "TraversalNode", "Traversal Node")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_PROPERTY(children, "Children",
               sequence_type<std::shared_ptr<CTraversalNode>>(shared_object_type<CTraversalNode>()));
LO6RS_PROPERTY(borrowed, "Borrowed", object_pointer_type<CTraversalNode>());
LO6RS_PROPERTY(weak, "Weak", weak_object_type<CTraversalNode>());
LO6RS_END_CLASS()

template <class Operation> void rejects(Operation&& operation) {
    bool rejected = false;
    try {
        operation();
    } catch (const CError&) {
        rejected = true;
    }
    CHECK(rejected);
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
    CHECK(graph.discover(a, allocate) == "retained" && allocated == 0);
    CHECK(graph.beginDefinition(a, 1));
    CHECK(!graph.beginDefinition(a, 1)); // an alias does not consume a new definition
    CHECK(graph.discover(b, allocate) == "new" && allocated == 1);
    CHECK(graph.discover(b, allocate) == "new" && allocated == 1);
    CHECK(graph.nodeCount() == 2 && &graph.node(0) == &a && &graph.node(1) == &b);
    CHECK(graph.identity(0) == "retained" && graph.identity(1) == "new");
    rejects([&] { graph.beginDefinition(b, 1); });
    CHECK(graph.beginDefinition(b, 2)); // failed claim did not consume the definition
    CHECK(!graph.beginDefinition(b, 2));
    rejects([&] { graph.retainIdentity(a, "duplicate"); });
    rejects([&] { graph.rememberEmbedded(a, EmbeddedEncounter::ALLOW_REPEAT); });
    graph.rememberEmbedded(embedded, EmbeddedEncounter::ALLOW_REPEAT);
    graph.rememberEmbedded(embedded, EmbeddedEncounter::ALLOW_REPEAT);
    rejects([&] { graph.rememberEmbedded(embedded, EmbeddedEncounter::REJECT_REPEAT); });
    rejects([&] { graph.discover(embedded, allocate); });
    CHECK(graph.nodeCount() == 2 && allocated == 1);

    CObjectWriteTraversal tree(TraversalTopology::TREE);
    CHECK(tree.beginDefinition(a, 1));
    rejects([&] { tree.beginDefinition(a, 2); });
    rejects([&] { tree.beginDefinition(b, 1); });
    CHECK(tree.beginDefinition(b, 2));
    rejects([&] { tree.discover(a, allocate); });
    CHECK(tree.nodeCount() == 0 && allocated == 1);
}

void rejects_tree(const CTraversalNode& root, const CFormat& f) {
    std::ostringstream out;
    out << "prefix";
    bool rejected = false;
    try {
        write_tree(out, root, f);
    } catch (const CError&) {
        rejected = true;
    }
    CHECK(rejected && out.str() == "prefix");
}

void check_topologies(const CFormat& f) {
    CTraversalNode root;
    auto a = std::make_shared<CTraversalNode>();
    auto b = std::make_shared<CTraversalNode>();
    // Equal values are not equal identities. Repeated visits to a are aliases.
    root.children = {a, a, b, nullptr};
    root.borrowed = b.get();
    root.weak = a;
    a->borrowed = &root;
    std::stringstream out;
    write_graph(out, root, f);
    auto graph = read_graph(out, f);
    auto& r = dynamic_cast<CTraversalNode&>(graph.root());
    CHECK(graph.size() == 3 && r.children.size() == 4 && !r.children[3]);
    CHECK(r.children[0] == r.children[1] && r.children[0] != r.children[2]);
    CHECK(r.children[0]->value == r.children[2]->value);
    CHECK(r.borrowed == r.children[2].get() && r.weak.lock() == r.children[0]);
    CHECK(r.children[0]->borrowed == &r);
    CHECK(graph.identity(0) != graph.identity(1) && graph.identity(1) != graph.identity(2));
    std::ostringstream again;
    write_graph(again, graph, f);
    CHECK(again.str() == out.str());

    a->borrowed = nullptr;
    root.borrowed = nullptr;
    root.weak.reset();
    rejects_tree(root, f); // repeated owning edge
    root.children = {a, b, nullptr};
    a->children = {a};
    rejects_tree(root, f); // owning self-cycle
    a->children.clear();
    root.borrowed = b.get();
    rejects_tree(root, f); // borrowed edge even though b has a structural owner
    root.borrowed = nullptr;
    root.weak = a;
    rejects_tree(root, f); // weak edge even though a has a structural owner
    root.weak.reset();
    {
        auto expired = std::make_shared<CTraversalNode>();
        root.weak = expired;
    }
    std::stringstream tree;
    write_tree(tree, root, f);
    auto copy = read_tree(tree, f);
    auto& t = dynamic_cast<CTraversalNode&>(*copy);
    CHECK(t.children.size() == 3 && t.children[0] != t.children[1] && !t.children[2]);
    CHECK(t.children[0]->value == t.children[1]->value && t.weak.expired());
    const CObject* roots[]{&root, a.get()};
    bool rejected = false;
    try {
        (void)encode_tree_section(roots, f);
    } catch (const CError&) {
        rejected = true;
    }
    CHECK(rejected); // identity tracking spans all roots
}

// The first serialized relationship need not own the target. Keep the native
// population alive even when a target has no owning property at all.
struct CNonOwningFirst : CObject {
    CTraversalNode* borrowed = nullptr;
    std::weak_ptr<CTraversalNode> weak;
    std::shared_ptr<CTraversalNode> owned;
    LO6RS_DECLARE_CLASS(CNonOwningFirst, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CNonOwningFirst, "NonOwningFirst", "Non Owning First")
LO6RS_PROPERTY(borrowed, "Borrowed", object_pointer_type<CTraversalNode>());
LO6RS_PROPERTY(weak, "Weak", weak_object_type<CTraversalNode>());
LO6RS_PROPERTY(owned, "Owned", shared_object_type<CTraversalNode>());
LO6RS_END_CLASS()

template <class F> void check_direct_bindings() {
    auto target = std::make_shared<CTraversalNode>();
    CTraversalNode stack;
    CContext context;
    context.bind("shared", *target);
    context.bind("stack", stack);
    CContext readonly;
    readonly.bind("const", std::as_const(*target));
    auto token = [&](std::string_view id) {
        std::stringstream bytes;
        lo6rs::serialization::detail::write_object_identity<F>(bytes, std::string(id), context);
        return bytes;
    };
    auto raw = token("stack");
    CHECK((CCodec<CTraversalNode*, F>::read(raw, context) == &stack));
    auto shared = token("shared");
    CHECK((CCodec<std::shared_ptr<CTraversalNode>, F>::read(shared, context) == target));
    auto weak = token("shared");
    CHECK((CCodec<std::weak_ptr<CTraversalNode>, F>::read(weak, context).lock() == target));
    auto const_raw = token("const");
    CHECK((CCodec<const CTraversalNode*, F>::read(const_raw, readonly) == target.get()));
    auto const_shared = token("const");
    CHECK((CCodec<std::shared_ptr<const CTraversalNode>, F>::read(const_shared, readonly) == target));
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
    auto target = std::make_shared<CTraversalNode>();
    for (auto first : {ObjectEdgeKind::BORROWED, ObjectEdgeKind::WEAK}) {
        CNonOwningFirst root;
        if (first == ObjectEdgeKind::BORROWED)
            root.borrowed = target.get();
        root.weak = target;
        root.owned = target;
        std::stringstream bytes;
        write_graph(bytes, root, f);
        std::shared_ptr<CNonOwningFirst> copy;
        {
            auto graph = read_graph(bytes, f);
            CHECK(graph.size() == 2);
            copy = std::dynamic_pointer_cast<CNonOwningFirst>(graph.sharedRoot());
            CHECK(copy && copy->owned && copy->weak.lock() == copy->owned);
            CHECK(copy->borrowed == (root.borrowed ? copy->owned.get() : nullptr));
            CHECK(copy->owned == graph.sharedAt(1));
        }
        CHECK(copy->weak.lock() == copy->owned); // ownership survives the document
        copy->borrowed = nullptr;
        copy->owned.reset();
        CHECK(copy->weak.expired());
    }
    CNonOwningFirst root;
    root.weak = target;
    std::stringstream bytes;
    write_graph(bytes, root, f);
    std::shared_ptr<CNonOwningFirst> copy;
    {
        auto graph = read_graph(bytes, f);
        copy = std::dynamic_pointer_cast<CNonOwningFirst>(graph.sharedRoot());
        CHECK(copy && !copy->owned && copy->weak.lock() == graph.sharedAt(1));
    }
    CHECK(copy->weak.expired()); // the graph population was its only owner
}

int main() {
    try {
        check_encounter_state();
        check_direct_bindings<CText>();
        check_direct_bindings<CBinary>();
        check_direct_bindings<CWire>();
        for (auto f : formats()) {
            check_topologies(*f);
            check_nonowning_first(*f);
        }
        std::cout << "object traversal PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
