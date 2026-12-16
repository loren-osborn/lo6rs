#include <lo6rs/binary/class_dictionary_storage.hpp>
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
    check(CStoredClassDictionaryCodec::createImpl({}, quoted_string(), ctx).encounteredError());
    check(CStoredClassDictionaryCodec::createImpl(decimal_index(), dictionary_string(), ctx)
              .encounteredError());
    const auto created =
        CStoredClassDictionaryCodec::createImpl(decimal_index(), quoted_string(), ctx);
    check(!created.encounteredError());
    const auto& codec = created.value();
    const memory::Vector<CBinaryClassLayout> entries{
        {"Base", {}, {{"p", {"i", {"32"}, {}}}}},
        {"Child", 0, {{"q", {"vec", {}, {{"i", {}, {}}}}}}}};
    const auto encoded = codec.encodeImpl(entries, c, ctx);
    check(!encoded.encounteredError());
    check(encoded.value() ==
          "2;\"Base\"0;1;\"p\"\"i\"1;\"32\"0;\"Child\"1;1;\"q\"\"vec\"0;1;\"i\"0;0;");
    const auto decoded = codec.decodeImpl(encoded.value(), c, ctx);
    check(!decoded.encounteredError() && decoded.value().size() == 2);
    check(decoded.value()[1].m_name == "Child" && decoded.value()[1].m_parent == 0);
    check(decoded.value()[0].m_properties == entries[0].m_properties &&
          decoded.value()[1].m_properties == entries[1].m_properties);
    std::istringstream in(encoded.value() + "!");
    check(!codec.readImpl(in, encoded.value().size(), c, ctx).encounteredError() &&
          in.get() == '!');
    for (std::size_t n = 0; n < encoded.value().size(); ++n)
        check(codec.decodeImpl(std::string_view(encoded.value()).substr(0, n), c, ctx)
                  .encounteredError());
    check(codec.decodeImpl(encoded.value() + "!", c, ctx).encounteredError());
    check(codec.decodeImpl("1;\"A\"1;0;", c, ctx).encounteredError());
    check(codec.decodeImpl("1;\"A\"0;1;\"p\"\"\"0;0;", c, ctx).encounteredError());
    auto invalid = entries;
    invalid[1].m_parent = 1;
    std::ostringstream out;
    out << "prefix";
    check(codec.writeImpl(out, invalid, c, ctx).encounteredError() && out.str() == "prefix");
    invalid = entries;
    invalid[1].m_properties.front().m_name = "p";
    check(codec.encodeImpl(invalid, c, ctx).encounteredError());
    c.limits().m_maxDepth = 1;
    check(codec.encodeImpl(entries, c, ctx).encounteredError());
    check(codec.decodeImpl(encoded.value(), c, ctx).encounteredError());
    c = {};
    c.limits().m_maxCollection = 1;
    check(codec.encodeImpl(entries, c, ctx).encounteredError());
    check(codec.decodeImpl(encoded.value(), c, ctx).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)codec.decodeImpl("1;\"A\"1;0;", CContext{}, throwing);
    } catch (const CException& error) {
        caught = error.context() != nullptr;
    }
    check(caught);
#endif
}
} // namespace
int main() {
    run();
    std::cout << "stored class dictionary results PASS\n";
}
