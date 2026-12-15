#include "cases.hpp"
#include <cmath>
#include <limits>
// Primitive codecs must not require the native reflection system.
namespace lo6rs {
class CObject;
class CClassInfo;
} // namespace lo6rs
template <class T>
concept Complete = requires { sizeof(T); };
static_assert(Complete<lo6rs::CObject>);
static_assert(Complete<lo6rs::CError>);
static_assert(!Complete<lo6rs::CClassInfo>);
using namespace lo6rs;
using namespace lo6rs::serialization;
template <class F, class T> std::string encode(const T& v, const CContext& c = {}) {
    std::ostringstream out;
    CCodec<T, F>::write(out, v, c);
    return out.str();
}
template <class F, class T> T decode(const std::string& bytes, const CContext& c = {}) {
    std::istringstream in(bytes);
    return CCodec<T, F>::read(in, c);
}
template <class F, class T> void rejects_with_code(const std::string& bytes, ErrorCode code) {
    try {
        (void)decode<F, T>(bytes);
    } catch (const CLegacyException& error) {
        LO6RS_TEST_CHECK(error.code() == code);
        return;
    }
    throw std::runtime_error("expected structured codec failure");
}
template <class F, class T> void roundtrip(const T& v) {
    LO6RS_TEST_CHECK(decode<F, T>(encode<F>(v)) == v);
}
template <class F, class T> void integer_extremes() {
    for (T v : {std::numeric_limits<T>::lowest(), T(0), T(1), std::numeric_limits<T>::max()})
        roundtrip<F>(v);
}
LO6RS_TEST_FORMAT_CASE(signed_byte_extremes, CSignedByteExtremes, REGISTER_SIGNED_BYTE_EXTREMES) {
    integer_extremes<F, std::int8_t>();
}
LO6RS_TEST_FORMAT_CASE(unsigned_byte_extremes, CUnsignedByteExtremes,
                       REGISTER_UNSIGNED_BYTE_EXTREMES) {
    integer_extremes<F, std::uint8_t>();
}
LO6RS_TEST_FORMAT_CASE(signed_64_extremes, CSigned64Extremes, REGISTER_SIGNED_64_EXTREMES) {
    integer_extremes<F, std::int64_t>();
}
LO6RS_TEST_FORMAT_CASE(unsigned_64_extremes, CUnsigned64Extremes, REGISTER_UNSIGNED_64_EXTREMES) {
    integer_extremes<F, std::uint64_t>();
}
LO6RS_TEST_FORMAT_CASE(integer_encoding_transitions, CIntegerEncodingTransitions,
                       REGISTER_INTEGER_ENCODING_TRANSITIONS) {
    for (std::int32_t n :
         {-8193, -8192, -65, -64, -1, 0, 63, 64, 127, 128, 8191, 8192, 16383, 16384})
        roundtrip<F>(n);
}
LO6RS_TEST_FORMAT_CASE(float_subnormal_and_extreme, CFloatSubnormalAndExtreme,
                       REGISTER_FLOAT_SUBNORMAL_AND_EXTREME) {
    for (float x : {std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::min(),
                    std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()})
        roundtrip<F>(x);
}
LO6RS_TEST_FORMAT_CASE(double_neighboring_values, CDoubleNeighboringValues,
                       REGISTER_DOUBLE_NEIGHBORING_VALUES) {
    for (double x : {std::nextafter(1., 0.), 1., std::nextafter(1., 2.),
                     std::numeric_limits<double>::denorm_min(), std::numeric_limits<double>::max()})
        roundtrip<F>(x);
}
LO6RS_TEST_FORMAT_CASE(negative_zero_sign, CNegativeZeroSign, REGISTER_NEGATIVE_ZERO_SIGN) {
    auto x = decode<F, double>(encode<F>(-0.0));
    LO6RS_TEST_CHECK(x == 0 && std::signbit(x));
}
LO6RS_TEST_FORMAT_CASE(boolean_invalid_representation, CBooleanInvalidRepresentation,
                       REGISTER_BOOLEAN_INVALID_REPRESENTATION) {
    std::string bytes;
    if constexpr (std::same_as<F, CText>)
        bytes = "TRUE";
    else
        bytes = std::string(1, '\x02');
    if constexpr (std::same_as<F, CText>)
        LO6RS_TEST_REJECTS_AS(CError, decode<F, bool>(bytes));
    else
        rejects_with_code<F, bool>(bytes, ErrorCode::INVALID_BOOLEAN);
}
LO6RS_TEST_CASE(binary_boolean_resolution, REGISTER_BINARY_BOOLEAN_RESOLUTION) {
    CContext c;
    unsigned calls = 0;
    c.policy().m_resolveInvalidBinaryBoolean =
        [&](const CInvalidBoolean& condition) -> std::optional<bool> {
        ++calls;
        LO6RS_TEST_CHECK(condition.m_stored == 2);
        return false;
    };
    const std::string invalid(1, '\x02');
    LO6RS_TEST_CHECK(!decode<CBinary, bool>(invalid, c));
    LO6RS_TEST_CHECK(!decode<CWire, bool>(invalid, c));
    LO6RS_TEST_CHECK(decode<CBinary, bool>(std::string(1, '\x01'), c));
    LO6RS_TEST_CHECK(calls == 2);
    LO6RS_TEST_REJECTS_AS(CError, decode<CBinary, bool>(std::string{}, c));
    LO6RS_TEST_REJECTS_AS(CError, decode<CText, bool>("TRUE", c));
    std::istringstream raw(invalid);
    LO6RS_TEST_REJECTS_AS(CError, CBinary::scalarRead<bool>(raw));
    LO6RS_TEST_CHECK(calls == 2);
    c.policy().m_resolveInvalidBinaryBoolean = [&](const CInvalidBoolean&) -> std::optional<bool> {
        ++calls;
        return std::nullopt;
    };
    LO6RS_TEST_REJECTS_AS(CError, decode<CBinary, bool>(invalid, c));
    LO6RS_TEST_CHECK(calls == 3);
}
LO6RS_TEST_FORMAT_CASE(all_byte_values_in_string, CAllByteValuesInString,
                       REGISTER_ALL_BYTE_VALUES_IN_STRING) {
    std::string s;
    for (unsigned i = 0; i < 256; ++i)
        s.push_back(static_cast<char>(i));
    roundtrip<F>(s);
}
LO6RS_TEST_FORMAT_CASE(utf8_and_delimiters, CUtf8AndDelimiters, REGISTER_UTF8_AND_DELIMITERS) {
    roundtrip<F>(std::string("\xe2\x98\x83 \xf0\x9f\x98\x80 { ] ; \" \\ \r\n\t"));
}
LO6RS_TEST_FORMAT_CASE(empty_string_zero_budget, CEmptyStringZeroBudget,
                       REGISTER_EMPTY_STRING_ZERO_BUDGET) {
    CContext c;
    c.limits().m_maxString = 0;
    LO6RS_TEST_CHECK(decode<F, std::string>(encode<F>(std::string{}, c), c).empty());
}
LO6RS_TEST_FORMAT_CASE(string_exact_budget, CStringExactBudget, REGISTER_STRING_EXACT_BUDGET) {
    CContext c;
    c.limits().m_maxString = 3;
    std::string s = "abc";
    LO6RS_TEST_CHECK(decode<F, std::string>(encode<F>(s, c), c) == s);
}
LO6RS_TEST_FORMAT_CASE(string_write_exceeds_budget, CStringWriteExceedsBudget,
                       REGISTER_STRING_WRITE_EXCEEDS_BUDGET) {
    CContext c;
    c.limits().m_maxString = 2;
    LO6RS_TEST_REJECTS_AS(CError, encode<F>(std::string("abc"), c));
}
LO6RS_TEST_FORMAT_CASE(string_read_exceeds_budget, CStringReadExceedsBudget,
                       REGISTER_STRING_READ_EXCEEDS_BUDGET) {
    CContext c;
    c.limits().m_maxString = 2;
    LO6RS_TEST_REJECTS_AS(CError, decode<F, std::string>(encode<F>(std::string("abc")), c));
}
LO6RS_TEST_FORMAT_CASE(string_truncation_at_each_byte, CStringTruncationAtEachByte,
                       REGISTER_STRING_TRUNCATION_AT_EACH_BYTE) {
    auto s = encode<F>(std::string("abc\n\""));
    for (std::size_t i = 0; i < s.size(); ++i)
        LO6RS_TEST_REJECTS_AS(CError, decode<F, std::string>(s.substr(0, i)));
}
LO6RS_TEST_FORMAT_CASE(empty_collection_zero_budget, CEmptyCollectionZeroBudget,
                       REGISTER_EMPTY_COLLECTION_ZERO_BUDGET) {
    CContext c;
    c.limits().m_maxCollection = 0;
    std::vector<int> v;
    LO6RS_TEST_CHECK(decode<F, decltype(v)>(encode<F>(v, c), c).empty());
}
LO6RS_TEST_FORMAT_CASE(collection_exact_budget, CCollectionExactBudget,
                       REGISTER_COLLECTION_EXACT_BUDGET) {
    CContext c;
    c.limits().m_maxCollection = 3;
    std::vector<int> v{3, 1, 3};
    LO6RS_TEST_CHECK(decode<F, decltype(v)>(encode<F>(v, c), c) == v);
}
LO6RS_TEST_FORMAT_CASE(collection_write_exceeds_budget, CCollectionWriteExceedsBudget,
                       REGISTER_COLLECTION_WRITE_EXCEEDS_BUDGET) {
    CContext c;
    c.limits().m_maxCollection = 2;
    LO6RS_TEST_REJECTS_AS(CError, encode<F>(std::vector<int>{1, 2, 3}, c));
}
LO6RS_TEST_FORMAT_CASE(collection_read_exceeds_budget, CCollectionReadExceedsBudget,
                       REGISTER_COLLECTION_READ_EXCEEDS_BUDGET) {
    CContext c;
    c.limits().m_maxCollection = 2;
    LO6RS_TEST_REJECTS_AS(CError,
                          decode<F, std::vector<int>>(encode<F>(std::vector<int>{1, 2, 3}), c));
}
LO6RS_TEST_FORMAT_CASE(fixed_array_wrong_cardinality, CFixedArrayWrongCardinality,
                       REGISTER_FIXED_ARRAY_WRONG_CARDINALITY) {
    for (auto v : {std::vector<int>{1}, std::vector<int>{1, 2, 3}})
        LO6RS_TEST_REJECTS_AS(CError, decode<F, std::array<int, 2>>(encode<F>(v)));
}
LO6RS_TEST_FORMAT_CASE(optional_rejects_multiple_elements, COptionalRejectsMultipleElements,
                       REGISTER_OPTIONAL_REJECTS_MULTIPLE_ELEMENTS) {
    LO6RS_TEST_REJECTS_AS(CError, decode<F, std::optional<int>>(encode<F>(std::vector<int>{1, 2})));
}
LO6RS_TEST_FORMAT_CASE(absent_optional_zero_budget, CAbsentOptionalZeroBudget,
                       REGISTER_ABSENT_OPTIONAL_ZERO_BUDGET) {
    CContext c;
    c.limits().m_maxCollection = 0;
    std::optional<int> x;
    LO6RS_TEST_CHECK(!decode<F, decltype(x)>(encode<F>(x, c), c));
}
LO6RS_TEST_FORMAT_CASE(nested_empty_and_present_values, CNestedEmptyAndPresentValues,
                       REGISTER_NESTED_EMPTY_AND_PRESENT_VALUES) {
    using T = std::vector<std::optional<std::vector<std::string>>>;
    T v{std::nullopt, std::vector<std::string>{}, std::vector<std::string>{"", "a"}};
    roundtrip<F>(v);
}
LO6RS_TEST_FORMAT_CASE(collection_truncation_at_each_byte, CCollectionTruncationAtEachByte,
                       REGISTER_COLLECTION_TRUNCATION_AT_EACH_BYTE) {
    using T = std::vector<std::string>;
    auto s = encode<F>(T{"abc", "", "xyz"});
    for (std::size_t i = 0; i < s.size(); ++i)
        LO6RS_TEST_REJECTS_AS(CError, decode<F, T>(s.substr(0, i)));
}
LO6RS_TEST_FORMAT_CASE(nonseekable_input, CNonseekableInput, REGISTER_NONSEEKABLE_INPUT) {
    struct CBuffer : std::stringbuf {
        using std::stringbuf::stringbuf;
        pos_type seekoff(off_type, std::ios_base::seekdir, std::ios_base::openmode) override {
            return pos_type(off_type(-1));
        }
        pos_type seekpos(pos_type, std::ios_base::openmode) override {
            return pos_type(off_type(-1));
        }
    };
    using T = std::vector<std::string>;
    T x{"foo", "bar"};
    CBuffer b(encode<F>(x));
    std::istream in(&b);
    LO6RS_TEST_CHECK(CCodec<T, F>::read(in, {}) == x);
}
LO6RS_TEST_FORMAT_CASE(failed_output_is_reported, CFailedOutputIsReported,
                       REGISTER_FAILED_OUTPUT_IS_REPORTED) {
    struct CSink : std::streambuf {
        int_type overflow(int_type) override {
            return traits_type::eof();
        }
    } sink;
    std::ostream out(&sink);
    LO6RS_TEST_REJECTS_AS(CError, CCodec<std::string, F>::write(out, "data", {}));
}
LO6RS_TEST_CASE(text_rejects_numeric_overflow, REGISTER_TEXT_REJECTS_NUMERIC_OVERFLOW) {
    LO6RS_TEST_REJECTS_AS(CError, decode<CText, std::int32_t>("2147483648"));
    LO6RS_TEST_REJECTS_AS(CError, decode<CText, std::int32_t>("-2147483649"));
}
LO6RS_TEST_CASE(text_rejects_unsigned_negative, REGISTER_TEXT_REJECTS_UNSIGNED_NEGATIVE) {
    LO6RS_TEST_REJECTS_AS(CError, decode<CText, std::uint32_t>("-1"));
}
LO6RS_TEST_CASE(text_rejects_partial_numeric_tokens, REGISTER_TEXT_REJECTS_PARTIAL_NUMERIC_TOKENS) {
    for (std::string s : {"10x", "1.5", "--1", "1e"})
        LO6RS_TEST_REJECTS_AS(CError, decode<CText, int>(s));
}
LO6RS_TEST_CASE(text_rejects_invalid_escapes, REGISTER_TEXT_REJECTS_INVALID_ESCAPES) {
    for (std::string s : {R"("\q")", R"("\xG0")", R"("\x0")"})
        LO6RS_TEST_REJECTS_AS(CError, decode<CText, std::string>(s));
}
LO6RS_TEST_CASE(text_rejects_unescaped_control, REGISTER_TEXT_REJECTS_UNESCAPED_CONTROL) {
    LO6RS_TEST_REJECTS_AS(CError, decode<CText, std::string>("\"a\nb\""));
}
LO6RS_TEST_CASE(wire_rejects_noncanonical_varint, REGISTER_WIRE_REJECTS_NONCANONICAL_VARINT) {
    rejects_with_code<CWire, std::uint32_t>(std::string("\x80\x00", 2),
                                            ErrorCode::NONCANONICAL_VARINT);
}
LO6RS_TEST_CASE(wire_rejects_overflowing_varint, REGISTER_WIRE_REJECTS_OVERFLOWING_VARINT) {
    rejects_with_code<CWire, std::uint32_t>(std::string("\xff\xff\xff\xff\x10", 5),
                                            ErrorCode::VARINT_OVERFLOW);
}
LO6RS_TEST_CASE(wire_rejects_unterminated_varint, REGISTER_WIRE_REJECTS_UNTERMINATED_VARINT) {
    rejects_with_code<CWire, std::uint64_t>(std::string(10, '\x80'), ErrorCode::VARINT_OVERFLOW);
}
LO6RS_TEST_CASE(binary_rejects_short_scalar, REGISTER_BINARY_REJECTS_SHORT_SCALAR) {
    rejects_with_code<CBinary, std::uint64_t>(std::string(7, '\0'),
                                              ErrorCode::UNEXPECTED_END_OF_INPUT);
}
LO6RS_TEST_FORMAT_CASE(string_failure_propagates_context, CStringFailurePropagatesContext,
                       REGISTER_STRING_FAILURE_PROPAGATES_CONTEXT) {
    const auto bytes = encode<F>(std::string("abc"));
    // The built-in throwing reader must preserve the result reader's error.
    try {
        (void)decode<F, std::string>(bytes.substr(0, bytes.size() - 1));
    } catch (const CLegacyException& failure) {
        LO6RS_TEST_CHECK(failure.code() == ErrorCode::UNEXPECTED_END_OF_INPUT);
        LO6RS_TEST_CHECK(failure.context() != nullptr);
        if constexpr (std::same_as<F, CText>) {
            LO6RS_TEST_CHECK(failure.context()->m_operation == "quoted string body");
            LO6RS_TEST_CHECK(failure.context()->m_bytesConsumed == 3);
        } else {
            LO6RS_TEST_CHECK(failure.context()->m_operation ==
                             (std::same_as<F, CBinary> ? "Binary string" : "Wire string"));
            LO6RS_TEST_CHECK(failure.context()->m_pInner != nullptr);
            LO6RS_TEST_CHECK(failure.context()->m_pInner->m_bytesConsumed == 2);
        }
        return;
    }
    throw std::runtime_error("truncated string did not report an error");
}
int main(int argc, char** argv_ptr) {
    return contracts::run(argc, argv_ptr);
}
