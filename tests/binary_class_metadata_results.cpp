#include <lo6rs/binary/class_metadata_codec.hpp>
#include <lo6rs/stream/values.hpp>
#include <cstdlib>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
using namespace lo6rs::serialization::binary_detail;
namespace {
void check(bool condition) {
    if (!condition)
        std::abort();
}
void run() {
    CCallStackDebugContext ctx;
    CContext c;
    auto cfg = CStreamValueConfiguration::text();
    const auto plan = CCompiledStreamValues::compileImpl(cfg, StreamDocumentKind::TEXT,
                                                         StreamPoolAvailability::ABSENT, ctx);
    check(!plan.encounteredError());
    const auto session =
        CStreamValueSession::createImpl(plan.value(), {}, StreamOpaquePolicy::REJECT, ctx);
    check(!session.encounteredError());
    const CClassMetadataCodec metadata(*decimal_index(), session.value());
    const CBinaryClassLayout entry{"Child", 0, {{"p", {"vec", {"2"}, {{"i", {}, {}}}}}}};
    std::ostringstream out;
    check(!metadata.writeClassImpl(out, entry, c, ctx).encounteredError());
    check(out.str() == "\"Child\"1;1;\"p\"\"vec\"1;\"2\"1;\"i\"0;0;");
    std::istringstream in(out.str() + "!");
    const auto decoded = metadata.readClassImpl(in, 1, c, {}, ctx);
    check(!decoded.encounteredError() && decoded.value().m_name == entry.m_name &&
          decoded.value().m_parent == entry.m_parent &&
          decoded.value().m_properties == entry.m_properties && in.get() == '!');
    for (std::size_t n = 0; n < out.str().size(); ++n) {
        std::istringstream bad(out.str().substr(0, n));
        check(metadata.readClassImpl(bad, 1, c, {}, ctx).encounteredError());
    }
    std::istringstream invalid_parent(out.str());
    check(metadata.readClassImpl(invalid_parent, 0, c, {}, ctx).encounteredError());
    std::istringstream reserved(out.str());
    check(metadata.readClassImpl(reserved, 1, c, "p", ctx).encounteredError());
    c.limits().m_maxDepth = 1;
    std::istringstream too_deep(out.str());
    check(metadata.readClassImpl(too_deep, 1, c, {}, ctx).encounteredError());
    c = {};
    const CClassMetadataCodec alternate(*decimal_index(), session.value(), varuint_index().get(),
                                        terminated_string().get());
    std::ostringstream binary;
    check(!alternate.writeClassImpl(binary, entry, c, ctx).encounteredError());
    check(binary.str() != out.str());
    std::istringstream binary_input(binary.str());
    const auto alternate_decoded = alternate.readClassImpl(binary_input, 1, c, {}, ctx);
    check(!alternate_decoded.encounteredError() &&
          alternate_decoded.value().m_properties == entry.m_properties);
    c.limits().m_maxString = 2;
    std::ostringstream rejected;
    check(alternate.writeClassImpl(rejected, entry, c, ctx).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    std::istringstream bad("\"A\"1;0;");
    try {
        (void)metadata.readClassImpl(bad, 0, CContext{}, {}, throwing);
    } catch (const CException& error) {
        caught = error.context() != nullptr;
    }
    check(caught);
#endif
}
} // namespace
int main() {
    run();
    std::cout << "Binary class metadata results PASS\n";
}
