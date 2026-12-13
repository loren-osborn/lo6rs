#include <lo6rs/serialization.hpp>
#include <sstream>
#include <iostream>
#include <random>

namespace lo6rs_test_formats {

using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CRecord : CObject {
    std::int32_t m_number = 0x12345678;
    bool m_bFlag = true;
    std::string m_name = "A\n\"B";
    LO6RS_DECLARE_CLASS(CRecord, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CRecord, "Record", "Record")
LO6RS_PROPERTY_NAMED(m_number, "number", "Number", integer_type<std::int32_t>());
LO6RS_PROPERTY_NAMED(m_bFlag, "flag", "Flag", boolean_type());
LO6RS_PROPERTY_NAMED(m_name, "name", "Name", string_type());
LO6RS_END_CLASS()
// No seeking support: standard streambuf default seekoff/seekpos fail.
class CNonseekable : public std::streambuf {
    std::string m_bytes;

public:
    explicit CNonseekable(std::string s) : m_bytes(std::move(s)) {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }
};
int run() {
    try {
        LO6RS_TEST_CHECK(formats().front() == &format<CText>());
        LO6RS_TEST_CHECK(format<CText>().m_pSequenceHasItem && format<CText>().m_pTreeClassRead &&
                         format<CText>().m_pInlineGraph && format<CText>().m_bNamedEnumerations);
        CRecord r;
        std::ostringstream text, bin, wire;
        write_object(text, r, format<CText>());
        write_object(bin, r, format<CBinary>());
        write_object(wire, r, format<CWire>());
        LO6RS_TEST_CHECK(text.str() ==
                         "{\n    \"Number\" = 305419896;\n    \"Flag\" = true;\n    \"Name\" = "
                         "\"A\\n\\\"B\";\n}");
        LO6RS_TEST_CHECK(bin.str() == std::string("\x78\x56\x34\x12\x01\x04\x00\x00\x00"
                                                  "A\n\"B",
                                                  13));
        LO6RS_TEST_CHECK(wire.str() == std::string("\xf0\xd9\xa2\xa3\x02\x01\x04"
                                                   "A\n\"B",
                                                   11));
        for (auto f_ptr : formats()) {
            std::ostringstream s;
            write_object(s, r, *f_ptr);
            CNonseekable buf(s.str());
            std::istream in(&buf);
            CRecord d;
            d.m_number = 0;
            read_object(in, d, *f_ptr);
            LO6RS_TEST_CHECK(d.m_number == r.m_number && d.m_name == r.m_name && d.m_bFlag);
        }
        CContext c;
        std::mt19937_64 rng(82);
        for (int i = 0; i < 2000; ++i) {
            auto n = std::bit_cast<std::int64_t>(rng());
            std::stringstream b, w, t;
            CCodec<std::int64_t, CBinary>::write(b, n, c);
            CCodec<std::int64_t, CWire>::write(w, n, c);
            CCodec<std::int64_t, CText>::write(t, n, c);
            LO6RS_TEST_CHECK(CCodec<std::int64_t, CBinary>::read(b, c) == n);
            LO6RS_TEST_CHECK(CCodec<std::int64_t, CWire>::read(w, c) == n);
            LO6RS_TEST_CHECK(CCodec<std::int64_t, CText>::read(t, c) == n);
        }
        for (auto n : {INT64_MIN, INT64_MAX, std::int64_t(-1), std::int64_t(0), std::int64_t(1)}) {
            std::stringstream w;
            CCodec<std::int64_t, CWire>::write(w, n, c);
            LO6RS_TEST_CHECK(CCodec<std::int64_t, CWire>::read(w, c) == n);
        }
        std::istringstream bad_var(std::string("\x80\x00", 2));
        LO6RS_TEST_THROWS(CCodec<std::uint32_t, CWire>::read(bad_var, c));
        std::istringstream overflow(std::string("\xff\xff\xff\xff\x1f", 5));
        LO6RS_TEST_THROWS(CCodec<std::uint32_t, CWire>::read(overflow, c));
        std::istringstream truncated(std::string("\x80", 1));
        LO6RS_TEST_THROWS(CCodec<std::uint32_t, CWire>::read(truncated, c));
        std::istringstream bad_bool(std::string("\x02", 1));
        LO6RS_TEST_THROWS(CCodec<bool, CBinary>::read(bad_bool, c));
        CContext limited;
        limited.limits().m_maxString = 2;
        std::stringstream big;
        CCodec<std::string, CWire>::write(big, "abc", c);
        LO6RS_TEST_THROWS(CCodec<std::string, CWire>::read(big, limited));
        std::istringstream bad_escape("\"a\\q\"");
        LO6RS_TEST_THROWS(CCodec<std::string, CText>::read(bad_escape, c));
        std::istringstream bad_number("9223372036854775808");
        LO6RS_TEST_THROWS(CCodec<std::int64_t, CText>::read(bad_number, c));
        std::cout << "formats: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_formats

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_formats::run();
}
#endif
