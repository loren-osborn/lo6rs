#include <lo6rs/stream/ordered_lines.hpp>
#include <cstdlib>
#include <iostream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition) {
        std::cerr << "ordered line result check failed at " << where.line() << '\n';
        std::abort();
    }
}
template <class T> T value(CResult<T> result) {
    check(result.hasValue());
    return result.value();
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
class CFailingOutput : public std::streambuf {
    std::streamsize xsputn(const char*, std::streamsize) override {
        return 0;
    }
};
void run() {
    CCallStackDebugContext ctx;
    const CContext c;
    COrderedLineOptions options;
    options.m_lineEnding = "\r\n";
    options.m_separator = "::";
    options.m_indentUnit = "  ";
    options.m_nullToken = "NULL";
    options.m_bAllowOpaque = true;
    const auto created = COrderedLineGrammar::createImpl(options, ctx);
    check(created.hasValue());
    const auto& grammar = created.value();
    auto bad_options = options;
    bad_options.m_lineEnding = "\r";
    check(COrderedLineGrammar::createImpl(bad_options, ctx).encounteredError());
    bad_options = options;
    bad_options.m_separator = "{";
    check(COrderedLineGrammar::createImpl(bad_options, ctx).encounteredError());
    const std::string body = "X::a::b\r\nX::NULL\r\nopaque\r\n";
    const std::string bytes = "Root::T\r\n{\r\n  X::a::b\r\n  X::NULL\r\n  opaque\r\n}\r\n";
    auto encoded = grammar.encodeBlockImpl("Root", "T", body, bytes.size(), c, ctx);
    check(encoded.hasValue() && encoded.value() == bytes);
    CNonseekableInput buffer(bytes + "Next::z\r\n");
    std::istream input(&buffer);
    const auto block = grammar.readBlockImpl(input, bytes.size() + 9, c, ctx);
    check(block.hasValue() && block.value().records().size() == 6);
    const auto& records = block.value().records();
    check(records[2].parent() == 0 && records[2].depth() == 1);
    check(value(records[2].nameImpl(ctx)) == "X" && value(records[2].valueImpl(ctx)) == "a::b");
    check(records[3].kind() == OrderedLineKind::NULL_FIELD);
    check(records[4].kind() == OrderedLineKind::OPAQUE &&
          records[4].nameImpl(ctx).encounteredError());
    const auto next = grammar.readFieldImpl(input, 9, c, ctx);
    check(next.hasValue() && value(next.value().nameImpl(ctx)) == "Next");
    const auto extracted = grammar.blockBodyImpl(block.value(), c, ctx);
    check(extracted.hasValue() && extracted.value() == body);
    std::ostringstream out;
    check(grammar.writeImpl(out, block.value(), c, ctx).hasValue() && out.str() == bytes);
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        std::istringstream short_input(bytes.substr(0, i));
        check(grammar.readBlockImpl(short_input, bytes.size(), c, ctx).encounteredError());
        std::istringstream limited(bytes + "!");
        check(grammar.readBlockImpl(limited, i, c, ctx).encounteredError());
    }
    for (const std::string invalid : {"}\r\n", "{\r\n", "Root::NULL\r\n{\r\n}\r\n",
                                      "Root::T\r\n{\r\nX::a\r\n}\r\n", "X::z\n", "X::z\r"}) {
        std::istringstream malformed(invalid);
        check(grammar.readImpl(malformed, invalid.size(), c, ctx).encounteredError());
    }
    check(grammar.validateFieldNameImpl("X:", ctx).encounteredError());
    check(grammar.encodeFieldImpl("X", "NULL", 99, c, ctx).encounteredError());
    check(value(grammar.encodeFieldImpl("X", std::nullopt, 9, c, ctx)) == "X::NULL\r\n");
    check(grammar.encodeFieldImpl("X", "a", 5, c, ctx).encounteredError());
    check(grammar.encodeBlockImpl("Root", "T", body, bytes.size() - 1, c, ctx).encounteredError());
    const auto edit = grammar.withValueImpl(block.value(), 2, "new", c, ctx);
    check(edit.hasValue() && value(edit.value().records()[2].valueImpl(ctx)) == "new");
    check(value(records[2].valueImpl(ctx)) == "a::b");
    check(grammar.withValueImpl(block.value(), 0, "NULL", c, ctx).encounteredError());
    check(grammar.withValueImpl(block.value(), 4, "value", c, ctx).encounteredError());
    check(grammar.withValueImpl(block.value(), 100, "value", c, ctx).encounteredError());
    CContext limited;
    limited.limits().m_maxCollection = 3;
    std::istringstream too_many(bytes);
    check(grammar.readImpl(too_many, bytes.size(), limited, ctx).encounteredError());
    std::ostringstream untouched;
    untouched << "prefix";
    check(grammar.writeImpl(untouched, block.value(), limited, ctx).encounteredError());
    check(untouched.str() == "prefix");
    CFailingOutput failed_buffer;
    std::ostream failed(&failed_buffer);
    check(grammar.writeImpl(failed, block.value(), c, ctx).encounteredError());
    std::istringstream broken("X::z");
    broken.exceptions(std::ios::failbit | std::ios::badbit);
    check(grammar.readImpl(broken, 8, c, ctx).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        std::istringstream malformed("}\r\n");
        (void)grammar.readImpl(malformed, 3, c, throwing);
    } catch (const CException& error) {
        caught = error.context() != nullptr;
    }
    check(caught);
#endif
}
} // namespace
int main() {
    run();
    std::cout << "ordered line results PASS\n";
}
