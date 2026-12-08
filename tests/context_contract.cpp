#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/graph/options.hpp>
#include <lo6rs/stream/base64.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
using namespace lo6rs::serialization::detail;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct CContextNode : CObject {
    int m_value = 5;
    std::shared_ptr<CContextNode> m_pChild;
    LO6RS_DECLARE_CLASS(CContextNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CContextNode, "ContextNode", "Context Node")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pChild, "child", "Child", shared_object_type<CContextNode>());
LO6RS_PROFILE("short", "Short", {CSerializedField{"value", "V"}});
LO6RS_END_CLASS()

static_assert(std::is_aggregate_v<CContext>);
static_assert(std::is_copy_constructible_v<CContext>);
static_assert(std::is_copy_assignable_v<CContext>);
// Aggregate initialization at an external call site must not need access to
// the opaque read state's private copy operations or its transaction data.
static_assert(std::is_default_constructible_v<CContext>);
static_assert(!std::is_copy_assignable_v<decltype(CContext::m_assetReadState)>);
static_assert(!std::is_copy_constructible_v<decltype(CContext::m_assetReadState)>);

static void default_context(const CContext& context = {}) {
    LO6RS_TEST_CHECK(context.m_maxDepth == 128);
    LO6RS_TEST_CHECK(context.compatibilityMode() == CompatibilityMode::STRICT);
    LO6RS_TEST_CHECK(!context.m_pAssetContext && context.contextualClasses().empty());
}

template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CError&) {
        return;
    }
    throw std::runtime_error("expected serialization error");
}

static void copy_and_location() {
    CContextNode a, b;
    CContext c;
    c.m_maxDepth = 3;
    c.bind("a", a);
    c.bind("b", std::as_const(b));
    c.select(CContextNode::staticClassInfo(), "short");
    c.m_unknownFields = UnknownFieldPolicy::DELEGATE;
    c.m_formatState = std::string("caller");
    auto& cls = CContextNode::staticClassInfo();
    auto& property = cls.property("value");
    auto field = c.atField({&cls, &property, &property.type(), "V", 0});
    LO6RS_TEST_CHECK(field.m_maxDepth == 3 && field.m_field.m_pOwner == &cls &&
                     field.m_field.m_name == "V");
    LO6RS_TEST_CHECK(field.m_field.m_pProperty == &property &&
                     field.m_field.m_pType == &property.type());
    auto element = field.sequenceElement();
    LO6RS_TEST_CHECK(element.m_maxDepth == 2 && element.m_field.m_sequenceDepth == 1);
    LO6RS_TEST_CHECK(element.m_field.m_pProperty == &property &&
                     field.m_field.m_sequenceDepth == 0);
    auto nested = element.nested();
    LO6RS_TEST_CHECK(nested.m_maxDepth == 1 && nested.m_field.m_sequenceDepth == 1);
    rejects([&] { (void)nested.nested(); });
    nested.m_objects.clear();
    nested.m_constObjects.clear();
    nested.m_objectIds.clear();
    nested.m_profiles.clear();
    nested.m_formatState = std::string("nested");
    LO6RS_TEST_CHECK(c.hasIdentityBindings() && c.hasReadIdentityContext());
    LO6RS_TEST_CHECK(c.m_objects.at("a") == &a && c.m_constObjects.at("b") == &b);
    LO6RS_TEST_CHECK(c.m_objectIds.size() == 2 && c.m_profiles.at(&cls) == "short");
    LO6RS_TEST_CHECK(memory::any_cast<std::string>(c.m_formatState) == "caller");
    LO6RS_TEST_CHECK(c.m_field.m_pOwner == nullptr && c.m_maxDepth == 3 &&
                     c.requestsUnknownRecovery());
    LO6RS_TEST_CHECK(!c.hasTraversalServices() && !c.hasRepresentationServices());
    auto scoped = document_read_context(c);
    LO6RS_TEST_CHECK(scoped.m_bDeferUnknownPopulation && !c.m_bDeferUnknownPopulation);
    auto shared_ptr = std::make_shared<int>(1);
    c.m_formatState = shared_ptr;
    ++*memory::any_cast<std::shared_ptr<int>>(c.nested().m_formatState);
    LO6RS_TEST_CHECK(*shared_ptr == 2);
}

