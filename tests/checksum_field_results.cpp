#include <lo6rs/stream/checksum_fields.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location location = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", location.line());
        std::abort();
    }
}
class CWrongExtentDigest final : public CStreamDigest {
public:
    std::string_view identity() const noexcept override {
        return "test.wrong_extent";
    }
    std::string digest(std::string_view) const override {
        return "x";
    }
};
void test() {
    CCallStackDebugContext ctx;
    CContext c;
    const auto outer = tryLengthFramedField(varuint_index());
    check(outer.hasValue());
    check(tryChecksummedField(nullptr, crc32_digest(), 4).encounteredError());
    check(tryChecksummedField(positional_field(), crc32_digest(), 4).encounteredError());
    check(tryChecksummedField(outer.value(), nullptr, 4).encounteredError());
    check(tryChecksummedField(outer.value(), crc32_digest(), 0).encounteredError());
    check(tryChecksummedField(outer.value(), crc32_digest(), 4, static_cast<DigestPlacement>(42))
              .encounteredError());
    const std::string payload = "123456789";
    const std::string crc("\xcb\xf4\x39\x26", 4);
    const auto writer = [&](std::ostream& stream) {
        return serialization::detail::write_bytes_impl(stream, payload, ctx);
    };
    for (auto placement : {DigestPlacement::PREFIX, DigestPlacement::TRAILER}) {
        for (auto order : {DigestByteOrder::AS_PRODUCED, DigestByteOrder::REVERSED}) {
            const auto frame =
                tryChecksummedField(outer.value(), crc32_digest(), 4, placement, order);
            check(frame.hasValue());
            const std::string digest =
                order == DigestByteOrder::AS_PRODUCED ? crc : std::string(crc.rbegin(), crc.rend());
            const auto body =
                placement == DigestPlacement::PREFIX ? digest + payload : payload + digest;
            std::ostringstream out;
            check(tryWriteFramedValue(*frame.value(), out, c, writer).hasValue());
            check(out.str() == std::string("\x0d", 1) + body);
            std::istringstream input(out.str() + "!");
            std::string recovered;
            check(tryReadFramedValue(*frame.value(), input, c,
                                     [&](std::istream& stream) -> FieldStatus {
                                         recovered.assign(std::istreambuf_iterator<char>(stream),
                                                          {});
                                         return std::monostate{};
                                     })
                      .hasValue() &&
                  recovered == payload && input.get() == '!');
            std::istringstream skipped(out.str() + "!");
            check(trySkipFramedValue(*frame.value(), skipped, c).hasValue() &&
                  skipped.get() == '!');
            auto corrupt = out.str();
            corrupt.back() ^= 1;
            bool called = false;
            std::istringstream corrupted(corrupt), corrupt_skip(corrupt);
            const auto reader = [&](auto&) -> FieldStatus {
                called = true;
                return std::monostate{};
            };
            check(tryReadFramedValue(*frame.value(), corrupted, c, reader).encounteredError() &&
                  !called);
            check(trySkipFramedValue(*frame.value(), corrupt_skip, c).encounteredError());
            for (std::size_t n = 0; n < out.str().size(); ++n) {
                std::istringstream truncated(out.str().substr(0, n));
                check(tryReadFramedValue(*frame.value(), truncated, c, reader).encounteredError() &&
                      !called);
            }
            auto limited = c;
            limited.limits().m_maxGraphBytes = 12;
            std::ostringstream rejected;
            check(
                tryWriteFramedValue(*frame.value(), rejected, limited, writer).encounteredError() &&
                rejected.str().empty());
            std::istringstream too_large(out.str());
            check(
                tryReadFramedValue(*frame.value(), too_large, limited, reader).encounteredError() &&
                !called);
        }
    }
    const auto wrong =
        tryChecksummedField(outer.value(), std::make_shared<CWrongExtentDigest>(), 4);
    check(wrong.hasValue());
    std::ostringstream rejected;
    check(tryWriteFramedValue(*wrong.value(), rejected, c, writer).encounteredError() &&
          rejected.str().empty());
    const auto frame = tryChecksummedField(outer.value(), crc32_digest(), 4);
    check(frame.hasValue());
    auto fail = [&](std::ostream&) -> FieldStatus {
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOOLEAN, "test failure"));
    };
    const auto error = tryWriteFramedValue(*frame.value(), rejected, c, fail);
    check(error.encounteredError() && error.getError()->code() == ErrorCode::INVALID_BOOLEAN &&
          rejected.str().empty());
}
} // namespace
int main() {
    test();
}
