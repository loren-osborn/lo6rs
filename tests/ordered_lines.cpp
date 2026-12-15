#include <lo6rs/stream/ordered_lines.hpp>
#include <iostream>
#include <sstream>
#include <source_location>

using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("ordered line check failed at " + std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected ordered line rejection");
}
class CNonseekableInput : public std::stringbuf {
public:
    explicit CNonseekableInput(std::string bytes) : std::stringbuf(std::move(bytes)) {}

private:
    pos_type seekoff(off_type, std::ios_base::seekdir, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
    pos_type seekpos(pos_type, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
};
auto read(const COrderedLineGrammar& grammar, const std::string& bytes, const CContext& c = {}) {
    CNonseekableInput buffer(bytes + "!");
    std::istream input(&buffer);
    auto result = grammar.read(input, bytes.size(), c);
    check(input.get() == '!');
    return result;
}
std::string encode(const COrderedLineGrammar& grammar, const COrderedLineDocument& document,
                   const CContext& c = {}) {
    std::ostringstream out;
    grammar.write(out, document, c);
    return out.str();
}
void exercise() {
    COrderedLineOptions options;
    options.m_lineEnding = "\r\n";
    options.m_separator = "::";
    options.m_open = "BEGIN";
    options.m_close = "END";
    options.m_nullToken = "NULL";
    options.m_indentUnit = "  ";
    options.m_bAllowOpaque = true;
    const COrderedLineGrammar grammar(options);
    const std::string bytes = "Root::Type\r\nBEGIN\r\n  Item::\r\n  Item::NULL\r\n"
                              "  Item::a::b\r\n  Child::Nested\r\n  BEGIN\r\n"
                              "    Key:: v \r\n  END\r\n  !opaque\r\n\r\nEND\r\n";
    const auto document = read(grammar, bytes);
    const auto& lines = document.records();
    check(lines.size() == 12);
    check(lines[0].name() == "Root" && !lines[0].parent() && lines[0].depth() == 0);
    check(lines[1].kind() == OrderedLineKind::OPEN && lines[1].parent() == 0);
    check(lines[2].name() == "Item" && lines[2].value().empty() &&
          lines[2].kind() == OrderedLineKind::FIELD);
    check(lines[3].name() == "Item" && lines[3].kind() == OrderedLineKind::NULL_FIELD);
    check(lines[4].name() == "Item" && lines[4].value() == "a::b" && lines[4].parent() == 0);
    check(lines[7].parent() == 5 && lines[7].depth() == 2 && lines[7].value() == " v ");
    check(lines[8].kind() == OrderedLineKind::CLOSE && lines[8].parent() == 5);
    check(lines[9].kind() == OrderedLineKind::OPAQUE && lines[10].kind() == OrderedLineKind::BLANK);
    check(lines[11].parent() == 0 && lines[11].depth() == 0);
    check(encode(grammar, document) == bytes);
    std::ostringstream formatted;
    formatted.width(50);
    grammar.write(formatted, document);
    check(formatted.str() == bytes);
    auto edited = grammar.withValue(document, 3, "new::value");
    auto expected = bytes;
    expected.replace(expected.find("Item::NULL"), std::string("Item::NULL").size(),
                     "Item::new::value");
    check(encode(grammar, edited) == expected && encode(grammar, document) == bytes);
    check(edited.records()[3].kind() == OrderedLineKind::FIELD);
    check(grammar.withValue(edited, 3, "NULL").records()[3].kind() == OrderedLineKind::NULL_FIELD);
    rejects([&] { grammar.withValue(document, 0, "NULL"); });
    rejects([&] { grammar.withValue(document, 3, "x\r\nEND"); });
    rejects([&] { grammar.withValue(document, 3, std::string("x\0", 2)); });
    rejects([&] { grammar.withValue(document, 1, "x"); });
    rejects([&] { grammar.withValue(document, 100, "x"); });
    rejects([&] { lines[1].name(); });
    rejects([&] { encode(COrderedLineGrammar{}, document); });
    for (std::size_t size = 1; size < bytes.size(); ++size) {
        // A prefix ending after the root header is a complete lexical document.
        if (size == std::string("Root::Type\r\n").size())
            continue;
        rejects([&] { read(grammar, bytes.substr(0, size)); });
    }
    for (const auto& invalid :
         {"BEGIN\r\n", "END\r\n", "::value\r\n", "X::a\n", "X::a\rX\r\n",
          "X::a\r\nBEGIN\r\nX::b\r\nEND\r\n", "X::NULL\r\nBEGIN\r\nEND\r\n",
          "X::a\r\n\r\nBEGIN\r\nEND\r\n", "X::a\r\nBEGIN\r\n  BEGIN\r\nEND\r\n"})
        rejects([&] { read(grammar, invalid); });
    std::istringstream short_input("X::a\r\n");
    rejects([&] { grammar.read(short_input, 20); });
    CContext limits;
    limits.limits().m_maxGraphBytes = bytes.size();
    limits.limits().m_maxCollection = lines.size();
    limits.limits().m_maxDepth = 3;
    limits.limits().m_maxString = 15;
    check(encode(grammar, read(grammar, bytes, limits), limits) == bytes);
    rejects([&] { grammar.withValue(document, 2, "extra", limits); });
    for (const auto field :
         {&CSerializationLimits::m_maxGraphBytes, &CSerializationLimits::m_maxCollection,
          &CSerializationLimits::m_maxDepth, &CSerializationLimits::m_maxString}) {
        auto small = limits;
        small.limits().*field = 1;
        rejects([&] { read(grammar, bytes, small); });
        std::ostringstream out;
        rejects([&] { grammar.write(out, document, small); });
        check(out.str().empty());
    }
}
void directFields() {
    COrderedLineOptions options;
    options.m_separator = "::";
    options.m_lineEnding = "\r\n";
    options.m_nullToken = "NULL";
    const COrderedLineGrammar grammar(options);
    const auto first = grammar.encodeField("Item", std::string_view(""), 8);
    const auto second = grammar.encodeField("Item", std::nullopt, 12);
    check(first == "Item::\r\n" && second == "Item::NULL\r\n");
    CNonseekableInput buffer(first + second + "!");
    std::istream in(&buffer);
    const auto empty = grammar.readField(in, first.size() + second.size());
    check(empty.kind() == OrderedLineKind::FIELD && empty.value().empty());
    const auto null = grammar.readField(in, second.size());
    check(null.kind() == OrderedLineKind::NULL_FIELD && null.value() == "NULL");
    check(in.get() == '!');
    rejects([&] { grammar.encodeField("Item", std::nullopt, 11); });
    rejects([&] { grammar.encodeField("Item", std::string_view("NULL"), 12); });
    rejects([&] { grammar.encodeField("Item:", std::string_view(""), 20); });
    rejects([&] { grammar.encodeField("Item", std::string_view("a\nb"), 20); });
    rejects([&] { COrderedLineGrammar{}.encodeField("Item", std::nullopt, 20); });
    CContext limits;
    limits.limits().m_maxString = 5;
    rejects([&] { grammar.encodeField("Item", std::string_view(""), 20, limits); });
    std::istringstream truncated(first + "!");
    rejects([&] { grammar.readField(truncated, first.size() - 1); });
    check(truncated.get() == '\n');
    std::istringstream block("{\r\n");
    rejects([&] { grammar.readField(block, 3); });
    // Non-repeating multi-byte separator: a suffix matching only its first
    // byte does not itself create an overlapping delimiter.
    options.m_separator = "=>";
    const COrderedLineGrammar alternate(options);
    const auto encoded = alternate.encodeField("A=", std::string_view("x"), 20);
    std::istringstream alternate_input(encoded);
    check(alternate.readField(alternate_input, encoded.size()).name() == "A=");
}
void blocks() {
    COrderedLineOptions options;
    options.m_indentUnit = "  ";
    options.m_nullToken = "NULL";
    COrderedLineGrammar grammar(options);
    const std::string body = "Item=x\nChild=Nested\n{\n  Item=y\n}\n";
    const std::string bytes = "Root=Record\n{\n  Item=x\n  Child=Nested\n  {\n"
                              "    Item=y\n  }\n}\n";
    check(grammar.encodeBlock("Root", "Record", body, bytes.size()) == bytes);
    CNonseekableInput buffer(bytes + "Root=NULL\nNext=x\n");
    std::istream input(&buffer);
    const auto document = grammar.readBlock(input, bytes.size() + 17);
    check(encode(grammar, document) == bytes && grammar.blockBody(document) == body);
    const auto null = grammar.readBlock(input, 17);
    check(null.records().size() == 1 &&
          null.records().front().kind() == OrderedLineKind::NULL_FIELD);
    rejects([&] { grammar.blockBody(null); });
    check(grammar.readField(input, 7).name() == "Next");
    check(grammar.encodeBlock("Root", "Record", "", 30) == "Root=Record\n{\n}\n");
    for (std::size_t size = 0; size < bytes.size(); ++size) {
        std::istringstream truncated(bytes + "!");
        rejects([&] { grammar.readBlock(truncated, size); });
    }
    rejects([&] { grammar.encodeBlock("Root", "NULL", body, 100); });
    rejects([&] { grammar.encodeBlock("Root", "Record", "}\n", 100); });
    rejects([&] { grammar.encodeBlock("Root", "Record", body, bytes.size() - 1); });
    rejects([&] { grammar.blockBody(read(grammar, bytes + "Extra=x\n")); });
    for (const auto field :
         {&CSerializationLimits::m_maxCollection, &CSerializationLimits::m_maxDepth,
          &CSerializationLimits::m_maxString}) {
        CContext small;
        small.limits().*field = 2;
        std::istringstream in(bytes);
        rejects([&] { grammar.readBlock(in, bytes.size(), small); });
        rejects([&] { grammar.encodeBlock("Root", "Record", body, bytes.size(), small); });
    }
}
void defaultsAndConfiguration() {
    const COrderedLineGrammar grammar;
    const std::string bytes = "  Header=type\n {\n\tValue=a=b\n }\n";
    check(encode(grammar, read(grammar, bytes)) == bytes);
    check(read(grammar, "").records().empty());
    check(read(grammar, "X=\n").records()[0].value().empty());
    rejects([&] { read(grammar, "opaque\n"); });
    rejects([&] { read(grammar, "X=\r\n"); });
    rejects([&] { read(grammar, std::string("X=\0\n", 4)); });
    COrderedLineOptions options;
    options.m_separator = "{";
    rejects([&] { COrderedLineGrammar invalid(options); });
    options = {};
    options.m_lineEnding = "\r";
    rejects([&] { COrderedLineGrammar invalid(options); });
    options = {};
    options.m_nullToken = "";
    rejects([&] { COrderedLineGrammar invalid(options); });
    options = {};
    options.m_indentUnit = "x";
    rejects([&] { COrderedLineGrammar invalid(options); });
}
} // namespace
int main() try {
    exercise();
    defaultsAndConfiguration();
    directFields();
    blocks();
    std::cout << "ordered line grammar tests passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
