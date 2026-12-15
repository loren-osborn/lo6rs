#include <lo6rs/stream/fields.hpp>
#include <cassert>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;

static void roundtrip(const CStreamFieldCodec& frame, std::string_view raw, std::string_view encoded) {
    CCallStackDebugContext ctx;
    CContext c;
    std::ostringstream out;
    assert(tryWriteFramedValue(frame, out, c, [&](auto& payload) {
        return serialization::detail::write_bytes_impl(payload, raw, ctx);
    }).hasValue());
    assert(out.str() == encoded);
    std::istringstream in(out.str() + "!");
    assert(tryReadFramedValue(frame, in, c, [&](auto& payload) -> FieldStatus {
        const auto value = serialization::detail::read_sized_string_impl(payload, raw.size(), raw.size(), std::string{}, ctx);
        assert(value.hasValue() && value.value() == raw);
        return std::monostate{};
    }).hasValue());
    assert(in.get() == '!');
    std::istringstream skip(out.str() + "!");
    assert(trySkipFramedValue(frame, skip, c).hasValue());
    assert(skip.get() == '!');
}
int main() {
    assert(tryLengthFramedField(nullptr).encounteredError());
    assert(tryLengthFramedField(varuint_index(), true).encounteredError());
    assert(tryFixedByteField(0).encounteredError());
    assert(tryTerminatorField('x', 'x').encounteredError());
    assert(tryDelimitedField({'[', ']', '\\', {{']', 'x'}, {'a', 'x'}}}).encounteredError());
    const auto fixed_result = tryFixedByteField(3);
    const auto fixed = fixed_result.value();
    const auto length_result = tryLengthFramedField(varuint_index());
    const auto length = length_result.value();
    const auto inclusive_result = tryLengthFramedField(little_endian_index32(), true);
    const auto inclusive = inclusive_result.value();
    const auto escaped_result = tryDelimitedField({'[', ']', '\\', {{']', 'x'}}});
    const auto escaped = escaped_result.value();
    roundtrip(*fixed, "abc", "abc");
    roundtrip(*length, "abc", "\x03" "abc");
    roundtrip(*inclusive, "abc", std::string("\x07\0\0\0abc", 7));
    roundtrip(*escaped, "a]\\", "[a\\x\\\\]");
    roundtrip(*quoted_field(), "a\"", "\"a\\\"\"");
    CContext c;
    CCallStackDebugContext ctx;
    std::shared_ptr<const CError> expected;
    std::ostringstream out;
    auto failure = stream_detail::write_framed_value_impl(*length, out, c, [&](std::ostream& payload) -> FieldStatus {
        payload << "partial";
        auto status = [&]() -> FieldStatus { LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "original")); }();
        expected = status.shareError();
        return status;
    }, ctx);
    assert(failure.getError() == expected.get() && out.str().empty());
    auto short_write = tryWriteFramedValue(*fixed, out, c, [](auto& payload) -> FieldStatus { payload << 'a'; return std::monostate{}; });
    assert(short_write.encounteredError() && out.str().empty());
    c.limits().m_maxGraphBytes = 2;
    auto limit = tryWriteFramedValue(*length, out, c, [](auto& payload) -> FieldStatus { payload << "abc"; return std::monostate{}; });
    assert(limit.encounteredError() && out.str().empty());
    c.limits().m_maxGraphBytes = 128;
    std::istringstream malformed("[a\\z]");
    bool called = false;
    assert(tryReadFramedValue(*escaped, malformed, c, [&](auto&) -> FieldStatus { called = true; return std::monostate{}; }).encounteredError());
    assert(!called);
    std::istringstream truncated("\x03" "ab");
    assert(trySkipFramedValue(*length, truncated, c).encounteredError());
    std::istringstream bad_prefix(std::string("\x02\0\0\0", 4));
    assert(trySkipFramedValue(*inclusive, bad_prefix, c).encounteredError());
    std::istringstream unread("\x03" "abc!");
    assert(tryReadFramedValue(*length, unread, c, [](auto&) -> FieldStatus { return std::monostate{}; }).encounteredError());
    std::istringstream bad;
    assert(trySkipFramedValue(*positional_field(), bad, c).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)stream_detail::write_framed_value_impl(*fixed, out, c, [](auto&) -> FieldStatus { return std::monostate{}; }, throwing);
    } catch (const CSpecificException<CError>& error) {
        caught = std::string_view(error.what()).find("extent mismatch") != std::string_view::npos;
    }
    assert(caught);
#endif
}
