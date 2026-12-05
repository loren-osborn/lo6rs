#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/graph/options.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
using namespace lo6rs::serialization::detail;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct ContextNode : CObject {
    int value = 5;
    std::shared_ptr<ContextNode> child;
    LO6RS_DECLARE_CLASS(ContextNode, CObject);
};
LO6RS_BEGIN_CLASS(ContextNode, "Context Node")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_PROPERTY(child, "Child", shared_object_type<ContextNode>());
LO6RS_PROFILE("short", "Short", {CSerializedField{"value", "V"}});
LO6RS_END_CLASS()

static_assert(std::is_aggregate_v<CContext>);

template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CError&) {
        return;
    }
    throw std::runtime_error("expected serialization error");
}

static void copy_and_location() {
    ContextNode a, b;
    CContext c;
    c.max_depth = 3;
    c.bind("a", a);
    c.bind("b", std::as_const(b));
    c.select(ContextNode::staticClassInfo(), "short");
    c.unknown_fields = UnknownFieldPolicy::DELEGATE;
    c.format_state = std::string("caller");
    auto& cls = ContextNode::staticClassInfo();
    auto& property = cls.property("value");
    auto field = c.at_field({&cls, &property, &property.type(), "V", 0});
    CHECK(field.max_depth == 3 && field.field.owner == &cls && field.field.name == "V");
    CHECK(field.field.property == &property && field.field.type == &property.type());
    auto element = field.sequence_element();
    CHECK(element.max_depth == 2 && element.field.sequence_depth == 1);
    CHECK(element.field.property == &property && field.field.sequence_depth == 0);
    auto nested = element.nested();
    CHECK(nested.max_depth == 1 && nested.field.sequence_depth == 1);
    rejects([&] { (void)nested.nested(); });
    nested.objects.clear();
    nested.const_objects.clear();
    nested.object_ids.clear();
    nested.profiles.clear();
    nested.format_state = std::string("nested");
    CHECK(c.has_identity_bindings() && c.has_read_identity_context());
    CHECK(c.objects.at("a") == &a && c.const_objects.at("b") == &b);
    CHECK(c.object_ids.size() == 2 && c.profiles.at(&cls) == "short");
    CHECK(memory::any_cast<std::string>(c.format_state) == "caller");
    CHECK(c.field.owner == nullptr && c.max_depth == 3 && c.requests_unknown_recovery());
    CHECK(!c.has_traversal_services() && !c.has_representation_services());
    auto scoped = document_read_context(c);
    CHECK(scoped.defer_unknown_population && !c.defer_unknown_population);
    auto shared = std::make_shared<int>(1);
    c.format_state = shared;
    ++*memory::any_cast<std::shared_ptr<int>>(c.nested().format_state);
    CHECK(*shared == 2);
}

struct InvalidEnvelope : CStreamGraphEnvelopeAccess {
    StreamGraphBodyMode body_mode() const noexcept override {
        return static_cast<StreamGraphBodyMode>(99);
    }
    void write(std::ostream&, std::span<const CInlineGraphRecord>, const CFormat&,
               const CContext&) const override {
        throw std::logic_error("unexpected envelope write");
    }
    memory::Vector<CInlineGraphRecord> read(std::istream&, const CFormat&,
                                           const CContext&) const override {
        throw std::logic_error("unexpected envelope read");
    }
};

static void graph_plans() {
    CContext c;
    auto text = graph_plan(format<CText>(), c);
    CHECK(text.inline_definitions() && text.staged_bodies() && !text.budgets_explicit_table_ids());
    for (auto f : {&format<CBinary>(), &format<CWire>()}) {
        auto plan = graph_plan(*f, c);
        CHECK(plan.envelope == GraphEnvelope::POSITIONAL_TABLE && !plan.staged_bodies());
        CHECK(plan.identity == ObjectIdentityEncoding::SEQUENTIAL);
    }
    c.object_identity = ObjectIdentityEncoding::ADDRESS32;
    CHECK(graph_plan(format<CBinary>(), c).identity == ObjectIdentityEncoding::ADDRESS32);
    auto table = table_graph_envelope();
    c.stream_graph_envelope = table.get();
    auto streamed = graph_plan(format<CWire>(), c);
    CHECK(streamed.component_envelope() && !streamed.staged_bodies());
    CHECK(streamed.envelope == GraphEnvelope::COMPONENT_STREAMED);
    CHECK(!streamed.budgets_explicit_table_ids());
    auto records = framed_graph_envelope(network_index32(), length_framed_field(varuint_index()));
    c.stream_graph_envelope = records.get();
    auto staged = graph_plan(format<CBinary>(), c);
    CHECK(staged.envelope == GraphEnvelope::COMPONENT_RECORDS && staged.staged_bodies());
    CHECK(staged.budgets_explicit_table_ids());
    rejects([&] { (void)graph_plan(format<CText>(), c); });
    InvalidEnvelope bad;
    c.stream_graph_envelope = &bad;
    rejects([&] { (void)graph_plan(format<CWire>(), c); });
    c.stream_graph_envelope = nullptr;
    c.object_identity = ObjectIdentityEncoding::FORMAT_DEFINED;
    rejects([&] { (void)graph_plan(format<CBinary>(), c); });
}

