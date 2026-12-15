#include <lo6rs/lo6rs.hpp>
#include <iostream>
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
struct CFrameInfo : CObject {
    std::int32_t m_offset = 7;
    LO6RS_DECLARE_CLASS(CFrameInfo, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CFrameInfo, CUnknownFrameInfo, "UnknownFrameInfo",
                                  "Unknown Frame Info")
struct CSequenceInfo : CObject {
    std::shared_ptr<CFrameInfo> m_pFrame = std::make_shared<CFrameInfo>();
    LO6RS_DECLARE_CLASS(CSequenceInfo, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CFrameInfo, "FrameInfo", "Frame Info")
LO6RS_PROPERTY_NAMED(m_offset, "offset", "Offset", integer_type<std::int32_t>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CSequenceInfo, "SequenceInfo", "Sequence Info")
LO6RS_PROPERTY_NAMED(m_pFrame, "frame", "Frame", shared_object_type<CFrameInfo>());
LO6RS_END_CLASS()
class CNonseekable : public std::streambuf {
    std::string m_bytes;

public:
    explicit CNonseekable(std::string bytes) : m_bytes(std::move(bytes)) {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }
};
int main() {
    try {
        CSequenceInfo sequence;
        CFrameInfo other;
        other.m_offset = -9;
        const std::array<const CObject*, 2> roots{&sequence, &other};
        const std::string expected = R"("Sequence Info" {
    "Frame" = "Frame Info" {
        "Offset" = 7;
    };
}
"Frame Info" {
    "Offset" = -9;
}
)";
        auto& text = format<CText>();
        auto section = encode_tree_section(roots, text);
        LO6RS_TEST_CHECK(section == expected);
        // Synthetic mixed asset envelope: little-endian byte length, two
        // reflected roots, then raw binary bytes. No seek or read-ahead.
        const std::string pixels("\x00\xff\x20\x0a", 4);
        std::ostringstream mixed;
        CCodec<std::uint32_t, CBinary>::write(mixed, static_cast<std::uint32_t>(section.size()),
                                              {});
        mixed << section << pixels;
        CNonseekable buffer(mixed.str());
        std::istream in(&buffer);
        const auto n = CCodec<std::uint32_t, CBinary>::read(in, {});
        auto copies = read_tree_section(in, n, text);
        LO6RS_TEST_CHECK(copies.size() == 2);
        LO6RS_TEST_CHECK(dynamic_cast<CSequenceInfo&>(*copies[0]).m_pFrame->m_offset == 7);
        LO6RS_TEST_CHECK(dynamic_cast<CFrameInfo&>(*copies[1]).m_offset == -9);
        LO6RS_TEST_CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == pixels);
        for (auto f_ptr : {&format<CBinary>(), &format<CWire>()}) {
            std::ostringstream singles;
            for (auto root_ptr : roots)
                write_tree(singles, *root_ptr, *f_ptr);
            auto bytes = encode_tree_section(roots, *f_ptr);
            LO6RS_TEST_CHECK(bytes == singles.str());
            CNonseekable binary_buffer(bytes + pixels);
            std::istream binary(&binary_buffer);
            auto decoded = read_tree_section(binary, bytes.size(), *f_ptr);
            LO6RS_TEST_CHECK(decoded.size() == 2 &&
                             dynamic_cast<CFrameInfo&>(*decoded[1]).m_offset == -9);
            LO6RS_TEST_CHECK(std::string(std::istreambuf_iterator<char>(binary), {}) == pixels);
            std::istringstream cut(bytes + pixels);
            LO6RS_TEST_THROWS(read_tree_section(cut, bytes.size() - 1, *f_ptr));
            LO6RS_TEST_CHECK(cut.peek() == static_cast<unsigned char>(bytes.back()));
        }
        // Exact byte boundary: trailing whitespace is text framing, other
        // trailing bytes must be a complete root or a failure.
        auto read = [&](std::string bytes, std::size_t size, CContext c = {}) {
            std::istringstream s(std::move(bytes));
            return read_tree_section(s, size, text, c);
        };
        LO6RS_TEST_CHECK(read(expected + " \t\n", expected.size() + 3).size() == 2);
        LO6RS_TEST_CHECK(read(" \t\n", 3).empty());
        LO6RS_TEST_CHECK(read("", 0).empty());
        LO6RS_TEST_CHECK(encode_tree_section({}, text).empty());
        LO6RS_TEST_THROWS(read(expected, expected.size() + 1));
        LO6RS_TEST_THROWS(read(expected, expected.size() - 2));
        CNonseekable truncated_buffer(expected + pixels);
        std::istream truncated(&truncated_buffer);
        LO6RS_TEST_THROWS(read_tree_section(truncated, expected.size() - 2, text));
        LO6RS_TEST_CHECK(truncated.peek() == '}');
        LO6RS_TEST_THROWS(read(expected + "x", expected.size() + 1));
        LO6RS_TEST_THROWS(read(expected + "\"\"", expected.size() + 2));
        CContext limited;
        limited.limits().m_maxCollection = 2; // three actual objects across two roots
        LO6RS_TEST_THROWS(read(expected, expected.size(), limited));
        LO6RS_TEST_THROWS(encode_tree_section(roots, text, limited));
        limited.limits().m_maxCollection = 3;
        LO6RS_TEST_CHECK(read(expected, expected.size(), limited).size() == 2);
        limited.limits().m_maxGraphBytes = expected.size() - 1;
        std::istringstream untouched(expected);
        LO6RS_TEST_THROWS(read_tree_section(untouched, expected.size(), text, limited));
        LO6RS_TEST_CHECK(untouched.peek() == '"');
        LO6RS_TEST_THROWS(encode_tree_section(roots, text, limited));
        const std::array<const CObject*, 2> repeated{&sequence, sequence.m_pFrame.get()};
        LO6RS_TEST_THROWS(encode_tree_section(repeated, text));
        const std::array<const CObject*, 1> null{nullptr};
        LO6RS_TEST_THROWS(encode_tree_section(null, text));
        std::istringstream wrong_base(expected);
        LO6RS_TEST_THROWS(read_tree_section(wrong_base, expected.size(), text, {},
                                            CFrameInfo::GetStaticClassInfo()));
        std::cout << "tree sections PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
