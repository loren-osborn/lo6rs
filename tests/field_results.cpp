#include <lo6rs/stream/fields.hpp>
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace {
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", static_cast<unsigned>(loc.line()));
        std::abort();
    }
}
} // namespace

static void roundtrip(const CStreamFieldCodec& frame, std::string_view raw,
                      std::string_view encoded) {
    CCallStackDebugContext ctx;
    CContext c;
    std::ostringstream out;
    check(tryWriteFramedValue(frame, out, c, [&](auto& payload) {
              return serialization::detail::write_bytes_impl(payload, raw, ctx);
          }).hasValue());
    check(out.str() == encoded);
    std::istringstream in(out.str() + "!");
    check(tryReadFramedValue(frame, in, c, [&](auto& payload) -> FieldStatus {
              const auto value = serialization::detail::read_sized_string_impl(
                  payload, raw.size(), raw.size(), std::string{}, ctx);
              check(value.hasValue() && value.value() == raw);
              return std::monostate{};
          }).hasValue());
    check(in.get() == '!');
    std::istringstream skip(out.str() + "!");
    check(trySkipFramedValue(frame, skip, c).hasValue());
    check(skip.get() == '!');
}
int main() {
    check(tryLengthFramedField(nullptr).encounteredError());
    check(tryLengthFramedField(varuint_index(), true).encounteredError());
    check(tryFixedByteField(0).encounteredError());
    check(tryTerminatorField('x', 'x').encounteredError());
    check(tryDelimitedField({'[', ']', '\\', {{']', 'x'}, {'a', 'x'}}}).encounteredError());
    const auto fixed_result = tryFixedByteField(3);
    const auto fixed = fixed_result.value();
    const auto length_result = tryLengthFramedField(varuint_index());
    const auto length = length_result.value();
    const auto inclusive_result = tryLengthFramedField(little_endian_index32(), true);
    const auto inclusive = inclusive_result.value();
    const auto escaped_result = tryDelimitedField({'[', ']', '\\', {{']', 'x'}}});
    const auto escaped = escaped_result.value();
    roundtrip(*fixed, "abc", "abc");
    roundtrip(*length, "abc",
              "\x03"
              "abc");
    roundtrip(*inclusive, "abc", std::string("\x07\0\0\0abc", 7));
    roundtrip(*escaped, "a]\\", "[a\\x\\\\]");
    roundtrip(*quoted_field(), "a\"", "\"a\\\"\"");
    CContext c;
    CCallStackDebugContext ctx;
    std::shared_ptr<const CError> expected;
    std::ostringstream out;
    auto failure = stream_detail::write_framed_value_impl(
        *length, out, c,
        [&](std::ostream& payload) -> FieldStatus {
            payload << "partial";
            auto status = [&]() -> FieldStatus {
                LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "original"));
            }();
            expected = status.shareError();
            return status;
        },
        ctx);
    check(failure.getError() == expected.get() && out.str().empty());
    auto short_write = tryWriteFramedValue(*fixed, out, c, [](auto& payload) -> FieldStatus {
        payload << 'a';
        return std::monostate{};
    });
    check(short_write.encounteredError() && out.str().empty());
    c.limits().m_maxGraphBytes = 2;
    auto limit = tryWriteFramedValue(*length, out, c, [](auto& payload) -> FieldStatus {
        payload << "abc";
        return std::monostate{};
    });
    check(limit.encounteredError() && out.str().empty());
    c.limits().m_maxGraphBytes = 128;
    std::istringstream malformed("[a\\z]");
    bool called = false;
    check(tryReadFramedValue(*escaped, malformed, c, [&](auto&) -> FieldStatus {
              called = true;
              return std::monostate{};
          }).encounteredError());
    check(!called);
    std::istringstream truncated("\x03"
                                 "ab");
    check(trySkipFramedValue(*length, truncated, c).encounteredError());
    std::istringstream bad_prefix(std::string("\x02\0\0\0", 4));
    check(trySkipFramedValue(*inclusive, bad_prefix, c).encounteredError());
    std::istringstream unread("\x03"
                              "abc!");
    check(tryReadFramedValue(*length, unread, c, [](auto&) -> FieldStatus {
              return std::monostate{};
          }).encounteredError());
    std::istringstream bad;
    check(trySkipFramedValue(*positional_field(), bad, c).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)stream_detail::write_framed_value_impl(
            *fixed, out, c, [](auto&) -> FieldStatus { return std::monostate{}; }, throwing);
    } catch (const CSpecificException<CError>& error) {
        caught = std::string_view(error.what()).find("extent mismatch") != std::string_view::npos;
    }
    check(caught);
#endif
}