struct CInvalidEnvelope : CStreamGraphEnvelopeAccess {
    StreamGraphBodyMode bodyMode() const noexcept override {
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
    LO6RS_TEST_CHECK(text.inlineDefinitions() && text.stagedBodies() &&
                     !text.budgetsExplicitTableIds());
    for (auto f_ptr : {&format<CBinary>(), &format<CWire>()}) {
        auto plan = graph_plan(*f_ptr, c);
        LO6RS_TEST_CHECK(plan.m_envelope == GraphEnvelope::POSITIONAL_TABLE &&
                         !plan.stagedBodies());
        LO6RS_TEST_CHECK(plan.m_identity == ObjectIdentityEncoding::SEQUENTIAL);
    }
    c.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
    LO6RS_TEST_CHECK(graph_plan(format<CBinary>(), c).m_identity ==
                     ObjectIdentityEncoding::ADDRESS32);
    auto table_ptr = table_graph_envelope();
    c.m_pStreamGraphEnvelope = table_ptr.get();
    auto streamed = graph_plan(format<CWire>(), c);
    LO6RS_TEST_CHECK(streamed.componentEnvelope() && !streamed.stagedBodies());
    LO6RS_TEST_CHECK(streamed.m_envelope == GraphEnvelope::COMPONENT_STREAMED);
    LO6RS_TEST_CHECK(!streamed.budgetsExplicitTableIds());
    auto records_ptr =
        framed_graph_envelope(network_index32(), length_framed_field(varuint_index()));
    c.m_pStreamGraphEnvelope = records_ptr.get();
    auto staged = graph_plan(format<CBinary>(), c);
    LO6RS_TEST_CHECK(staged.m_envelope == GraphEnvelope::COMPONENT_RECORDS &&
                     staged.stagedBodies());
    LO6RS_TEST_CHECK(staged.budgetsExplicitTableIds());
    rejects([&] { (void)graph_plan(format<CText>(), c); });
    CInvalidEnvelope bad;
    c.m_pStreamGraphEnvelope = &bad;
    rejects([&] { (void)graph_plan(format<CWire>(), c); });
    c.m_pStreamGraphEnvelope = nullptr;
    c.m_objectIdentity = ObjectIdentityEncoding::FORMAT_DEFINED;
    rejects([&] { (void)graph_plan(format<CBinary>(), c); });
}

// A component's mode is a representation capability, not a per-node policy.
struct CCountingEnvelope : CStreamGraphEnvelopeAccess {
    const CStreamGraphEnvelopeAccess& m_implementation;
    mutable int m_modeQueries = 0;
    explicit CCountingEnvelope(const CStreamGraphEnvelopeAccess& envelope)
        : m_implementation(envelope) {}
    StreamGraphBodyMode bodyMode() const noexcept override {
        ++m_modeQueries;
        return m_implementation.bodyMode();
    }
    void write(std::ostream& out, std::span<const CInlineGraphRecord> records, const CFormat& f,
               const CContext& c) const override {
        m_implementation.write(out, records, f, c);
    }
    memory::Vector<CInlineGraphRecord> read(std::istream& in, const CFormat& f,
                                            const CContext& c) const override {
        return m_implementation.read(in, f, c);
    }
    void finishBody(std::istream& in, const CFormat& f, const CContext& c) const override {
        m_implementation.finishBody(in, f, c);
    }
    void finish(std::istream& in, const CFormat& f, const CContext& c) const override {
        m_implementation.finish(in, f, c);
    }
};

static void component_mode_once() {
    CContextNode root;
    root.m_pChild = std::make_shared<CContextNode>();
    for (auto component_ptr :
         {table_graph_envelope(),
          framed_graph_envelope(network_index32(), length_framed_field(varuint_index()))}) {
        CCountingEnvelope counted(*component_ptr);
        CContext c;
        c.m_pStreamGraphEnvelope = &counted;
        std::stringstream out;
        write_graph(out, root, format<CBinary>(), c);
        LO6RS_TEST_CHECK(counted.m_modeQueries == 1);
        auto graph = read_graph(out, format<CBinary>(), c);
        LO6RS_TEST_CHECK(counted.m_modeQueries == 2 && graph.size() == 2);
        std::ostringstream again;
        write_graph(again, graph, format<CBinary>(), c);
        LO6RS_TEST_CHECK(counted.m_modeQueries == 3 && again.str() == out.str());
    }
}

static void document_isolation() {
    CContextNode root;
    root.m_pChild = std::make_shared<CContextNode>();
    CContext options;
    options.m_formatState = 42;
    options.m_maxDepth = 16;
    for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::stringstream bytes;
        write_graph(bytes, root, *f_ptr, options);
        auto graph = read_graph(bytes, *f_ptr, options);
        LO6RS_TEST_CHECK(graph.size() == 2);
        std::ostringstream replay;
        write_graph(replay, graph, *f_ptr, options);
        LO6RS_TEST_CHECK(replay.str() == bytes.str());
        std::stringstream tree;
        write_tree(tree, root, *f_ptr, options);
        LO6RS_TEST_CHECK(read_tree(tree, *f_ptr, options));
        LO6RS_TEST_CHECK(!options.hasIdentityBindings() && !options.hasTraversalServices());
        LO6RS_TEST_CHECK(!options.m_bDeferUnknownPopulation && options.m_maxDepth == 16);
        LO6RS_TEST_CHECK(memory::any_cast<int>(options.m_formatState) == 42);
    }
    auto check_reentry = [&](const CContext& active) {
        std::istringstream in("unread");
        std::ostringstream out;
        rejects([&] { (void)read_graph(in, format<CBinary>(), active); });
        rejects([&] { write_graph(out, root, format<CBinary>(), active); });
        rejects([&] { (void)read_tree(in, format<CBinary>(), active); });
        rejects([&] { write_tree(out, root, format<CBinary>(), active); });
        LO6RS_TEST_CHECK(in.tellg() == 0 && out.str().empty());
    };
    auto active = options;
    active.bind("root", root);
    check_reentry(active);
    active = options;
    active.m_readObjectEdge = [](std::istream&, CObjectReadEdge, const CContext&) {
        return std::shared_ptr<CObject>{};
    };
    check_reentry(active);
    active = options;
    CInvalidEnvelope bad;
    active.m_pStreamGraphEnvelope = &bad;
    std::istringstream input("unread");
    std::ostringstream output;
    rejects([&] { (void)read_graph(input, format<CBinary>(), active); });
    rejects([&] { write_graph(output, root, format<CBinary>(), active); });
    LO6RS_TEST_CHECK(input.tellg() == 0 && output.str().empty());
    rejects([&] { default_stream_binary().writeGraph(output, root, active); });
    rejects([&] { default_stream_wire().writeGraph(output, root, active); });
    LO6RS_TEST_CHECK(output.str().empty());
}

