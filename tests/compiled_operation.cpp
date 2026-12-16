/** @file
 * @brief Compiled document preflight and one graph-plan decision per operation.
 */
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct COperationNode : CObject {
    int m_value = 12;
    std::shared_ptr<COperationNode> m_pChild;
    LO6RS_DECLARE_CLASS(COperationNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(COperationNode, "OperationNode", "Operation Node")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pChild, "child", "Child", shared_object_type<COperationNode>());
LO6RS_END_CLASS()

struct CCountingEnvelope final : CStreamGraphEnvelopeCodec {
    std::shared_ptr<const CStreamGraphEnvelopeCodec> m_pInner = table_graph_envelope();
    mutable int m_queries = 0;
    StreamGraphBodyMode m_mode = StreamGraphBodyMode::STREAMED;
    StreamRepresentation representation() const noexcept override {
        return m_pInner->representation();
    }
    StreamGraphBodyMode bodyMode() const noexcept override {
        ++m_queries;
        return m_mode;
    }
    void write(std::ostream& out, std::span<const CInlineGraphRecord> records, const CFormat& f,
               const CContext& c) const override {
        m_pInner->write(out, records, f, c);
    }
    CResult<memory::Vector<CInlineGraphRecord>>
    readImpl(std::istream& in, const CFormat& f, const CContext& c,
             CCallStackDebugContext& ctx) const override {
        return m_pInner->readImpl(in, f, c, ctx);
    }
    CResult<std::monostate> finishBodyImpl(std::istream& in, const CFormat& f, const CContext& c,
                                           CCallStackDebugContext& ctx) const override {
        return m_pInner->finishBodyImpl(in, f, c, ctx);
    }
    CResult<std::monostate> finishImpl(std::istream& in, const CFormat& f, const CContext& c,
                                       CCallStackDebugContext& ctx) const override {
        return m_pInner->finishImpl(in, f, c, ctx);
    }
};

template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected serialization error");
}

static void invalid_plan_before_transport() {
    COperationNode root;
    const auto& f = default_binary_format();
    std::ostringstream out;
    f.writeGraph(out, root);
    std::istringstream in(out.str() + "next document");
    CContext bad;
    bad.identityEncoding() = ObjectIdentityEncoding::FORMAT_DEFINED;
    rejects([&] { (void)f.readGraphStrict(in, bad); });
    LO6RS_TEST_CHECK(in.tellg() == 0);
    auto graph = f.readGraphStrict(in);
    LO6RS_TEST_CHECK(graph.size() == 1 && static_cast<COperationNode&>(graph.root()).m_value == 12);
    std::string suffix;
    std::getline(in, suffix);
    LO6RS_TEST_CHECK(suffix == "next document");
}

static void component_plan_once() {
    COperationNode root;
    root.m_pChild = std::make_shared<COperationNode>();
    auto envelope_ptr = std::make_shared<CCountingEnvelope>();
    auto config = CBinaryConfiguration::dictionary();
    config.m_revision = 2;
    config.m_pGraphEnvelope = envelope_ptr;
    CCompiledBinaryFormat f(config);
    auto before = envelope_ptr->m_queries;
    CContext caller;
    caller.formatState() = 123;
    std::ostringstream out;
    f.writeGraph(out, root, caller);
    LO6RS_TEST_CHECK(envelope_ptr->m_queries == before + 1);
    std::istringstream in(out.str());
    auto graph = f.readGraphStrict(in, caller);
    LO6RS_TEST_CHECK(envelope_ptr->m_queries == before + 2 && graph.size() == 2);
    std::ostringstream again;
    f.writeGraph(again, graph, caller);
    LO6RS_TEST_CHECK(envelope_ptr->m_queries == before + 3 && again.str() == out.str());
    LO6RS_TEST_CHECK(!caller.hasRepresentationServices() && !caller.hasTraversalServices());
    LO6RS_TEST_CHECK(memory::any_cast<int>(caller.formatState()) == 123);
    envelope_ptr->m_mode = static_cast<StreamGraphBodyMode>(99);
    std::istringstream invalid(out.str());
    rejects([&] { (void)f.readGraphStrict(invalid, caller); });
    LO6RS_TEST_CHECK(invalid.tellg() == 0 && envelope_ptr->m_queries == before + 4);
    std::ostringstream rejected;
    rejects([&] { f.writeGraph(rejected, root, caller); });
    LO6RS_TEST_CHECK(rejected.str().empty() && envelope_ptr->m_queries == before + 5);
}
int main() try {
    invalid_plan_before_transport();
    component_plan_once();
    std::cout << "compiled document operation contract PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
