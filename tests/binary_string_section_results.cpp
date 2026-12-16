#include <lo6rs/binary/string_section.hpp>
#include <cstdlib>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
using namespace lo6rs::serialization::binary_detail;
namespace {
void check(bool condition) {
    if (!condition)
        std::abort();
}
void sections() {
    CContext c;
    CCallStackDebugContext ctx;
    const auto index = decimal_index();
    const auto entry = quoted_string();
    const auto digest = crc32_digest();
    CStringDictionary writer(BinaryOffsetEncoding::FIXED32, *index);
    const memory::Vector<std::string> values{"", "abc"};
    check(!writer.installFixedImpl(values, c, ctx).encounteredError());
    const auto offsets = encode_string_section_impl(writer, nullptr, nullptr, nullptr, c, ctx);
    const auto legacy = writer.encodeStringsImpl(c, ctx);
    check(!offsets.encounteredError() && !legacy.encounteredError() &&
          offsets.value() == legacy.value());
    CStringDictionary offset_reader(BinaryOffsetEncoding::FIXED32, *index);
    check(!decode_string_section_impl(offset_reader, offsets.value(), nullptr, nullptr, nullptr,
                                      nullptr, c, ctx)
               .encounteredError());
    check(offset_reader.snapshot() == values);
    const auto counted =
        encode_string_section_impl(writer, index.get(), entry.get(), nullptr, c, ctx);
    check(!counted.encounteredError() && counted.value() == "2;\"\"\"abc\"");
    CStringDictionary reader(BinaryOffsetEncoding::FIXED32, *index);
    for (const auto* bad : {"2;\"\"\"abc", "2;\"\"\"\"", "2;\"\"\"abc\"extra", "x;"}) {
        check(decode_string_section_impl(reader, bad, index.get(), entry.get(), nullptr, nullptr, c,
                                         ctx)
                  .encounteredError());
        check(reader.snapshot().empty());
    }
    c.limits().m_maxCollection = 1;
    check(decode_string_section_impl(reader, counted.value(), index.get(), entry.get(), nullptr,
                                     nullptr, c, ctx)
              .encounteredError());
    check(reader.snapshot().empty());
    c = {};
    check(!decode_string_section_impl(reader, counted.value(), index.get(), entry.get(), nullptr,
                                      nullptr, c, ctx)
               .encounteredError());
    check(reader.snapshot() == values);
    check(encode_string_section_impl(writer, index.get(), nullptr, nullptr, c, ctx)
              .encounteredError());
    const auto external =
        encode_string_section_impl(writer, nullptr, nullptr, digest.get(), c, ctx);
    check(!external.encounteredError());
    CStringDictionary external_reader(BinaryOffsetEncoding::FIXED32, *index);
    const memory::Vector<std::string> wrong{"", "abd"};
    check(decode_string_section_impl(external_reader, external.value(), nullptr, nullptr,
                                     digest.get(), &wrong, c, ctx)
              .encounteredError());
    check(decode_string_section_impl(external_reader, external.value() + "!", nullptr, nullptr,
                                     digest.get(), &values, c, ctx)
              .encounteredError());
    check(decode_string_section_impl(external_reader, external.value(), nullptr, nullptr,
                                     digest.get(), nullptr, c, ctx)
              .encounteredError());
    check(external_reader.snapshot().empty());
    const auto verified = decode_string_section_impl(external_reader, external.value(), nullptr,
                                                     nullptr, digest.get(), &values, c, ctx);
    check(!verified.encounteredError() && verified.value().has_value() &&
          external_reader.snapshot() == values);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool rejected = false;
    try {
        (void)encode_string_section_impl(writer, index.get(), nullptr, nullptr, c, throwing);
    } catch (const CException& error) {
        rejected =
            error.error().code() == ErrorCode::INVALID_STREAM_CONFIGURATION && error.context();
    }
    check(rejected);
#endif
}
} // namespace
int main() {
    sections();
    std::cout << "Binary string section results PASS\n";
}