// Configured Binary has an outer physical transport. Reentry must fail
// before it reads that transport, not merely before native reconstruction.
static void compiled_document_reentry() {
    CContextNode root;
    auto& f = default_stream_binary();
    std::ostringstream graph, tree;
    f.writeGraph(graph, root);
    f.writeTree(tree, root);
    const CObject* roots[]{&root};
    const auto forest = f.encodeTreeSection(roots);
    CContext c;
    c.bind("1", root);
    auto check = [&](const std::string& bytes, auto read) {
        std::istringstream in(bytes);
        rejects([&] { read(in); });
        LO6RS_TEST_CHECK(in.tellg() == 0);
    };
    check(graph.str(), [&](auto& in) { (void)f.readGraphStrict(in, c); });
    check(tree.str(), [&](auto& in) { (void)f.readTreeStrict(in, c); });
    check(forest, [&](auto& in) { (void)f.readTreeSectionStrict(in, forest.size(), c); });
    std::ostringstream out;
    rejects([&] { f.writeGraph(out, root, c); });
    rejects([&] { f.writeTree(out, root, c); });
    rejects([&] { (void)f.encodeTreeSection(roots, c); });
    LO6RS_TEST_CHECK(out.str().empty());
    // Direct object operations still accept external identity bindings.
    root.m_pChild = memory::make_shared<CContextNode>();
    c.bind("2", *root.m_pChild);
    const auto bytes = f.encodeObject(root, c);
    CContextNode copy;
    std::istringstream input(bytes);
    f.readObjectStrict(input, bytes.size(), copy, c);
    LO6RS_TEST_CHECK(copy.m_pChild == root.m_pChild && copy.m_value == root.m_value);
}

