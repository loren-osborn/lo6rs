#include <lo6rs/serialization.hpp>
#include <sstream>
#include <iostream>
#include <random>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct Record : CObject {
    std::int32_t number = 0x12345678;
    bool flag = true;
    std::string name = "A\n\"B";
    LO6RS_DECLARE_CLASS(Record, CObject);
};
LO6RS_BEGIN_CLASS(Record, "Record")
LO6RS_PROPERTY(number, "Number", integer_type<std::int32_t>());
LO6RS_PROPERTY(flag, "Flag", boolean_type());
LO6RS_PROPERTY(name, "Name", string_type());
LO6RS_END_CLASS()
// No seeking support: standard streambuf default seekoff/seekpos fail.
class Nonseekable : public std::streambuf {
    std::string m_bytes;

public:
    explicit Nonseekable(std::string s) : m_bytes(std::move(s)) {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }
};
int main() {
    try {
        CHECK(formats().front() == &format<Text>());
        CHECK(format<Text>().sequence_has_item && format<Text>().tree_class_read &&
              format<Text>().inline_graph && format<Text>().named_enumerations);
        Record r;
        std::ostringstream text, bin, wire;
        write_object(text, r, format<Text>());
        write_object(bin, r, format<Binary>());
        write_object(wire, r, format<Wire>());
        CHECK(text.str() == "{\n    \"Number\" = 305419896;\n    \"Flag\" = true;\n    \"Name\" = "
                            "\"A\\n\\\"B\";\n}");
        CHECK(bin.str() == std::string("\x78\x56\x34\x12\x01\x04\x00\x00\x00"
                                       "A\n\"B",
                                       13));
        CHECK(wire.str() == std::string("\xf0\xd9\xa2\xa3\x02\x01\x04"
                                        "A\n\"B",
                                        11));
        for (auto f : formats()) {
            std::ostringstream s;
            write_object(s, r, *f);
            Nonseekable buf(s.str());
            std::istream in(&buf);
            Record d;
            d.number = 0;
            read_object(in, d, *f);
            CHECK(d.number == r.number && d.name == r.name && d.flag);
        }
        Context c;
        std::mt19937_64 rng(82);
        for (int i = 0; i < 2000; ++i) {
            auto n = std::bit_cast<std::int64_t>(rng());
            std::stringstream b, w, t;
            Codec<std::int64_t, Binary>::write(b, n, c);
            Codec<std::int64_t, Wire>::write(w, n, c);
            Codec<std::int64_t, Text>::write(t, n, c);
            CHECK(Codec<std::int64_t, Binary>::read(b, c) == n);
            CHECK(Codec<std::int64_t, Wire>::read(w, c) == n);
            CHECK(Codec<std::int64_t, Text>::read(t, c) == n);
        }
        for (auto n : {INT64_MIN, INT64_MAX, std::int64_t(-1), std::int64_t(0), std::int64_t(1)}) {
            std::stringstream w;
            Codec<std::int64_t, Wire>::write(w, n, c);
            CHECK(Codec<std::int64_t, Wire>::read(w, c) == n);
        }
        std::istringstream bad_var(std::string("\x80\x00", 2));
        THROWS(Codec<std::uint32_t, Wire>::read(bad_var, c));
        std::istringstream overflow(std::string("\xff\xff\xff\xff\x1f", 5));
        THROWS(Codec<std::uint32_t, Wire>::read(overflow, c));
        std::istringstream truncated(std::string("\x80", 1));
        THROWS(Codec<std::uint32_t, Wire>::read(truncated, c));
        std::istringstream bad_bool(std::string("\x02", 1));
        THROWS(Codec<bool, Binary>::read(bad_bool, c));
        Context limited;
        limited.max_string = 2;
        std::stringstream big;
        Codec<std::string, Wire>::write(big, "abc", c);
        THROWS(Codec<std::string, Wire>::read(big, limited));
        std::istringstream bad_escape("\"a\\q\"");
        THROWS(Codec<std::string, Text>::read(bad_escape, c));
        std::istringstream bad_number("9223372036854775808");
        THROWS(Codec<std::int64_t, Text>::read(bad_number, c));
        std::cout << "formats: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
