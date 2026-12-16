#include <lo6rs/stream/values.hpp>
#include <cstdlib>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition) {
    if (!condition)
        std::abort();
}
void run() {
    CCallStackDebugContext ctx;
    CContext c;
    const auto packed = CStreamValueConfiguration::packedImpl(ctx);
    const auto wire = CStreamValueConfiguration::wireImpl(ctx);
    check(!packed.encounteredError() && !wire.encounteredError());
    auto cfg = wire.value();
    const auto invalid_role = static_cast<StreamStringRole>(99);
    check(cfg.bindStringImpl(invalid_role, quoted_string(), ctx).encounteredError());
    check(
        !cfg.bindStringImpl(StreamStringRole::CLASS_NAME, quoted_string(), ctx).encounteredError());
    const auto plan = CCompiledStreamValues::compileImpl(cfg, StreamDocumentKind::BINARY,
                                                         StreamPoolAvailability::ABSENT, ctx);
    check(!plan.encounteredError() && !plan.value().needsPool());
    check(plan.value().dependenciesImpl(invalid_role, ctx).encounteredError());
    const auto dependencies = plan.value().dependenciesImpl(StreamStringRole::CLASS_NAME, ctx);
    check(!dependencies.encounteredError() && dependencies.value()->empty());
    const auto session =
        CStreamValueSession::createImpl(plan.value(), {}, StreamOpaquePolicy::REJECT, ctx);
    check(!session.encounteredError());
    std::ostringstream out;
    check(!session.value()
               .writeStringImpl(out, "hi", c, ctx, StreamStringRole::CLASS_NAME)
               .encounteredError());
    check(out.str() == "\"hi\"");
    check(!session.value().writeStringImpl(out, "ok", c, ctx).encounteredError());
    check(out.str() == std::string("\"hi\"\x02ok", 7));
    std::istringstream in(out.str());
    const auto name = session.value().readStringImpl(in, c, ctx, StreamStringRole::CLASS_NAME);
    const auto value = session.value().readStringImpl(in, c, ctx);
    check(!name.encounteredError() && name.value() == "hi");
    check(!value.encounteredError() && value.value() == "ok");
    check(CCompiledStreamValues::compileImpl(cfg, StreamDocumentKind::TEXT,
                                             StreamPoolAvailability::ABSENT, ctx)
              .encounteredError());
    check(CCompiledStreamValues::compileImpl({}, StreamDocumentKind::BINARY,
                                             StreamPoolAvailability::ABSENT, ctx)
              .encounteredError());
    check(CCompiledStreamValues::compileImpl(cfg, static_cast<StreamDocumentKind>(99),
                                             StreamPoolAvailability::ABSENT, ctx)
              .encounteredError());
    check(CCompiledStreamValues::compileImpl(cfg, StreamDocumentKind::BINARY,
                                             static_cast<StreamPoolAvailability>(99), ctx)
              .encounteredError());
    cfg.m_pStrings = dictionary_string();
    check(CCompiledStreamValues::compileImpl(cfg, StreamDocumentKind::BINARY,
                                             StreamPoolAvailability::ABSENT, ctx)
              .encounteredError());
    const auto pooled = CCompiledStreamValues::compileImpl(cfg, StreamDocumentKind::BINARY,
                                                           StreamPoolAvailability::AVAILABLE, ctx);
    check(!pooled.encounteredError() && pooled.value().needsPool());
    check(CStreamValueSession::createImpl(pooled.value(), {}, StreamOpaquePolicy::REJECT, ctx)
              .encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)CCompiledStreamValues::compileImpl({}, StreamDocumentKind::BINARY,
                                                 StreamPoolAvailability::ABSENT, throwing);
    } catch (const CException& e) {
        caught = e.error().code() == ErrorCode::INVALID_STREAM_CONFIGURATION && e.context();
    }
    check(caught);
#endif
}
} // namespace
int main() {
    run();
    std::cout << "stream value configuration results PASS\n";
}
