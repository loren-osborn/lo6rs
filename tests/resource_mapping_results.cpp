#include <lo6rs/binary/resource_mapping_validation.hpp>
#include <lo6rs/binary/session.hpp>
#include <cstdlib>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool value) {
    if (!value)
        std::abort();
}
template <class T> T success(CResult<T> result) {
    check(result.hasValue());
    return result.value();
}
} // namespace
int main() {
    CCallStackDebugContext ctx;
    CContext context;
    CResourceIndexMapping mapping("numbers", {std::nullopt, "two", "one"}, context);
    check(success(mapping.codeForImpl("", ctx)) == 0);
    check(success(mapping.codeForImpl("two", ctx)) == 2);
    check(success(mapping.nameForImpl(3, ctx)) == "one");
    check(success(mapping.nameForImpl(0, ctx)).empty());
    check(mapping.nameForImpl(1, ctx).getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(mapping.nameForImpl(99, ctx).encounteredError());
    check(mapping.codeForImpl("absent", ctx).encounteredError());
    auto section =
        indexed_resource_mapping_section("mapping", "numbers", crc32_digest(),
                                         [](const CContext&) -> std::optional<ResourceMapping> {
                                             return ResourceMapping{std::nullopt, "two", "one"};
                                         });
    auto unprepared = section->create(StreamDirection::READ, context);
    check(unprepared->resourceNameImpl(2, ctx).encounteredError());
    check(unprepared->resourceCodeImpl("two", ctx).encounteredError());
    auto cfg = CBinaryConfiguration::packed();
    cfg.m_revision = 4;
    cfg.m_extraSections.push_back(section);
    CCompiledStreamValues plan(binary_detail::value_configuration(cfg), StreamDocumentKind::BINARY,
                               StreamPoolAvailability::ABSENT);
    auto layout = binary_detail::section_layout(cfg, plan);
    auto index = varuint_index();
    auto frame = positional_field();
    binary_detail::CSession writer(cfg, plan, layout, *index, *index, *frame,
                                   StreamDirection::WRITE, context);
    binary_detail::CSession reader(cfg, plan, layout, *index, *index, *frame, StreamDirection::READ,
                                   context);
    reader.decodeExtra("mapping", writer.encodeExtra("mapping", context), context);
    std::ostringstream out;
    check(writer.writeResourceNameImpl(out, "numbers", "one", context, ctx).hasValue());
    check(writer.writeResourceNameImpl(out, "numbers", "", context, ctx).hasValue());
    check(out.str() == std::string("\3\0", 2));
    check(writer.writeResourceNameImpl(out, "numbers", "missing", context, ctx).encounteredError());
    check(out.str() == std::string("\3\0", 2));
    std::istringstream in(out.str());
    check(success(reader.readResourceNameImpl(in, "numbers", context, ctx)) == "one");
    check(success(reader.readResourceNameImpl(in, "numbers", context, ctx)).empty());
    check(reader.readResourceNameImpl(in, "numbers", context, ctx).encounteredError());
    std::istringstream hole("\1");
    auto failure = reader.readResourceNameImpl(hole, "numbers", context, ctx);
    check(failure.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(failure.context() && failure.context()->m_fieldName == "numbers");
    std::stringstream ordinary;
    check(writer.writeResourceNameImpl(ordinary, "ordinary", "name", context, ctx).hasValue());
    check(success(reader.readResourceNameImpl(ordinary, "ordinary", context, ctx)) == "name");
    CContext bounded;
    bounded.limits().m_maxString = 2;
    check(writer.writeResourceNameImpl(out, "numbers", "one", bounded, ctx).getError()->code() ==
          ErrorCode::STRING_LIMIT_EXCEEDED);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)writer.writeResourceNameImpl(out, "numbers", "missing", context, throwing);
    } catch (const CException& e) {
        caught = e.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION;
    }
    check(caught);
#endif
}
