#include <lo6rs/formats/primitive_read.hpp>
#include <lo6rs/binary/version_resolution.hpp>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <type_traits>

using namespace lo6rs;
using namespace lo6rs::serialization;

#ifdef LO6RS_TEST_DISABLED_RESULT_FEATURES
static_assert(!LO6RS_HAS_RTTI);
static_assert(!LO6RS_HAS_EXCEPTIONS);
static_assert(!LO6RS_ENABLE_EXCEPTIONS);
#endif
static_assert(std::is_same_v<lo6rs::CError, serialization::CError>);

namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool) {
        std::cerr << message_ptr << '\n';
        std::abort();
    }
}
template <class T> void value(const CResult<T>& result, T expected) {
    const auto* value_ptr = std::get_if<T>(&result);
    check(value_ptr && *value_ptr == expected, "incorrect successful result");
}
template <class T> void error(const CResult<T>& result, ErrorCode code) {
    const auto* error_ptr = std::get_if<CError>(&result);
    check(error_ptr && error_ptr->code() == code && error_ptr->what()[0],
          "incorrect structured failure");
}
void byte_and_fixed() {
    std::istringstream in(std::string("\x78\x56\x34\x12\xff", 5));
    value(tryReadFixed<std::uint32_t>(in), std::uint32_t{0x12345678});
    value(tryReadByte(in), static_cast<char>(0xff));
    error(tryReadByte(in), ErrorCode::UNEXPECTED_END_OF_INPUT);
    std::istringstream truncated(std::string("\x01\x02", 2));
    error(tryReadFixed<std::uint32_t>(truncated), ErrorCode::UNEXPECTED_END_OF_INPUT);
    std::istringstream bad("A");
    bad.setstate(std::ios::badbit);
    error(tryReadByte(bad), ErrorCode::INPUT_FAILURE);
    std::istringstream failed("A");
    failed.setstate(std::ios::failbit);
    error(tryReadByte(failed), ErrorCode::INPUT_FAILURE);
    std::istringstream masked("A");
    masked.exceptions(std::ios::failbit);
#if LO6RS_HAS_EXCEPTIONS
    value(tryReadByte(masked), 'A');
    bool threw_bool = false;
    try {
        (void)tryReadByte(masked);
    } catch (const std::ios_base::failure&) {
        threw_bool = true;
    }
    check(threw_bool, "requested stream exception not propagated");
#else
    error(tryReadByte(masked), ErrorCode::INVALID_STREAM_CONFIGURATION);
    check(masked.rdbuf()->sgetc() == 'A', "masked input consumed a byte");
#endif
}
void varints() {
    std::istringstream valid(std::string("\x00\x7f\x80\x01\xff\x01!", 7));
    value(tryReadVarint<std::uint8_t>(valid), std::uint8_t{0});
    value(tryReadVarint<std::uint8_t>(valid), std::uint8_t{127});
    value(tryReadVarint<std::uint8_t>(valid), std::uint8_t{128});
    value(tryReadVarint<std::uint8_t>(valid), std::uint8_t{255});
    value(tryReadByte(valid), '!');
    std::istringstream maximum(std::string(9, static_cast<char>(0xff)) + '\x01');
    value(tryReadVarint<std::uint64_t>(maximum), UINT64_MAX);
    std::istringstream overflow(std::string("\xff\x02!", 3));
    error(tryReadVarint<std::uint8_t>(overflow), ErrorCode::VARINT_OVERFLOW);
    value(tryReadByte(overflow), '!');
    std::istringstream unterminated(std::string("\x80\x80!", 3));
    error(tryReadVarint<std::uint8_t>(unterminated), ErrorCode::VARINT_OVERFLOW);
    value(tryReadByte(unterminated), '!');
    std::istringstream noncanonical(std::string("\x80\x00!", 3));
    error(tryReadVarint<std::uint8_t>(noncanonical), ErrorCode::NONCANONICAL_VARINT);
    value(tryReadByte(noncanonical), '!');
    std::istringstream truncated(std::string("\x80", 1));
    error(tryReadVarint<std::uint8_t>(truncated), ErrorCode::UNEXPECTED_END_OF_INPUT);
}
void boolean_resolution() {
    unsigned calls = 0;
    const BooleanResolver resolver = [&](const CInvalidBoolean& condition) -> std::optional<bool> {
        ++calls;
        check(condition.m_stored == 0xff || condition.m_stored == 2, "wrong Boolean evidence");
        return condition.m_stored == 0xff;
    };
    std::istringstream in(std::string("\x00\x01\x02\xff!", 5));
    value(tryReadBinaryBoolean(in, resolver), false);
    value(tryReadBinaryBoolean(in, resolver), true);
    check(calls == 0, "valid Boolean invoked resolver");
    value(tryReadBinaryBoolean(in, resolver), false);
    value(tryReadBinaryBoolean(in, resolver), true);
    check(calls == 2, "invalid Boolean did not invoke resolver exactly once");
    value(tryReadByte(in), '!');
    error(tryReadBinaryBoolean(in, resolver), ErrorCode::UNEXPECTED_END_OF_INPUT);
    check(calls == 2, "truncation invoked resolver");
    std::istringstream strict(std::string("\x02!", 2));
    error(tryReadBinaryBoolean(strict), ErrorCode::INVALID_BOOLEAN);
    value(tryReadByte(strict), '!');
    std::istringstream denied(std::string("\x02!", 2));
    error(tryReadBinaryBoolean(denied, [&](const CInvalidBoolean&) -> std::optional<bool> {
              ++calls;
              return std::nullopt;
          }),
          ErrorCode::INVALID_BOOLEAN);
    check(calls == 3, "denied Boolean did not invoke resolver exactly once");
    value(tryReadByte(denied), '!');
}
void version_resolution() {
    const CBinaryVersionMismatch mismatch{"CTest", 10, 11};
    unsigned calls = 0;
    const BinaryVersionResolver resolver = [&](const CBinaryVersionMismatch& evidence) {
        ++calls;
        check(evidence.m_className == "CTest" && evidence.m_stored == 10 &&
                  evidence.m_expected == 11,
              "wrong version evidence");
        return true;
    };
    value(tryAuthorizeBinaryVersion({"CTest", 11, 11}, resolver), std::monostate{});
    check(calls == 0, "matching version invoked resolver");
    error(tryAuthorizeBinaryVersion(mismatch), ErrorCode::BINARY_VERSION_MISMATCH);
    value(tryAuthorizeBinaryVersion(mismatch, resolver), std::monostate{});
    check(calls == 1, "version resolver not invoked exactly once");
    error(tryAuthorizeBinaryVersion(mismatch, [&](const CBinaryVersionMismatch&) {
              ++calls;
              return false;
          }),
          ErrorCode::BINARY_VERSION_MISMATCH);
    check(calls == 2, "version rejection not invoked exactly once");
    const auto result = tryAuthorizeBinaryVersion(mismatch);
    check(std::string_view(std::get_if<CError>(&result)->what()).find("CTest") !=
              std::string_view::npos,
          "version error lost class identity");
}
void result_contract() {
    const CError legacy("legacy");
    check(legacy.code() == ErrorCode::UNSPECIFIED, "legacy error category changed");
#if LO6RS_ENABLE_EXCEPTIONS
    check(valueOrThrow(CResult<int>{42}) == 42, "throwing wrapper lost value");
    bool caught_bool = false;
    try {
        (void)valueOrThrow(CResult<int>{CError(ErrorCode::INVALID_BOOLEAN, "invalid boolean")});
    } catch (const serialization::CError& failure) {
        caught_bool = failure.code() == ErrorCode::INVALID_BOOLEAN &&
                      std::string_view(failure.what()) == "invalid boolean";
    }
    check(caught_bool, "throwing wrapper lost error evidence");
#endif
}
} // namespace

int main() {
    byte_and_fixed();
    varints();
    boolean_resolution();
    version_resolution();
    result_contract();
}
