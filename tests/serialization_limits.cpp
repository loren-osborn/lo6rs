#include <lo6rs/lo6rs.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <iostream>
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
        } catch (const CError&) {                                                                   \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
using Data = std::vector<std::optional<std::array<int, 2>>>;
struct CValues : CObject {
    Data data{std::array<int, 2>{1, 2}};
    LO6RS_DECLARE_CLASS(CValues, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CValues, "Values", "Values")
LO6RS_PROPERTY(data, "Data",
               sequence_type<std::optional<std::array<int, 2>>>(
                   optional_type(array_type<int, 2>(integer_type<int>()))));
LO6RS_END_CLASS()
struct CFields : CObject {
    int a = 1, b = 2, c = 3;
    LO6RS_DECLARE_CLASS(CFields, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CFields, "Fields", "Fields") LO6RS_PROPERTY(a, "Alpha", integer_type<int>());
LO6RS_PROPERTY(b, "Beta", integer_type<int>());
LO6RS_PROPERTY(c, "Gamma", integer_type<int>());
LO6RS_END_CLASS()
template <class F> void direct() {
    CContext normal;
    Data v{std::array<int, 2>{3, 4}};
    std::stringstream stream;
    CCodec<Data, F>::write(stream, v, normal);
    CContext shallow;
    shallow.m_maxDepth = 2;
    THROWS(CCodec<Data, F>::read(stream, shallow));
    std::ostringstream out;
    THROWS(CCodec<Data, F>::write(out, v, shallow));
    CContext zero;
    zero.m_maxCollection = 0;
    std::optional<int> value = 4;
    std::stringstream opt;
    CCodec<std::optional<int>, F>::write(opt, value, normal);
    THROWS(CCodec<std::optional<int>, F>::read(opt, zero));
    std::ostringstream optout;
    THROWS(CCodec<std::optional<int>, F>::write(optout, value, zero));
}
// Short reads and writes must charge only the bytes actually transferred.
class CShortOutput final : public std::streambuf {
protected:
    std::streamsize xsputn(const char*, std::streamsize n) override {
        return std::min<std::streamsize>(n, 1);
    }
};
void byte_budget() {
    using serialization::detail::CLimitedInput;
    using serialization::detail::CLimitedOutput;
    using Traits = std::char_traits<char>;
    std::stringbuf destination;
    std::size_t budget = 3;
    CLimitedOutput output(&destination, budget);
    CHECK(output.sputn("abcd", 4) == 0 && budget == 3 && destination.str().empty());
    CHECK(output.sputc('a') == Traits::to_int_type('a') && budget == 2);
    CHECK(output.sputn("bc", 2) == 2 && budget == 0);
    CHECK(output.sputc('d') == Traits::eof());
    CHECK(output.sputn("d", 1) == 0 && destination.str() == "abc");
    CShortOutput short_output;
    budget = 3;
    CLimitedOutput partial(&short_output, budget);
    CHECK(partial.sputn("abc", 3) == 1 && budget == 2);
    CHECK(partial.sputc('x') == Traits::eof() && budget == 2);

    std::stringbuf source("abcd");
    CLimitedInput input(&source, 3);
    CHECK(input.sgetc() == Traits::to_int_type('a') && input.remaining() == 3);
    CHECK(input.sbumpc() == Traits::to_int_type('a') && input.remaining() == 2);
    char buffer[4]{};
    CHECK(input.sgetn(buffer, 0) == 0 && input.remaining() == 2);
    CHECK(input.sgetn(buffer, 4) == 2 && std::string_view(buffer, 2) == "bc");
    CHECK(input.remaining() == 0 && input.sgetc() == Traits::eof());
    CHECK(input.sbumpc() == Traits::eof() && input.sgetn(buffer, 1) == 0);
    CHECK(source.sgetc() == Traits::to_int_type('d'));
    CLimitedInput short_input(&source, 3);
    CHECK(short_input.sgetn(buffer, 3) == 1 && buffer[0] == 'd');
    CHECK(short_input.remaining() == 2 && short_input.sbumpc() == Traits::eof());
    CHECK(short_input.remaining() == 2);
}
int main() {
    try {
        byte_budget();
        direct<CText>();
        direct<CBinary>();
        direct<CWire>();
        CValues x;
        for (auto f : formats()) {
            CContext full;
            full.m_maxDepth = 4;
            std::stringstream s;
            write_object(s, x, *f, full);
            CValues y;
            y.data.clear();
            read_object(s, y, *f, full);
            CHECK(y.data == x.data);
            CContext shallow;
            shallow.m_maxDepth = 3;
            std::stringstream out;
            THROWS(write_object(out, x, *f, shallow));
            std::stringstream valid;
            write_object(valid, x, *f, full);
            y.data.clear();
            THROWS(read_object(valid, y, *f, shallow));
            CHECK(y.data.empty());
        }
        CFields fields;
        for (auto f : formats()) {
            std::stringstream good;
            write_object(good, fields, *f);
            CContext small;
            small.m_maxCollection = 2;
            std::stringstream bad;
            THROWS(write_object(bad, fields, *f, small));
            CHECK(bad.str().empty());
            CFields unchanged;
            unchanged.a = 9;
            THROWS(read_object(good, unchanged, *f, small));
            CHECK(unchanged.a == 9);
        }
        CContext short_name;
        short_name.m_maxString = 4;
        std::stringstream short_out;
        THROWS(write_object(short_out, fields, format<CText>(), short_name));
        CHECK(short_out.str().empty());
        CContext preserve;
        preserve.m_unknownFields = UnknownFieldPolicy::PRESERVE;
        std::istringstream extended(R"({"Alpha"=1;"Beta"=2;"Gamma"=3;"Future"=4;})");
        read_object(extended, fields, format<CText>(), preserve);
        CContext three;
        three.m_maxCollection = 3;
        std::stringstream too_many;
        THROWS(write_object(too_many, fields, format<CText>(), three));
        CHECK(too_many.str().empty());
        auto invalid = std::make_unique<CGenericData>(*fields.genericData());
        invalid->m_properties.push_back(invalid->m_properties.front());
        fields.replaceGenericData(std::move(invalid));
        std::stringstream duplicate;
        THROWS(write_object(duplicate, fields, format<CText>()));
        CHECK(duplicate.str().empty());
        std::cout << "serialization nesting limits PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
