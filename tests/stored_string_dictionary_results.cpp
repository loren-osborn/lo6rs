#include <lo6rs/binary/dictionary_storage.hpp>
#include <cstdlib>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition) {
    if (!condition)
        std::abort();
}
void run() {
    CCallStackDebugContext ctx;
    CContext c;
    check(CStoredStringDictionaryCodec::createImpl({}, quoted_string(), ctx).encounteredError());
    check(CStoredStringDictionaryCodec::createImpl(decimal_index(), dictionary_string(), ctx)
              .encounteredError());
    const auto created =
        CStoredStringDictionaryCodec::createImpl(decimal_index(), quoted_string(), ctx);
    check(!created.encounteredError());
    const auto& codec = created.value();
    const memory::Vector<std::string> entries{"", "abc"};
    const auto encoded = codec.encodeImpl(entries, c, ctx);
    check(!encoded.encounteredError() && encoded.value() == "2;\"\"\"abc\"");
    const auto decoded = codec.decodeImpl(encoded.value(), c, ctx);
    check(!decoded.encounteredError() && decoded.value() == entries);
    std::istringstream in(encoded.value() + "!");
    check(!codec.readImpl(in, encoded.value().size(), c, ctx).encounteredError() &&
          in.get() == '!');
    for (auto bad : {"2;\"\"\"abc", "2;\"\"\"\"", "2;\"\"\"abc\"!", "x;"}) {
        const auto result = codec.decodeImpl(bad, c, ctx);
        check(result.encounteredError() && result.context());
    }
    std::ostringstream out;
    out << "prefix";
    check(codec.writeImpl(out, {"a", "a"}, c, ctx).encounteredError() && out.str() == "prefix");
    c.limits().m_maxCollection = 1;
    check(codec.encodeImpl(entries, c, ctx).encounteredError());
    check(codec.decodeImpl(encoded.value(), c, ctx).encounteredError());
    c = {};
    c.limits().m_maxString = 2;
    check(codec.encodeImpl(entries, c, ctx).encounteredError());
    check(codec.decodeImpl(encoded.value(), c, ctx).encounteredError());
    c = {};
    c.limits().m_maxGraphBytes = 5;
    check(codec.writeImpl(out, entries, c, ctx).encounteredError() && out.str() == "prefix");
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)codec.decodeImpl("2;\"\"\"\"", CContext{}, throwing);
    } catch (const CException& error) {
        caught = error.context() != nullptr;
    }
    check(caught);
#endif
}
} // namespace
int main() {
    run();
    std::cout << "stored string dictionary results PASS\n";
}