// A component's mode is a representation capability, not a per-node policy.
struct CountingEnvelope : CStreamGraphEnvelopeAccess {
    const CStreamGraphEnvelopeAccess& implementation;
    mutable int mode_queries = 0;
    explicit CountingEnvelope(const CStreamGraphEnvelopeAccess& envelope)
        : implementation(envelope) {}
    StreamGraphBodyMode body_mode() const noexcept override {
        ++mode_queries;
        return implementation.body_mode();
    }
    void write(std::ostream& out, std::span<const CInlineGraphRecord> records, const CFormat& f,
               const CContext& c) const override {
        implementation.write(out, records, f, c);
    }
    memory::Vector<CInlineGraphRecord> read(std::istream& in, const CFormat& f,
                                           const CContext& c) const override {
        return implementation.read(in, f, c);
    }
    void finish_body(std::istream& in, const CFormat& f, const CContext& c) const override {
        implementation.finish_body(in, f, c);
    }
    void finish(std::istream& in, const CFormat& f, const CContext& c) const override {
        implementation.finish(in, f, c);
    }
};

static void component_mode_once() {
    ContextNode root;
    root.child = std::make_shared<ContextNode>();
    for (auto component :
         {table_graph_envelope(),
          framed_graph_envelope(network_index32(), length_framed_field(varuint_index()))}) {
        CountingEnvelope counted(*component);
        CContext c;
        c.stream_graph_envelope = &counted;
        std::stringstream out;
        write_graph(out, root, format<CBinary>(), c);
        CHECK(counted.mode_queries == 1);
        auto graph = read_graph(out, format<CBinary>(), c);
        CHECK(counted.mode_queries == 2 && graph.size() == 2);
        std::ostringstream again;
        write_graph(again, graph, format<CBinary>(), c);
        CHECK(counted.mode_queries == 3 && again.str() == out.str());
    }
}

static void document_isolation() {
    ContextNode root;
    root.child = std::make_shared<ContextNode>();
    CContext options;
    options.format_state = 42;
    options.max_depth = 16;
    for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::stringstream bytes;
        write_graph(bytes, root, *f, options);
        auto graph = read_graph(bytes, *f, options);
        CHECK(graph.size() == 2);
        std::ostringstream replay;
        write_graph(replay, graph, *f, options);
        CHECK(replay.str() == bytes.str());
        std::stringstream tree;
        write_tree(tree, root, *f, options);
        CHECK(read_tree(tree, *f, options));
        CHECK(!options.has_identity_bindings() && !options.has_traversal_services());
        CHECK(!options.defer_unknown_population && options.max_depth == 16);
        CHECK(memory::any_cast<int>(options.format_state) == 42);
    }
    auto check_reentry = [&](const CContext& active) {
        std::istringstream in("unread");
        std::ostringstream out;
        rejects([&] { (void)read_graph(in, format<CBinary>(), active); });
        rejects([&] { write_graph(out, root, format<CBinary>(), active); });
        rejects([&] { (void)read_tree(in, format<CBinary>(), active); });
        rejects([&] { write_tree(out, root, format<CBinary>(), active); });
        CHECK(in.tellg() == 0 && out.str().empty());
    };
    auto active = options;
    active.bind("root", root);
    check_reentry(active);
    active = options;
    active.read_object_edge = [](std::istream&, CObjectReadEdge, const CContext&) {
        return std::shared_ptr<CObject>{};
    };
    check_reentry(active);
    active = options;
    InvalidEnvelope bad;
    active.stream_graph_envelope = &bad;
    std::istringstream input("unread");
    std::ostringstream output;
    rejects([&] { (void)read_graph(input, format<CBinary>(), active); });
    rejects([&] { write_graph(output, root, format<CBinary>(), active); });
    CHECK(input.tellg() == 0 && output.str().empty());
    rejects([&] { default_stream_binary().write_graph(output, root, active); });
    rejects([&] { default_stream_wire().write_graph(output, root, active); });
    CHECK(output.str().empty());
}

// Configured Binary has an outer physical transport. Reentry must fail
// before it reads that transport, not merely before native reconstruction.
static void compiled_document_reentry() {
    ContextNode root;
    auto& f = default_stream_binary();
    std::ostringstream graph, tree;
    f.write_graph(graph, root);
    f.write_tree(tree, root);
    const CObject* roots[]{&root};
    const auto forest = f.encode_tree_section(roots);
    CContext c;
    c.bind("1", root);
    auto check = [&](const std::string& bytes, auto read) {
        std::istringstream in(bytes);
        rejects([&] { read(in); });
        CHECK(in.tellg() == 0);
    };
    check(graph.str(), [&](auto& in) { (void)f.read_graph_strict(in, c); });
    check(tree.str(), [&](auto& in) { (void)f.read_tree_strict(in, c); });
    check(forest, [&](auto& in) { (void)f.read_tree_section_strict(in, forest.size(), c); });
    std::ostringstream out;
    rejects([&] { f.write_graph(out, root, c); });
    rejects([&] { f.write_tree(out, root, c); });
    rejects([&] { (void)f.encode_tree_section(roots, c); });
    CHECK(out.str().empty());
    // Direct object operations still accept external identity bindings.
    root.child = memory::make_shared<ContextNode>();
    c.bind("2", *root.child);
    const auto bytes = f.encode_object(root, c);
    ContextNode copy;
    std::istringstream input(bytes);
    f.read_object_strict(input, bytes.size(), copy, c);
    CHECK(copy.child == root.child && copy.value == root.value);
}

int main() try {
    copy_and_location();
    graph_plans();
    component_mode_once();
    document_isolation();
    compiled_document_reentry();
    std::cout << "context and graph plan contract PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
