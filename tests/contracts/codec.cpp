#include "cases.hpp"
#include <lo6rs/lo6rs.hpp>
#include <cmath>
#include <limits>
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
template <class F, class T> void roundtrip(const T& v) {
    CHECK(decode<F, T>(encode<F>(v)) == v);
}
template <class F, class T> void integer_extremes() {
    for (T v : {std::numeric_limits<T>::lowest(), T(0), T(1), std::numeric_limits<T>::max()})
        roundtrip<F>(v);
}
FORMAT_CASE(signed_byte_extremes) {
    integer_extremes<F, std::int8_t>();
}
FORMAT_CASE(unsigned_byte_extremes) {
    integer_extremes<F, std::uint8_t>();
}
FORMAT_CASE(signed_64_extremes) {
    integer_extremes<F, std::int64_t>();
}
FORMAT_CASE(unsigned_64_extremes) {
    integer_extremes<F, std::uint64_t>();
}
FORMAT_CASE(integer_encoding_transitions) {
    for (std::int32_t n :
         {-8193, -8192, -65, -64, -1, 0, 63, 64, 127, 128, 8191, 8192, 16383, 16384})
        roundtrip<F>(n);
}
FORMAT_CASE(float_subnormal_and_extreme) {
    for (float x : {std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::min(),
                    std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()})
        roundtrip<F>(x);
}
FORMAT_CASE(double_neighboring_values) {
    for (double x : {std::nextafter(1., 0.), 1., std::nextafter(1., 2.),
                     std::numeric_limits<double>::denorm_min(), std::numeric_limits<double>::max()})
        roundtrip<F>(x);
}
FORMAT_CASE(negative_zero_sign) {
    auto x = decode<F, double>(encode<F>(-0.0));
    CHECK(x == 0 && std::signbit(x));
}
FORMAT_CASE(boolean_invalid_representation) {
    std::string bytes;
    if constexpr (std::same_as<F, CText>)
        bytes = "TRUE";
    else
        bytes = std::string(1, '\x02');
    REJECTS_AS(CError, decode<F, bool>(bytes));
}
FORMAT_CASE(all_byte_values_in_string) {
    std::string s;
    for (unsigned i = 0; i < 256; ++i)
        s.push_back(static_cast<char>(i));
    roundtrip<F>(s);
}
FORMAT_CASE(utf8_and_delimiters) {
    roundtrip<F>(std::string("\xe2\x98\x83 \xf0\x9f\x98\x80 { ] ; \" \\ \r\n\t"));
}
FORMAT_CASE(empty_string_zero_budget) {
    CContext c;
    c.m_maxString = 0;
    CHECK(decode<F, std::string>(encode<F>(std::string{}, c), c).empty());
}
FORMAT_CASE(string_exact_budget) {
    CContext c;
    c.m_maxString = 3;
    std::string s = "abc";
    CHECK(decode<F, std::string>(encode<F>(s, c), c) == s);
}
FORMAT_CASE(string_write_exceeds_budget) {
    CContext c;
    c.m_maxString = 2;
    REJECTS_AS(CError, encode<F>(std::string("abc"), c));
}
FORMAT_CASE(string_read_exceeds_budget) {
    CContext c;
    c.m_maxString = 2;
    REJECTS_AS(CError, decode<F, std::string>(encode<F>(std::string("abc")), c));
}
FORMAT_CASE(string_truncation_at_each_byte) {
    auto s = encode<F>(std::string("abc\n\""));
    for (std::size_t i = 0; i < s.size(); ++i)
        REJECTS_AS(CError, decode<F, std::string>(s.substr(0, i)));
}
FORMAT_CASE(empty_collection_zero_budget) {
    CContext c;
    c.m_maxCollection = 0;
    std::vector<int> v;
    CHECK(decode<F, decltype(v)>(encode<F>(v, c), c).empty());
}
FORMAT_CASE(collection_exact_budget) {
    CContext c;
    c.m_maxCollection = 3;
    std::vector<int> v{3, 1, 3};
    CHECK(decode<F, decltype(v)>(encode<F>(v, c), c) == v);
}
FORMAT_CASE(collection_write_exceeds_budget) {
    CContext c;
    c.m_maxCollection = 2;
    REJECTS_AS(CError, encode<F>(std::vector<int>{1, 2, 3}, c));
}
FORMAT_CASE(collection_read_exceeds_budget) {
    CContext c;
    c.m_maxCollection = 2;
    REJECTS_AS(CError, decode<F, std::vector<int>>(encode<F>(std::vector<int>{1, 2, 3}), c));
}
FORMAT_CASE(fixed_array_wrong_cardinality) {
    for (auto v : {std::vector<int>{1}, std::vector<int>{1, 2, 3}})
        REJECTS_AS(CError, decode<F, std::array<int, 2>>(encode<F>(v)));
}
FORMAT_CASE(optional_rejects_multiple_elements) {
    REJECTS_AS(CError, decode<F, std::optional<int>>(encode<F>(std::vector<int>{1, 2})));
}
FORMAT_CASE(absent_optional_zero_budget) {
    CContext c;
    c.m_maxCollection = 0;
    std::optional<int> x;
    CHECK(!decode<F, decltype(x)>(encode<F>(x, c), c));
}
FORMAT_CASE(nested_empty_and_present_values) {
    using T = std::vector<std::optional<std::vector<std::string>>>;
    T v{std::nullopt, std::vector<std::string>{}, std::vector<std::string>{"", "a"}};
    roundtrip<F>(v);
}
FORMAT_CASE(collection_truncation_at_each_byte) {
    using T = std::vector<std::string>;
    auto s = encode<F>(T{"abc", "", "xyz"});
    for (std::size_t i = 0; i < s.size(); ++i)
        REJECTS_AS(CError, decode<F, T>(s.substr(0, i)));
}
FORMAT_CASE(nonseekable_input) {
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
    CHECK(CCodec<T, F>::read(in, {}) == x);
}
FORMAT_CASE(failed_output_is_reported) {
    struct CSink : std::streambuf {
        int_type overflow(int_type) override {
            return traits_type::eof();
        }
    } sink;
    std::ostream out(&sink);
    REJECTS_AS(CError, CCodec<std::string, F>::write(out, "data", {}));
}
CASE(text_rejects_numeric_overflow) {
    REJECTS_AS(CError, decode<CText, std::int32_t>("2147483648"));
    REJECTS_AS(CError, decode<CText, std::int32_t>("-2147483649"));
}
CASE(text_rejects_unsigned_negative) {
    REJECTS_AS(CError, decode<CText, std::uint32_t>("-1"));
}
CASE(text_rejects_partial_numeric_tokens) {
    for (std::string s : {"10x", "1.5", "--1", "1e"})
        REJECTS_AS(CError, decode<CText, int>(s));
}
CASE(text_rejects_invalid_escapes) {
    for (std::string s : {R"("\q")", R"("\xG0")", R"("\x0")"})
        REJECTS_AS(CError, decode<CText, std::string>(s));
}
CASE(text_rejects_unescaped_control) {
    REJECTS_AS(CError, decode<CText, std::string>("\"a\nb\""));
}
CASE(wire_rejects_noncanonical_varint) {
    REJECTS_AS(CError, decode<CWire, std::uint32_t>(std::string("\x80\x00", 2)));
}
CASE(wire_rejects_overflowing_varint) {
    REJECTS_AS(CError, decode<CWire, std::uint32_t>(std::string("\xff\xff\xff\xff\x10", 5)));
}
CASE(wire_rejects_unterminated_varint) {
    REJECTS_AS(CError, decode<CWire, std::uint64_t>(std::string(10, '\x80')));
}
CASE(binary_rejects_short_scalar) {
    REJECTS_AS(CError, decode<CBinary, std::uint64_t>(std::string(7, '\0')));
}
int main(int argc, char** argv_ptr) {
    return contracts::run(argc, argv_ptr);
}
