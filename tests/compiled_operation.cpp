/** @file
 * @brief Compiled document preflight and one graph-plan decision per operation.
 */
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct OperationNode : CObject {
    int value = 12;
    std::shared_ptr<OperationNode> child;
    LO6RS_DECLARE_CLASS(OperationNode, CObject);
};
LO6RS_BEGIN_CLASS(OperationNode, "Operation Node")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_PROPERTY(child, "Child", shared_object_type<OperationNode>());
LO6RS_END_CLASS()

struct CountingEnvelope final : CStreamGraphEnvelopeCodec {
    std::shared_ptr<const CStreamGraphEnvelopeCodec> inner = table_graph_envelope();
    mutable int queries = 0;
    StreamGraphBodyMode mode = StreamGraphBodyMode::STREAMED;
    StreamRepresentation representation() const noexcept override {
        return inner->representation();
    }
    StreamGraphBodyMode bodyMode() const noexcept override {
        ++queries;
        return mode;
    }
    void write(std::ostream& out, std::span<const CInlineGraphRecord> records, const CFormat& f,
               const CContext& c) const override {
        inner->write(out, records, f, c);
    }
    memory::Vector<CInlineGraphRecord> read(std::istream& in, const CFormat& f,
                                           const CContext& c) const override {
        return inner->read(in, f, c);
    }
    void finishBody(std::istream& in, const CFormat& f, const CContext& c) const override {
        inner->finishBody(in, f, c);
    }
    void finish(std::istream& in, const CFormat& f, const CContext& c) const override {
        inner->finish(in, f, c);
    }
};

template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CError&) {
        return;
    }
    throw std::runtime_error("expected serialization error");
}

static void invalid_plan_before_transport() {
    OperationNode root;
    const auto& f = default_binary_format();
    std::ostringstream out;
    f.write_graph(out, root);
    std::istringstream in(out.str() + "next document");
    CContext bad;
    bad.m_objectIdentity = ObjectIdentityEncoding::FORMAT_DEFINED;
    rejects([&] { (void)f.read_graph_strict(in, bad); });
    CHECK(in.tellg() == 0);
    auto graph = f.read_graph_strict(in);
    CHECK(graph.size() == 1 && static_cast<OperationNode&>(graph.root()).value == 12);
    std::string suffix;
    std::getline(in, suffix);
    CHECK(suffix == "next document");
}

static void component_plan_once() {
    OperationNode root;
    root.child = std::make_shared<OperationNode>();
    auto envelope = std::make_shared<CountingEnvelope>();
    auto config = CBinaryConfiguration::dictionary();
    config.m_revision = 2;
    config.m_pGraphEnvelope = envelope;
    CCompiledBinaryFormat f(config);
    auto before = envelope->queries;
    CContext caller;
    caller.m_formatState = 123;
    std::ostringstream out;
    f.write_graph(out, root, caller);
    CHECK(envelope->queries == before + 1);
    std::istringstream in(out.str());
    auto graph = f.read_graph_strict(in, caller);
    CHECK(envelope->queries == before + 2 && graph.size() == 2);
    std::ostringstream again;
    f.write_graph(again, graph, caller);
    CHECK(envelope->queries == before + 3 && again.str() == out.str());
    CHECK(!caller.hasRepresentationServices() && !caller.hasTraversalServices());
    CHECK(memory::any_cast<int>(caller.m_formatState) == 123);
    envelope->mode = static_cast<StreamGraphBodyMode>(99);
    std::istringstream invalid(out.str());
    rejects([&] { (void)f.read_graph_strict(invalid, caller); });
    CHECK(invalid.tellg() == 0 && envelope->queries == before + 4);
    std::ostringstream rejected;
    rejects([&] { f.write_graph(rejected, root, caller); });
    CHECK(rejected.str().empty() && envelope->queries == before + 5);
}
int main() try {
    invalid_plan_before_transport();
    component_plan_once();
    std::cout << "compiled document operation contract PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
