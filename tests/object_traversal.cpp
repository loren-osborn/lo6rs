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

struct TraversalNode : CObject {
    int value = 7;
    std::vector<std::shared_ptr<TraversalNode>> children;
    TraversalNode* borrowed = nullptr;
    std::weak_ptr<TraversalNode> weak;
    LO6RS_DECLARE_CLASS(TraversalNode, CObject);
};
LO6RS_BEGIN_CLASS(TraversalNode, "Traversal Node")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_PROPERTY(children, "Children", sequence_type<std::shared_ptr<TraversalNode>>(
                                         shared_object_type<TraversalNode>()));
LO6RS_PROPERTY(borrowed, "Borrowed", object_pointer_type<TraversalNode>());
LO6RS_PROPERTY(weak, "Weak", weak_object_type<TraversalNode>());
LO6RS_END_CLASS()

template <class Operation> void rejects(Operation&& operation) {
    bool rejected = false;
    try {
        operation();
    } catch (const Error&) {
        rejected = true;
    }
    CHECK(rejected);
}

void check_encounter_state() {
    using namespace lo6rs::serialization::detail;
    TraversalNode a, b, embedded;
    ObjectWriteTraversal graph(TraversalTopology::graph);
    graph.retain_identity(a, "retained");
    int allocated = 0;
    auto allocate = [&] {
        ++allocated;
        return std::string("new");
    };
    CHECK(graph.discover(a, allocate) == "retained" && allocated == 0);
    CHECK(graph.begin_definition(a, 1));
    CHECK(!graph.begin_definition(a, 1)); // an alias does not consume a new definition
    CHECK(graph.discover(b, allocate) == "new" && allocated == 1);
    CHECK(graph.discover(b, allocate) == "new" && allocated == 1);
    CHECK(graph.node_count() == 2 && &graph.node(0) == &a && &graph.node(1) == &b);
    CHECK(graph.identity(0) == "retained" && graph.identity(1) == "new");
    rejects([&] { graph.begin_definition(b, 1); });
    CHECK(graph.begin_definition(b, 2)); // failed claim did not consume the definition
    CHECK(!graph.begin_definition(b, 2));
    rejects([&] { graph.retain_identity(a, "duplicate"); });
    rejects([&] { graph.remember_embedded(a, EmbeddedEncounter::allow_repeat); });
    graph.remember_embedded(embedded, EmbeddedEncounter::allow_repeat);
    graph.remember_embedded(embedded, EmbeddedEncounter::allow_repeat);
    rejects([&] { graph.remember_embedded(embedded, EmbeddedEncounter::reject_repeat); });
    rejects([&] { graph.discover(embedded, allocate); });
    CHECK(graph.node_count() == 2 && allocated == 1);

    ObjectWriteTraversal tree(TraversalTopology::tree);
    CHECK(tree.begin_definition(a, 1));
    rejects([&] { tree.begin_definition(a, 2); });
    rejects([&] { tree.begin_definition(b, 1); });
    CHECK(tree.begin_definition(b, 2));
    rejects([&] { tree.discover(a, allocate); });
    CHECK(tree.node_count() == 0 && allocated == 1);
}

void rejects_tree(const TraversalNode& root, const Format& f) {
    std::ostringstream out;
    out << "prefix";
    bool rejected = false;
    try {
        write_tree(out, root, f);
    } catch (const Error&) {
        rejected = true;
    }
    CHECK(rejected && out.str() == "prefix");
}

void check_topologies(const Format& f) {
    TraversalNode root;
    auto a = std::make_shared<TraversalNode>();
    auto b = std::make_shared<TraversalNode>();
    // Equal values are not equal identities. Repeated visits to a are aliases.
    root.children = {a, a, b, nullptr};
    root.borrowed = b.get();
    root.weak = a;
    a->borrowed = &root;
    std::stringstream out;
    write_graph(out, root, f);
    auto graph = read_graph(out, f);
    auto& r = dynamic_cast<TraversalNode&>(graph.root());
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
        auto expired = std::make_shared<TraversalNode>();
        root.weak = expired;
    }
    std::stringstream tree;
    write_tree(tree, root, f);
    auto copy = read_tree(tree, f);
    auto& t = dynamic_cast<TraversalNode&>(*copy);
    CHECK(t.children.size() == 3 && t.children[0] != t.children[1] && !t.children[2]);
    CHECK(t.children[0]->value == t.children[1]->value && t.weak.expired());
    const CObject* roots[]{&root, a.get()};
    bool rejected = false;
    try {
        (void)encode_tree_section(roots, f);
    } catch (const Error&) {
        rejected = true;
    }
    CHECK(rejected); // identity tracking spans all roots
}

