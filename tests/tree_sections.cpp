#include <lo6rs/lo6rs.hpp>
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
struct CFrameInfo : CObject {
    std::int32_t offset = 7;
    LO6RS_DECLARE_CLASS(CFrameInfo, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CFrameInfo, CUnknownFrameInfo, "UnknownFrameInfo", "Unknown Frame Info")
struct CSequenceInfo : CObject {
    std::shared_ptr<CFrameInfo> frame = std::make_shared<CFrameInfo>();
    LO6RS_DECLARE_CLASS(CSequenceInfo, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CFrameInfo, "FrameInfo", "Frame Info")
LO6RS_PROPERTY(offset, "Offset", integer_type<std::int32_t>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CSequenceInfo, "SequenceInfo", "Sequence Info")
LO6RS_PROPERTY(frame, "Frame", shared_object_type<CFrameInfo>());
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
        other.offset = -9;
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
        CHECK(section == expected);
        // Synthetic mixed asset envelope: little-endian byte length, two
        // reflected roots, then raw binary bytes. No seek or read-ahead.
        const std::string pixels("\x00\xff\x20\x0a", 4);
        std::ostringstream mixed;
        CCodec<std::uint32_t, CBinary>::write(mixed, static_cast<std::uint32_t>(section.size()), {});
        mixed << section << pixels;
        CNonseekable buffer(mixed.str());
        std::istream in(&buffer);
        const auto n = CCodec<std::uint32_t, CBinary>::read(in, {});
        auto copies = read_tree_section(in, n, text);
        CHECK(copies.size() == 2);
        CHECK(dynamic_cast<CSequenceInfo&>(*copies[0]).frame->offset == 7);
        CHECK(dynamic_cast<CFrameInfo&>(*copies[1]).offset == -9);
        CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == pixels);
        for (auto f : {&format<CBinary>(), &format<CWire>()}) {
            std::ostringstream singles;
            for (auto root : roots)
                write_tree(singles, *root, *f);
            auto bytes = encode_tree_section(roots, *f);
            CHECK(bytes == singles.str());
            CNonseekable binary_buffer(bytes + pixels);
            std::istream binary(&binary_buffer);
            auto decoded = read_tree_section(binary, bytes.size(), *f);
            CHECK(decoded.size() == 2 && dynamic_cast<CFrameInfo&>(*decoded[1]).offset == -9);
            CHECK(std::string(std::istreambuf_iterator<char>(binary), {}) == pixels);
            std::istringstream cut(bytes + pixels);
            THROWS(read_tree_section(cut, bytes.size() - 1, *f));
            CHECK(cut.peek() == static_cast<unsigned char>(bytes.back()));
        }
        // Exact byte boundary: trailing whitespace is text framing, other
        // trailing bytes must be a complete root or a failure.
        auto read = [&](std::string bytes, std::size_t size, CContext c = {}) {
            std::istringstream s(std::move(bytes));
            return read_tree_section(s, size, text, c);
        };
        CHECK(read(expected + " \t\n", expected.size() + 3).size() == 2);
        CHECK(read(" \t\n", 3).empty());
        CHECK(read("", 0).empty());
        CHECK(encode_tree_section({}, text).empty());
        THROWS(read(expected, expected.size() + 1));
        THROWS(read(expected, expected.size() - 2));
        CNonseekable truncated_buffer(expected + pixels);
        std::istream truncated(&truncated_buffer);
        THROWS(read_tree_section(truncated, expected.size() - 2, text));
        CHECK(truncated.peek() == '}');
        THROWS(read(expected + "x", expected.size() + 1));
        THROWS(read(expected + "\"\"", expected.size() + 2));
        CContext limited;
        limited.m_maxCollection = 2; // three actual objects across two roots
        THROWS(read(expected, expected.size(), limited));
        THROWS(encode_tree_section(roots, text, limited));
        limited.m_maxCollection = 3;
        CHECK(read(expected, expected.size(), limited).size() == 2);
        limited.m_maxGraphBytes = expected.size() - 1;
        std::istringstream untouched(expected);
        THROWS(read_tree_section(untouched, expected.size(), text, limited));
        CHECK(untouched.peek() == '"');
        THROWS(encode_tree_section(roots, text, limited));
        const std::array<const CObject*, 2> repeated{&sequence, sequence.frame.get()};
        THROWS(encode_tree_section(repeated, text));
        const std::array<const CObject*, 1> null{nullptr};
        THROWS(encode_tree_section(null, text));
        std::istringstream wrong_base(expected);
        THROWS(read_tree_section(wrong_base, expected.size(), text, {},
                                 CFrameInfo::staticClassInfo()));
        std::cout << "tree sections PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