// A separately selected nested document must not borrow the outer transport
// or identity namespace. Contextual schema knowledge is an explicit choice.
static void nested_document_contexts() {
    CContextNode root;
    CContext parent;
    parent.m_maxDepth = 4;
    parent.m_maxGraphBytes = 4096;
    parent.m_maxString = 128;
    parent.m_maxCollection = 32;
    parent.m_maxBlobBytes = 64;
    parent.bind("outer", root);
    parent.select(CContextNode::staticClassInfo(), "short");
    parent.m_formatState = 7;
    parent.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
    CInvalidEnvelope envelope;
    parent.m_pStreamGraphEnvelope = &envelope;
    parent.m_discoverObject = [](const CObject&) { return std::string("outer"); };
    parent.m_bDeferUnknownPopulation = true;
    parent.m_bRequireOriginalGraphForOpaque = true;
    auto child = parent.nestedDocumentInheritingKnowledge();
    LO6RS_TEST_CHECK(!child.hasIdentityBindings() && !child.hasTraversalServices() &&
                     !child.hasRepresentationServices() && !child.m_formatState.has_value());
    LO6RS_TEST_CHECK(child.m_maxDepth == 3 && child.m_profiles == parent.m_profiles &&
                     child.m_objectIdentity == ObjectIdentityEncoding::SEQUENTIAL &&
                     !child.m_bDeferUnknownPopulation && !child.m_bRequireOriginalGraphForOpaque);
    auto isolated = parent.nestedDocumentIsolated();
    LO6RS_TEST_CHECK(isolated.m_profiles.empty() && isolated.m_maxDepth == 3 &&
                     isolated.m_maxGraphBytes == 4096 && isolated.m_maxString == 128 &&
                     isolated.m_maxCollection == 32 && isolated.m_maxBlobBytes == 64);
    CContext smaller;
    smaller.m_maxDepth = 2;
    smaller.m_maxGraphBytes = 256;
    LO6RS_TEST_CHECK(parent.nestedDocumentIsolated(smaller).m_maxDepth == 2 &&
                     parent.nestedDocumentIsolated(smaller).m_maxGraphBytes == 256);
    rejects([&] { (void)parent.nestedDocumentIsolated(parent); });
    auto exhausted = parent;
    exhausted.m_maxDepth = 1;
    rejects([&] { (void)exhausted.nestedDocumentInheritingKnowledge(); });
    rejects([&] { (void)exhausted.nestedDocumentIsolated(); });
    const auto frame_ptr = base64_field(quoted_field());
    const auto& binary = default_stream_binary();
    std::ostringstream out;
    frame_ptr->write(out, parent, [&](std::ostream& payload) {
        binary.writeGraph(payload, root, child);
    });
    std::istringstream in(out.str() + "next");
    frame_ptr->read(in, parent, [&](std::istream& payload) {
        auto result = binary.readGraphStrict(payload, parent.nestedDocumentInheritingKnowledge());
        LO6RS_TEST_CHECK(dynamic_cast<const CContextNode&>(result.root()).m_value == 5);
    });
    LO6RS_TEST_CHECK(in.peek() == 'n' && parent.hasIdentityBindings() &&
                     parent.hasRepresentationServices() && parent.hasTraversalServices());
    // Inherited reads participate in the enclosing asset transaction.
    CContext options;
    auto asset_ptr = std::make_shared<CAssetContext>(CompatibilityMode::STRICT,
                                                     CompatibilityMode::TRANSLATED);
    options.m_pAssetContext = asset_ptr;
    rejects([&] {
        CAssetReadScope scope(options);
        auto inherited = scope.options().nestedDocumentInheritingKnowledge();
        inherited.transitionCompatibility(CompatibilityMode::TRANSLATED);
        LO6RS_TEST_CHECK(scope.options().compatibilityMode() == CompatibilityMode::TRANSLATED);
        LO6RS_TEST_CHECK(!scope.options().nestedDocumentIsolated().m_pAssetContext);
        rejects([&] { (void)scope.options().nestedDocumentIsolated(options); });
        throw CError("outer document rejected");
    });
    LO6RS_TEST_CHECK(asset_ptr->mode() == CompatibilityMode::STRICT);
    {
        CAssetReadScope scope(options);
        scope.options().nestedDocumentInheritingKnowledge().transitionCompatibility(
            CompatibilityMode::TRANSLATED);
        scope.commit();
    }
    LO6RS_TEST_CHECK(asset_ptr->mode() == CompatibilityMode::TRANSLATED);
}

int main() try {
    default_context();
    default_context(CContext{});
    copy_and_location();
    graph_plans();
    component_mode_once();
    document_isolation();
    compiled_document_reentry();
    nested_document_contexts();
    std::cout << "context and graph plan contract PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
