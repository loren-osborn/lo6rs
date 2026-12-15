#include <lo6rs/lo6rs.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <iostream>

namespace lo6rs_test_serialization_limits {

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
        } catch (const CLegacyException&) {                                                                  \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
using Data = std::vector<std::optional<std::array<int, 2>>>;
struct CValues : CObject {
    Data m_data{std::array<int, 2>{1, 2}};
    LO6RS_DECLARE_CLASS(CValues, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CValues, "Values", "Values")
LO6RS_PROPERTY_NAMED(m_data, "data", "Data",
                     sequence_type<std::optional<std::array<int, 2>>>(
                         optional_type(array_type<int, 2>(integer_type<int>()))));
LO6RS_END_CLASS()
struct CFields : CObject {
    int m_a = 1, m_b = 2, m_c = 3;
    LO6RS_DECLARE_CLASS(CFields, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CFields, "Fields", "Fields")
LO6RS_PROPERTY_NAMED(m_a, "a", "Alpha", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_b, "b", "Beta", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_c, "c", "Gamma", integer_type<int>());
LO6RS_END_CLASS()
template <class F> void direct() {
    CContext normal;
    Data v{std::array<int, 2>{3, 4}};
    std::stringstream stream;
    CCodec<Data, F>::write(stream, v, normal);
    CContext shallow;
    shallow.limits().m_maxDepth = 2;
    LO6RS_TEST_THROWS(CCodec<Data, F>::read(stream, shallow));
    std::ostringstream out;
    LO6RS_TEST_THROWS(CCodec<Data, F>::write(out, v, shallow));
    CContext zero;
    zero.limits().m_maxCollection = 0;
    std::optional<int> value = 4;
    std::stringstream opt;
    CCodec<std::optional<int>, F>::write(opt, value, normal);
    LO6RS_TEST_THROWS(CCodec<std::optional<int>, F>::read(opt, zero));
    std::ostringstream optout;
    LO6RS_TEST_THROWS(CCodec<std::optional<int>, F>::write(optout, value, zero));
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
    LO6RS_TEST_CHECK(output.sputn("abcd", 4) == 0 && budget == 3 && destination.str().empty());
    LO6RS_TEST_CHECK(output.sputc('a') == Traits::to_int_type('a') && budget == 2);
    LO6RS_TEST_CHECK(output.sputn("bc", 2) == 2 && budget == 0);
    LO6RS_TEST_CHECK(output.sputc('d') == Traits::eof());
    LO6RS_TEST_CHECK(output.sputn("d", 1) == 0 && destination.str() == "abc");
    CShortOutput short_output;
    budget = 3;
    CLimitedOutput partial(&short_output, budget);
    LO6RS_TEST_CHECK(partial.sputn("abc", 3) == 1 && budget == 2);
    LO6RS_TEST_CHECK(partial.sputc('x') == Traits::eof() && budget == 2);

    std::stringbuf source("abcd");
    CLimitedInput input(&source, 3);
    LO6RS_TEST_CHECK(input.sgetc() == Traits::to_int_type('a') && input.remaining() == 3);
    LO6RS_TEST_CHECK(input.sbumpc() == Traits::to_int_type('a') && input.remaining() == 2);
    char buffer[4]{};
    LO6RS_TEST_CHECK(input.sgetn(buffer, 0) == 0 && input.remaining() == 2);
    LO6RS_TEST_CHECK(input.sgetn(buffer, 4) == 2 && std::string_view(buffer, 2) == "bc");
    LO6RS_TEST_CHECK(input.remaining() == 0 && input.sgetc() == Traits::eof());
    LO6RS_TEST_CHECK(input.sbumpc() == Traits::eof() && input.sgetn(buffer, 1) == 0);
    LO6RS_TEST_CHECK(source.sgetc() == Traits::to_int_type('d'));
    CLimitedInput short_input(&source, 3);
    LO6RS_TEST_CHECK(short_input.sgetn(buffer, 3) == 1 && buffer[0] == 'd');
    LO6RS_TEST_CHECK(short_input.remaining() == 2 && short_input.sbumpc() == Traits::eof());
    LO6RS_TEST_CHECK(short_input.remaining() == 2);
}
int run() {
    try {
        byte_budget();
        direct<CText>();
        direct<CBinary>();
        direct<CWire>();
        CValues x;
        for (auto f_ptr : formats()) {
            CContext full;
            full.limits().m_maxDepth = 4;
            std::stringstream s;
            write_object(s, x, *f_ptr, full);
            CValues y;
            y.m_data.clear();
            read_object(s, y, *f_ptr, full);
            LO6RS_TEST_CHECK(y.m_data == x.m_data);
            CContext shallow;
            shallow.limits().m_maxDepth = 3;
            std::stringstream out;
            LO6RS_TEST_THROWS(write_object(out, x, *f_ptr, shallow));
            std::stringstream valid;
            write_object(valid, x, *f_ptr, full);
            y.m_data.clear();
            LO6RS_TEST_THROWS(read_object(valid, y, *f_ptr, shallow));
            LO6RS_TEST_CHECK(y.m_data.empty());
        }
        CFields fields;
        for (auto f_ptr : formats()) {
            std::stringstream good;
            write_object(good, fields, *f_ptr);
            CContext small;
            small.limits().m_maxCollection = 2;
            std::stringstream bad;
            LO6RS_TEST_THROWS(write_object(bad, fields, *f_ptr, small));
            LO6RS_TEST_CHECK(bad.str().empty());
            CFields unchanged;
            unchanged.m_a = 9;
            LO6RS_TEST_THROWS(read_object(good, unchanged, *f_ptr, small));
            LO6RS_TEST_CHECK(unchanged.m_a == 9);
        }
        CContext short_name;
        short_name.limits().m_maxString = 4;
        std::stringstream short_out;
        LO6RS_TEST_THROWS(write_object(short_out, fields, format<CText>(), short_name));
        LO6RS_TEST_CHECK(short_out.str().empty());
        CContext preserve;
        preserve.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
        std::istringstream extended(R"({"Alpha"=1;"Beta"=2;"Gamma"=3;"Future"=4;})");
        read_object(extended, fields, format<CText>(), preserve);
        CContext three;
        three.limits().m_maxCollection = 3;
        std::stringstream too_many;
        LO6RS_TEST_THROWS(write_object(too_many, fields, format<CText>(), three));
        LO6RS_TEST_CHECK(too_many.str().empty());
        auto invalid_ptr = std::make_unique<CGenericData>(*fields.genericData());
        invalid_ptr->m_properties.push_back(invalid_ptr->m_properties.front());
        fields.replaceGenericData(std::move(invalid_ptr));
        std::stringstream duplicate;
        LO6RS_TEST_THROWS(write_object(duplicate, fields, format<CText>()));
        LO6RS_TEST_CHECK(duplicate.str().empty());
        std::cout << "serialization nesting limits PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_serialization_limits

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_serialization_limits::run();
}
#endif