// The first serialized relationship need not own the target. Keep the native
// population alive even when a target has no owning property at all.
struct NonOwningFirst : CObject {
    TraversalNode* borrowed = nullptr;
    std::weak_ptr<TraversalNode> weak;
    std::shared_ptr<TraversalNode> owned;
    LO6RS_DECLARE_CLASS(NonOwningFirst, CObject);
};
LO6RS_BEGIN_CLASS(NonOwningFirst, "Non Owning First")
LO6RS_PROPERTY(borrowed, "Borrowed", object_pointer_type<TraversalNode>());
LO6RS_PROPERTY(weak, "Weak", weak_object_type<TraversalNode>());
LO6RS_PROPERTY(owned, "Owned", shared_object_type<TraversalNode>());
LO6RS_END_CLASS()

template <class F> void check_direct_bindings() {
    auto target = std::make_shared<TraversalNode>();
    TraversalNode stack;
    Context context;
    context.bind("shared", *target);
    context.bind("stack", stack);
    Context readonly;
    readonly.bind("const", std::as_const(*target));
    auto token = [&](std::string_view id) {
        std::stringstream bytes;
        lo6rs::serialization::detail::write_object_identity<F>(bytes, std::string(id), context);
        return bytes;
    };
    auto raw = token("stack");
    CHECK((Codec<TraversalNode*, F>::read(raw, context) == &stack));
    auto shared = token("shared");
    CHECK((Codec<std::shared_ptr<TraversalNode>, F>::read(shared, context) == target));
    auto weak = token("shared");
    CHECK((Codec<std::weak_ptr<TraversalNode>, F>::read(weak, context).lock() == target));
    auto const_raw = token("const");
    CHECK((Codec<const TraversalNode*, F>::read(const_raw, readonly) == target.get()));
    auto const_shared = token("const");
    CHECK((Codec<std::shared_ptr<const TraversalNode>, F>::read(const_shared, readonly) == target));
    auto wrong_const = token("const");
    rejects([&] { (void)Codec<TraversalNode*, F>::read(wrong_const, readonly); });
    auto wrong_owner = token("stack");
    rejects([&] { (void)Codec<std::shared_ptr<TraversalNode>, F>::read(wrong_owner, context); });
    auto wrong_weak = token("stack");
    rejects([&] { (void)Codec<std::weak_ptr<TraversalNode>, F>::read(wrong_weak, context); });
    auto missing = token("missing");
    rejects([&] { (void)Codec<TraversalNode*, F>::read(missing, context); });
}
void check_nonowning_first(const Format& f) {
    auto target = std::make_shared<TraversalNode>();
    for (auto first : {ObjectEdgeKind::borrowed, ObjectEdgeKind::weak}) {
        NonOwningFirst root;
        if (first == ObjectEdgeKind::borrowed)
            root.borrowed = target.get();
        root.weak = target;
        root.owned = target;
        std::stringstream bytes;
        write_graph(bytes, root, f);
        std::shared_ptr<NonOwningFirst> copy;
        {
            auto graph = read_graph(bytes, f);
            CHECK(graph.size() == 2);
            copy = std::dynamic_pointer_cast<NonOwningFirst>(graph.shared_root());
            CHECK(copy && copy->owned && copy->weak.lock() == copy->owned);
            CHECK(copy->borrowed == (root.borrowed ? copy->owned.get() : nullptr));
            CHECK(copy->owned == graph.shared_at(1));
        }
        CHECK(copy->weak.lock() == copy->owned); // ownership survives the document
        copy->borrowed = nullptr;
        copy->owned.reset();
        CHECK(copy->weak.expired());
    }
    NonOwningFirst root;
    root.weak = target;
    std::stringstream bytes;
    write_graph(bytes, root, f);
    std::shared_ptr<NonOwningFirst> copy;
    {
        auto graph = read_graph(bytes, f);
        copy = std::dynamic_pointer_cast<NonOwningFirst>(graph.shared_root());
        CHECK(copy && !copy->owned && copy->weak.lock() == graph.shared_at(1));
    }
    CHECK(copy->weak.expired()); // the graph population was its only owner
}

int main() {
    try {
        check_encounter_state();
        check_direct_bindings<Text>();
        check_direct_bindings<Binary>();
        check_direct_bindings<Wire>();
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
