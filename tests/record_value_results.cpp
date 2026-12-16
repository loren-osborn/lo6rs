#include <lo6rs/stream/record_value.hpp>
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <sstream>
#include <stdexcept>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
using Status = stream_detail::RecordStatus;
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "record value result check failed at %u\n", loc.line());
        std::abort();
    }
}
}
int main() {
    CContext c;
    CCallStackDebugContext ctx;
    std::istringstream input("x");
    lo6rs::serialization::detail::CLimitedInput bound(input.rdbuf(), 1);
    std::istream source(&bound);
    stream_detail::CRecordInput in{source, bound};
    std::stringbuf buffer;
    std::size_t remaining = 1;
    lo6rs::serialization::detail::CLimitedOutput bounded(&buffer, remaining);
    std::ostream target(&bounded);
    stream_detail::CRecordOutput out{target, remaining};
    const CStreamRecordValue<char> value{
        [](auto& operation, char& ch, const CContext&, CCallStackDebugContext& context) -> Status {
            if (!operation.m_stream.get(ch))
                LO6RS_FAIL(context, CError(ErrorCode::UNEXPECTED_END_OF_INPUT, "missing character"));
            return std::monostate{};
        },
        [](auto& operation, const char& ch, const CContext&, CCallStackDebugContext& context) -> Status {
            if (!operation.m_stream.put(ch))
                LO6RS_FAIL(context, CError(ErrorCode::OUTPUT_FAILURE, "cannot write character"));
            return std::monostate{};
        }};
    char ch{};
    check(value.readImpl(in, ch, c, ctx).hasValue() && ch == 'x' && !in.remaining());
    check(value.writeImpl(out, ch, c, ctx).hasValue() && buffer.str() == "x" && !out.remaining());
    check(value.readImpl(in, ch, c, ctx).getError()->code() == ErrorCode::UNEXPECTED_END_OF_INPUT);
    check(value.writeImpl(out, ch, c, ctx).getError()->code() == ErrorCode::OUTPUT_FAILURE);

    const auto failure = Status::failure(std::make_unique<CError>("existing diagnostic"));
    const CStreamRecordValue<char> bad{
        [&](auto&, char&, const CContext&, CCallStackDebugContext&) { return failure; },
        [&](auto&, const char&, const CContext&, CCallStackDebugContext&) { return failure; }};
    check(bad.readImpl(in, ch, c, ctx).getError() == failure.getError());
    check(bad.writeImpl(out, ch, c, ctx).getError() == failure.getError());
    const CStreamRecordValue<char> unchecked{
        [](auto&, char&, const CContext&, CCallStackDebugContext&) -> Status { return std::monostate{}; },
        [](auto&, const char&, const CContext&, CCallStackDebugContext&) -> Status { return std::monostate{}; }};
    check(unchecked.readImpl(in, ch, c, ctx).getError()->code() == ErrorCode::INPUT_FAILURE);
    check(unchecked.writeImpl(out, ch, c, ctx).getError()->code() == ErrorCode::OUTPUT_FAILURE);
    const CStreamRecordValue<char> missing{CStreamRecordValue<char>::Reader{}, CStreamRecordValue<char>::Writer{}};
    check(missing.readImpl(in, ch, c, ctx).getError()->code() == ErrorCode::INVALID_STREAM_CONFIGURATION);
    check(missing.writeImpl(out, ch, c, ctx).getError()->code() == ErrorCode::INVALID_STREAM_CONFIGURATION);

#if LO6RS_HAS_EXCEPTIONS
    const CStreamRecordValue<char> legacy{
        [](auto&, char&, const CContext&) { throw CLegacyException("legacy input"); },
        [](auto&, const char&, const CContext&) { throw std::runtime_error("application bug"); }};
    const auto legacy_status = legacy.readImpl(in, ch, c, ctx);
    check(legacy_status.encounteredError() && legacy_status.describeError().find("legacy input") != std::string::npos);
    bool caught = false;
    try {
        (void)legacy.writeImpl(out, ch, c, ctx);
    } catch (const std::runtime_error& error) {
        caught = std::string_view(error.what()) == "application bug";
    }
    check(caught);
#endif
#if LO6RS_ENABLE_EXCEPTIONS
    bool source_throw = false;
    try {
        CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
        (void)value.readImpl(in, ch, c, throwing);
    } catch (const CSpecificException<CError>& error) {
        source_throw = error.error().code() == ErrorCode::UNEXPECTED_END_OF_INPUT;
    }
    check(source_throw);
#endif
    std::puts("record value results passed");
}
