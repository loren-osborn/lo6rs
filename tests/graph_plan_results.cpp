#include <lo6rs/graph/plan.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace graph = lo6rs::serialization::detail;
namespace {
void check(bool good, std::source_location loc = std::source_location::current()) {
    if (!good) {
        std::fprintf(stderr, "check failed at %s:%u\n", loc.file_name(), loc.line());
        std::abort();
    }
}
struct CEnvelope : CStreamGraphEnvelopeAccess {
    StreamGraphBodyMode m_mode = StreamGraphBodyMode::STAGED;
    mutable unsigned m_queries = 0;
    StreamGraphBodyMode bodyMode() const noexcept override {
        ++m_queries;
        return m_mode;
    }
#if LO6RS_HAS_EXCEPTIONS
    void write(std::ostream&, std::span<const CInlineGraphRecord>, const CFormat&,
               const CContext&) const override {
        std::abort();
    }
#endif
    CResult<memory::Vector<CInlineGraphRecord>> readImpl(std::istream&, const CFormat&,
                                                         const CContext&,
                                                         CCallStackDebugContext&) const override {
        std::abort();
    }
};
struct CTextBodies : CTextClassBodyDispatch {
    bool write(std::ostream&, const CObject&, const CContext&) const override {
        std::abort();
    }
    bool read(std::istream&, CObject&, const CContext&, const std::function<void()>&,
              const std::function<void()>&) const override {
        std::abort();
    }
};
struct CBinaryBodies : CBinaryInlineBodyDispatch {
    const CFormat& grammar() const noexcept override {
        return format<CBinary>();
    }
    bool usesSchemaDescriptions() const noexcept override {
        return true;
    }
    std::optional<CBinaryTypeLayout> describeClass(const CClassInfo&) const override {
        std::abort();
    }
    bool write(std::ostream&, const CObject&, const CContext&) const override {
        std::abort();
    }
    bool read(std::istream&, CObject&, const CContext&) const override {
        std::abort();
    }
};
} // namespace
int main() {
    CContext c;
    CCallStackDebugContext ctx;
    CEnvelope ordinary, other;
    auto plan = [&](const CFormat& f) { return graph::graph_plan_impl(f, c, &ordinary, ctx); };
    const auto text = plan(format<CText>());
    check(text.hasValue() && text.value().inlineDefinitions() && text.value().stagedBodies());
    for (auto f_ptr : {&format<CBinary>(), &format<CWire>()}) {
        auto result = plan(*f_ptr);
        check(result.hasValue() &&
              result.value().m_envelope == graph::GraphEnvelope::POSITIONAL_TABLE);
        check(result.value().m_identity == ObjectIdentityEncoding::SEQUENTIAL);
    }
    auto unregistered = format<CBinary>();
    check(plan(unregistered).encounteredError());
    c.identityEncoding() = ObjectIdentityEncoding::FORMAT_DEFINED;
    check(plan(format<CBinary>()).getError()->code() == ErrorCode::INVALID_GRAPH_ENVELOPE);
    c.identityEncoding() = ObjectIdentityEncoding::ADDRESS32;
    const auto address_plan = plan(format<CBinary>());
    check(address_plan.hasValue() &&
          address_plan.value().m_identity == ObjectIdentityEncoding::ADDRESS32);
    c.bindings().m_discoverObject = [](const CObject&) -> std::string { std::abort(); };
    check(plan(format<CBinary>()).encounteredError());
    c.bindings().m_discoverObject = {};
    graph::context_execution(c).m_pStreamGraphEnvelope = &ordinary;
    const auto staged = plan(format<CBinary>());
    check(staged.hasValue() &&
          staged.value().m_envelope == graph::GraphEnvelope::COMPONENT_RECORDS);
    check(ordinary.m_queries == 1);
    check(plan(format<CText>()).encounteredError() && ordinary.m_queries == 1);
    ordinary.m_mode = StreamGraphBodyMode::STREAMED;
    const auto streamed = plan(format<CBinary>());
    check(streamed.hasValue() &&
          streamed.value().m_envelope == graph::GraphEnvelope::COMPONENT_STREAMED);
    ordinary.m_mode = static_cast<StreamGraphBodyMode>(99);
    check(plan(format<CBinary>()).encounteredError());
    ordinary.m_mode = StreamGraphBodyMode::STREAMED;
    graph::context_execution(c).m_pStreamGraphEnvelope = nullptr;
    auto text_bodies = std::make_shared<CTextBodies>();
    auto binary_bodies = std::make_shared<CBinaryBodies>();
    graph::context_execution(c).m_pTextClassBodies = text_bodies;
    check(plan(format<CText>()).hasValue() && plan(format<CBinary>()).encounteredError());
    c.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    check(plan(format<CText>()).encounteredError());
    c.policy().m_unknownFields = UnknownFieldPolicy::REJECT;
    graph::context_execution(c).m_pTextClassBodies = nullptr;
    graph::context_execution(c).m_pBinaryInlineBodies = binary_bodies;
    check(plan(format<CBinary>()).hasValue() && plan(format<CText>()).encounteredError());
    graph::context_execution(c).m_pStreamGraphEnvelope = &other;
    check(plan(format<CBinary>()).encounteredError());
    graph::context_execution(c).m_pStreamGraphEnvelope = &ordinary;
    check(plan(format<CBinary>()).hasValue());
    c.policy().m_bAllowBinaryKnownFieldMismatch = true;
    check(plan(format<CBinary>()).encounteredError());
    for (auto input : {"{", "Node{", "\"Human Node\"{"}) {
        std::istringstream in(input);
        check(graph::read_known_text_class_name_impl(in, "Node", "Human Node", c, ctx).hasValue() &&
              in.peek() == '{');
    }
    std::istringstream wrong("Other{");
    check(graph::read_known_text_class_name_impl(wrong, "Node", "Human Node", c, ctx)
              .encounteredError());
    std::istringstream extension("+");
    check(graph::require_text_extension_boundary_impl(extension, 0, ctx).encounteredError() &&
          extension.peek() == '+');
    check(graph::require_text_extension_boundary_impl(extension, 1, ctx).hasValue());
    std::istringstream end("}");
    check(graph::require_text_extension_boundary_impl(end, 0, ctx).hasValue() && end.peek() == '}');
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)graph::graph_plan_impl(format<CBinary>(), c, &ordinary, throwing);
    } catch (const CException& error) {
        caught = error.error().code() == ErrorCode::INVALID_DOCUMENT_CONSTRUCTION;
    }
    check(caught);
#endif
}
