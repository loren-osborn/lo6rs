#include <lo6rs/binary/plan.hpp>
#include <cstdlib>
#include <iostream>
#include <source_location>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition) {
        std::cerr << "Binary plan check failed at " << where.line() << '\n';
        std::abort();
    }
}
void plans() {
    CCallStackDebugContext ctx;
    auto config = CBinaryConfiguration::dictionary();
    check(binary_detail::validate_impl(config, ctx).hasValue());
    const auto bindings = binary_detail::value_configuration_impl(config, ctx);
    check(bindings.hasValue());
    const auto values = CCompiledStreamValues::compileImpl(
        bindings.value(), StreamDocumentKind::BINARY, StreamPoolAvailability::AVAILABLE, ctx);
    check(values.hasValue());
    const auto layout = binary_detail::section_layout_impl(config, values.value(), ctx);
    check(layout.hasValue() && layout.value().m_slots == memory::Vector<std::size_t>{0, 1, 2});
    config.m_sectionOrder = {"objects", "classes", "strings"};
    const auto reordered = binary_detail::section_layout_impl(config, values.value(), ctx);
    check(reordered.hasValue() &&
          reordered.value().m_slots == memory::Vector<std::size_t>{2, 1, 0});
    check(reordered.value().m_plan.readOrder() == memory::Vector<std::size_t>{2, 1, 0});
    config.m_sectionOrder = {"classes", "classes", "strings"};
    check(binary_detail::section_layout_impl(config, values.value(), ctx).encounteredError());
    config.m_sectionOrder = {"missing", "classes", "strings"};
    check(binary_detail::section_layout_impl(config, values.value(), ctx).encounteredError());
    config.m_sectionOrder = {};
    config.m_sections.pop_back();
    check(binary_detail::validate_impl(config, ctx).encounteredError());
    config = CBinaryConfiguration::dictionary();
    config.m_sections.push_back(BinarySection::CLASSES);
    check(binary_detail::validate_impl(config, ctx).encounteredError());
    check(binary_detail::section_layout_impl(config, values.value(), ctx).encounteredError());
    config = CBinaryConfiguration::dictionary();
    config.m_extraSections.push_back(nullptr);
    check(binary_detail::section_layout_impl(config, values.value(), ctx).encounteredError());
    config = CBinaryConfiguration::dictionary();
    config.m_strings = static_cast<StringRepresentation>(99);
    check(binary_detail::value_configuration_impl(config, ctx).encounteredError());
    check(binary_detail::validate_impl(config, ctx).encounteredError());
    config = CBinaryConfiguration::packed();
    config.m_integers = static_cast<BinaryIntegerEncoding>(99);
    check(binary_detail::value_configuration_impl(config, ctx).encounteredError());
    check(binary_detail::validate_impl(config, ctx).encounteredError());
    config = CBinaryConfiguration::dictionary();
    config.m_pStringEntryComponent = quoted_string();
    check(binary_detail::validate_impl(config, ctx).encounteredError());
    config.m_pStringCountComponent = little_endian_index32();
    check(binary_detail::validate_impl(config, ctx).encounteredError()); // revision 1
    check(binary_detail::index_component_impl(static_cast<BinaryIndexEncoding>(99), ctx)
              .encounteredError());
    check(binary_detail::slot_impl(static_cast<BinarySection>(99), ctx).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)binary_detail::validate_impl(config, throwing);
    } catch (const CException& error) {
        caught = error.context() != nullptr;
    }
    check(caught);
#endif
}
void headers() {
    CCallStackDebugContext ctx;
    const auto codec = default_binary_header();
    check(codec->extentImpl(std::numeric_limits<std::size_t>::max(), ctx).encounteredError());
    for (std::size_t extra : {std::size_t{0}, std::size_t{2}}) {
        CStreamBinaryHeader header{"LO6B", 5, 7, {44, 55, 66}, 99};
        if (extra) {
            header.m_offsets.push_back(77);
            header.m_offsets.push_back(88);
        }
        std::ostringstream out;
        check(codec->writeImpl(out, header, ctx).hasValue());
        const auto extent = codec->extentImpl(extra, ctx);
        check(extent.hasValue() && extent.value() == (extra ? 64 : 44));
        const auto bytes = out.str();
        check(bytes.size() == extent.value() &&
              bytes.substr(0, 12) == std::string("LO6B\x05\0\0\0\x07\0\0\0", 12));
        std::istringstream in(bytes + "!");
        const auto decoded = codec->readImpl(in, extra, ctx);
        check(decoded.hasValue() && in.get() == '!');
        check(decoded.value().m_magic == header.m_magic && decoded.value().m_revision == 5 &&
              decoded.value().m_flags == 7 && decoded.value().m_offsets == header.m_offsets &&
              decoded.value().m_total == 99);
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            std::istringstream truncated(bytes.substr(0, i));
            check(codec->readImpl(truncated, extra, ctx).encounteredError());
        }
        if (extra) {
            std::istringstream wrong_count(bytes);
            check(codec->readImpl(wrong_count, 1, ctx).encounteredError());
        }
        header.m_offsets.resize(2);
        std::ostringstream untouched;
        untouched << "prefix";
        check(codec->writeImpl(untouched, header, ctx).encounteredError() &&
              untouched.str() == "prefix");
        std::ostringstream failed;
        failed.setstate(std::ios::badbit);
        header.m_offsets.resize(3);
        check(codec->writeImpl(failed, header, ctx).encounteredError());
    }
}
} // namespace
int main() {
    plans();
    headers();
    std::cout << "Binary plan/header results PASS\n";
}
