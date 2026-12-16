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

// Reusable options cannot be reconstructed from a live operation context.
static_assert(!std::is_aggregate_v<CContext>);
static_assert(std::is_copy_constructible_v<CContext>);
static_assert(std::is_copy_assignable_v<CContext>);
static_assert(std::is_default_constructible_v<CContext>);
static_assert(std::is_convertible_v<CSerializationOptions, CContext>);
static_assert(!std::is_constructible_v<CSerializationOptions, CContext>);
template <class T>
concept HasOldDepth = requires(T t) { t.m_maxDepth; };
template <class T>
concept HasOldEdge = requires(T t) { t.m_readObjectEdge; };
template <class T>
concept HasAssetReadState = requires(T t) { t.m_assetReadState; };
template <class T>
concept CanIsolate = requires(const CContext& c, const T& t) { c.nestedDocumentIsolated(t); };
static_assert(!HasOldDepth<CContext> && !HasOldDepth<CSerializationOptions>);
static_assert(!HasOldEdge<CContext> && !HasOldEdge<CSerializationOptions>);
static_assert(!HasAssetReadState<CContext> && !HasAssetReadState<CSerializationOptions>);
static_assert(!CanIsolate<CContext> && CanIsolate<CSerializationOptions>);
static_assert(!std::is_constructible_v<CAssetReadScope, CSerializationOptions>);
static_assert(!std::is_constructible_v<CAssetReadScope, CContext&&>);

static void default_context(const CContext& context = {}) {
    LO6RS_TEST_CHECK(context.limits().m_maxDepth == 128);
    LO6RS_TEST_CHECK(context.compatibilityMode() == CompatibilityMode::STRICT);
    LO6RS_TEST_CHECK(!context.knowledge().m_pAssetContext && context.contextualClasses().empty());
}

template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected serialization error");
}

static void copy_and_location() {
    CContextNode a, b;
    CContext c;
    c.limits().m_maxDepth = 3;
    c.bind("a", a);
    c.bind("b", std::as_const(b));
    c.select(CContextNode::GetStaticClassInfo(), "short");
    c.policy().m_unknownFields = UnknownFieldPolicy::DELEGATE;
    c.formatState() = std::string("caller");
    auto& cls = CContextNode::GetStaticClassInfo();
    auto& property = cls.property("value");
    auto field = c.atField({&cls, &property, &property.type(), "V", 0});
    LO6RS_TEST_CHECK(field.limits().m_maxDepth == 3 && field.field().m_pOwner == &cls &&
                     field.field().m_name == "V");
    LO6RS_TEST_CHECK(field.field().m_pProperty == &property &&
                     field.field().m_pType == &property.type());
    auto element = field.sequenceElement();
    LO6RS_TEST_CHECK(element.limits().m_maxDepth == 2 && element.field().m_sequenceDepth == 1);
    LO6RS_TEST_CHECK(element.field().m_pProperty == &property &&
                     field.field().m_sequenceDepth == 0);
    auto nested = element.nested();
    LO6RS_TEST_CHECK(nested.limits().m_maxDepth == 1 && nested.field().m_sequenceDepth == 1);
    rejects([&] { (void)nested.nested(); });
    nested.bindings().m_objects.clear();
    nested.bindings().m_constObjects.clear();
    nested.bindings().m_objectIds.clear();
    nested.knowledge().m_profiles.clear();
    nested.formatState() = std::string("nested");
    LO6RS_TEST_CHECK(c.hasIdentityBindings() && c.hasReadIdentityContext());
    LO6RS_TEST_CHECK(c.bindings().m_objects.at("a") == &a &&
                     c.bindings().m_constObjects.at("b") == &b);
    LO6RS_TEST_CHECK(c.bindings().m_objectIds.size() == 2 &&
                     c.knowledge().m_profiles.at(CClassReference(&cls)) == "short");
    LO6RS_TEST_CHECK(c.knowledge().m_profiles.begin()->first.accessor() ==
                     &CContextNode::GetStaticClassInfo);
    LO6RS_TEST_CHECK(memory::any_cast<std::string>(c.formatState()) == "caller");
    LO6RS_TEST_CHECK(c.field().m_pOwner == nullptr && c.limits().m_maxDepth == 3 &&
                     c.requestsUnknownRecovery());
    LO6RS_TEST_CHECK(!c.hasTraversalServices() && !c.hasRepresentationServices());
    auto scoped = document_read_context(c);
    LO6RS_TEST_CHECK(context_execution(scoped).m_bDeferUnknownPopulation &&
                     !context_execution(c).m_bDeferUnknownPopulation);
    auto shared_ptr = std::make_shared<int>(1);
    c.formatState() = shared_ptr;
    ++*memory::any_cast<std::shared_ptr<int>>(c.nested().formatState());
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
    CResult<memory::Vector<CInlineGraphRecord>> readImpl(std::istream&, const CFormat&,
                                                         const CContext&,
                                                         CCallStackDebugContext&) const override {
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
    c.identityEncoding() = ObjectIdentityEncoding::ADDRESS32;
    LO6RS_TEST_CHECK(graph_plan(format<CBinary>(), c).m_identity ==
                     ObjectIdentityEncoding::ADDRESS32);
    auto table_ptr = table_graph_envelope();
    context_execution(c).m_pStreamGraphEnvelope = table_ptr.get();
    auto streamed = graph_plan(format<CWire>(), c);
    LO6RS_TEST_CHECK(streamed.componentEnvelope() && !streamed.stagedBodies());
    LO6RS_TEST_CHECK(streamed.m_envelope == GraphEnvelope::COMPONENT_STREAMED);
    LO6RS_TEST_CHECK(!streamed.budgetsExplicitTableIds());
    auto records_ptr =
        framed_graph_envelope(network_index32(), length_framed_field(varuint_index()));
    context_execution(c).m_pStreamGraphEnvelope = records_ptr.get();
    auto staged = graph_plan(format<CBinary>(), c);
    LO6RS_TEST_CHECK(staged.m_envelope == GraphEnvelope::COMPONENT_RECORDS &&
                     staged.stagedBodies());
    LO6RS_TEST_CHECK(staged.budgetsExplicitTableIds());
    rejects([&] { (void)graph_plan(format<CText>(), c); });
    CInvalidEnvelope bad;
    context_execution(c).m_pStreamGraphEnvelope = &bad;
    rejects([&] { (void)graph_plan(format<CWire>(), c); });
    context_execution(c).m_pStreamGraphEnvelope = nullptr;
    c.identityEncoding() = ObjectIdentityEncoding::FORMAT_DEFINED;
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
    CResult<memory::Vector<CInlineGraphRecord>>
    readImpl(std::istream& in, const CFormat& f, const CContext& c,
             CCallStackDebugContext& ctx) const override {
        return m_implementation.readImpl(in, f, c, ctx);
    }
    CResult<std::monostate> finishBodyImpl(std::istream& in, const CFormat& f, const CContext& c,
                                           CCallStackDebugContext& ctx) const override {
        return m_implementation.finishBodyImpl(in, f, c, ctx);
    }
    CResult<std::monostate> finishImpl(std::istream& in, const CFormat& f, const CContext& c,
                                       CCallStackDebugContext& ctx) const override {
        return m_implementation.finishImpl(in, f, c, ctx);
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
        context_execution(c).m_pStreamGraphEnvelope = &counted;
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
    options.formatState() = 42;
    options.limits().m_maxDepth = 16;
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
        LO6RS_TEST_CHECK(!context_execution(options).m_bDeferUnknownPopulation &&
                         options.limits().m_maxDepth == 16);
        LO6RS_TEST_CHECK(memory::any_cast<int>(options.formatState()) == 42);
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
    context_execution(active).m_readObjectEdge =
        [](std::istream&, CObjectReadEdge, const CContext&) { return std::shared_ptr<CObject>{}; };
    check_reentry(active);
    active = options;
    CInvalidEnvelope bad;
    context_execution(active).m_pStreamGraphEnvelope = &bad;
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
    parent.limits().m_maxDepth = 4;
    parent.limits().m_maxGraphBytes = 4096;
    parent.limits().m_maxString = 128;
    parent.limits().m_maxCollection = 32;
    parent.limits().m_maxBlobBytes = 64;
    parent.bind("outer", root);
    parent.select(CContextNode::GetStaticClassInfo(), "short");
    const auto& cls = CContextNode::GetStaticClassInfo();
    const auto& property = cls.property("value");
    parent = parent.atField({&cls, &property, &property.type(), "V", 1});
    parent.formatState() = 7;
    parent.identityEncoding() = ObjectIdentityEncoding::ADDRESS32;
    CInvalidEnvelope envelope;
    context_execution(parent).m_pStreamGraphEnvelope = &envelope;
    parent.bindings().m_discoverObject = [](const CObject&) { return std::string("outer"); };
    context_execution(parent).m_observeObjectLayout = [](const CObject&, const CContext&) {};
    context_execution(parent).m_bDeferUnknownPopulation = true;
    context_execution(parent).m_bRequireOriginalGraphForOpaque = true;
    auto child = parent.nestedDocumentInheritingKnowledge();
    LO6RS_TEST_CHECK(!child.hasIdentityBindings() && !child.hasTraversalServices() &&
                     !child.hasRepresentationServices() && !child.formatState().has_value());
    LO6RS_TEST_CHECK(child.limits().m_maxDepth == 3 &&
                     child.knowledge().m_profiles == parent.knowledge().m_profiles &&
                     child.identityEncoding() == ObjectIdentityEncoding::SEQUENTIAL &&
                     !context_execution(child).m_bDeferUnknownPopulation &&
                     !context_execution(child).m_bRequireOriginalGraphForOpaque);
    LO6RS_TEST_CHECK(!child.field().m_pOwner && child.field().m_sequenceDepth == 0 &&
                     !context_execution(child).m_observeObjectLayout);
    auto isolated = parent.nestedDocumentIsolated();
    LO6RS_TEST_CHECK(!isolated.field().m_pOwner && isolated.field().m_sequenceDepth == 0 &&
                     !context_execution(isolated).m_observeObjectLayout);
    LO6RS_TEST_CHECK(
        isolated.knowledge().m_profiles.empty() && isolated.limits().m_maxDepth == 3 &&
        isolated.limits().m_maxGraphBytes == 4096 && isolated.limits().m_maxString == 128 &&
        isolated.limits().m_maxCollection == 32 && isolated.limits().m_maxBlobBytes == 64);
    CSerializationOptions smaller;
    smaller.limits().m_maxDepth = 2;
    smaller.limits().m_maxGraphBytes = 256;
    LO6RS_TEST_CHECK(parent.nestedDocumentIsolated(smaller).limits().m_maxDepth == 2 &&
                     parent.nestedDocumentIsolated(smaller).limits().m_maxGraphBytes == 256);
    CSerializationOptions bound;
    bound.bind("outer", root);
    rejects([&] { (void)parent.nestedDocumentIsolated(bound); });
    auto exhausted = parent;
    exhausted.limits().m_maxDepth = 1;
    rejects([&] { (void)exhausted.nestedDocumentInheritingKnowledge(); });
    rejects([&] { (void)exhausted.nestedDocumentIsolated(); });
    const auto frame_ptr = base64_field(quoted_field());
    const auto& binary = default_stream_binary();
    std::ostringstream out;
    frame_ptr->write(out, parent,
                     [&](std::ostream& payload) { binary.writeGraph(payload, root, child); });
    std::istringstream in(out.str() + "next");
    frame_ptr->read(in, parent, [&](std::istream& payload) {
        auto result = binary.readGraphStrict(payload, parent.nestedDocumentInheritingKnowledge());
        LO6RS_TEST_CHECK(dynamic_cast<const CContextNode&>(result.root()).m_value == 5);
    });
    LO6RS_TEST_CHECK(in.peek() == 'n' && parent.hasIdentityBindings() &&
                     parent.hasRepresentationServices() && parent.hasTraversalServices());
    // Inherited reads participate in the enclosing asset transaction.
    CSerializationOptions options;
    auto asset_ptr =
        std::make_shared<CAssetContext>(CompatibilityMode::STRICT, CompatibilityMode::TRANSLATED);
    options.setAssetContext(asset_ptr);
    CContext context(options);
    std::optional<CContext> expired;
    rejects([&] {
        CAssetReadScope scope(context);
        auto inherited = scope.options().nestedDocumentInheritingKnowledge();
        expired = inherited;
        inherited.transitionCompatibility(CompatibilityMode::TRANSLATED);
        LO6RS_TEST_CHECK(scope.options().compatibilityMode() == CompatibilityMode::TRANSLATED);
        LO6RS_TEST_CHECK(!scope.options().nestedDocumentIsolated().knowledge().m_pAssetContext);
        rejects([&] { (void)scope.options().nestedDocumentIsolated(options); });
        throw CLegacyException("outer document rejected");
    });
    LO6RS_TEST_CHECK(asset_ptr->mode() == CompatibilityMode::STRICT);
    LO6RS_TEST_CHECK(expired && !expired->hasActiveAssetRead());
    rejects([&] { expired->transitionCompatibility(CompatibilityMode::TRANSLATED); });
    rejects([&] { (void)expired->nestedDocumentInheritingKnowledge(); });
    rejects([&] { CAssetReadScope scope(*expired); });
    {
        CAssetReadScope scope(context);
        scope.options().nestedDocumentInheritingKnowledge().transitionCompatibility(
            CompatibilityMode::TRANSLATED);
        scope.commit();
    }
    LO6RS_TEST_CHECK(asset_ptr->mode() == CompatibilityMode::TRANSLATED);
}

int main() try {
    default_context();
    default_context(CContext{});
    default_context(CSerializationOptions{});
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
