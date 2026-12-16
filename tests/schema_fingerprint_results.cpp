#include <lo6rs/binary/schema_fingerprints.hpp>
#include <cstdlib>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition) {
    if (!condition)
        std::abort();
}
void append_count(std::string& out, std::size_t count) {
    check(count < 256);
    out.append(7, '\0');
    out.push_back(static_cast<char>(count));
}
void append_text(std::string& out, std::string_view value) {
    append_count(out, value.size());
    out.append(value);
}
void dictionary() {
    CCallStackDebugContext ctx;
    std::vector<std::string> entries{"", std::string("a\0b", 3)};
    std::string expected;
    append_text(expected, "lo6rs.string-dictionary.v1");
    append_count(expected, 2);
    append_text(expected, "");
    append_text(expected, entries[1]);
    const auto result = canonical_string_dictionary_impl(entries, {expected.size(), 64}, ctx);
    check(!result.encounteredError() && result.value() == expected);
    const auto short_result =
        canonical_string_dictionary_impl(entries, {expected.size() - 1, 64}, ctx);
    check(short_result.encounteredError() &&
          short_result.getError()->code() == ErrorCode::OUTPUT_SIZE_EXCEEDED);
    entries.push_back(entries[1]);
    const auto duplicate = canonical_string_dictionary_impl(entries, {}, ctx);
    check(duplicate.encounteredError() &&
          duplicate.getError()->code() == ErrorCode::INVALID_STREAM_CONFIGURATION);
}
void classes_and_vocabulary() {
    CCallStackDebugContext ctx;
    std::vector<CBinaryClassLayout> classes{
        {"Base", {}, {{"x", {"int", {}, {}}}}},
        {"Derived", 0, {{"y", {"sequence", {}, {{"int", {}, {}}}}}}}};
    const auto dictionary = canonical_class_dictionary_impl(classes, {}, ctx);
    const auto description = canonical_class_description_impl(classes, 1, {}, ctx);
    check(!dictionary.encounteredError() && !description.encounteredError());
    check(dictionary.value() != description.value());
    const auto exact =
        canonical_class_dictionary_impl(classes, {dictionary.value().size(), 64}, ctx);
    check(!exact.encounteredError() && exact.value() == dictionary.value());
    auto bad = canonical_class_description_impl(classes, classes.size(), {}, ctx);
    check(bad.encounteredError());
    classes[1].m_parent = 1;
    auto cycle = canonical_class_dictionary_impl(classes, {}, ctx);
    check(cycle.encounteredError() &&
          cycle.getError()->describe().find("Derived") != std::string::npos);
    classes[1].m_parent = 0;
    classes[1].m_properties[0].m_name = "x";
    check(canonical_class_dictionary_impl(classes, {}, ctx).encounteredError());
    classes[1].m_properties[0].m_name = "y";
    const auto types = classes[1].m_properties;
    check(!canonical_dynamic_vocabulary_impl(types, {}, ctx).encounteredError());
    check(canonical_dynamic_vocabulary_impl(types, {4096, 1}, ctx).encounteredError());
    auto invalid = types;
    invalid[0].m_type.m_tag.clear();
    check(canonical_dynamic_vocabulary_impl(invalid, {}, ctx).encounteredError());
}
void resource_mapping() {
    CCallStackDebugContext ctx;
    const std::vector<std::optional<std::string>> entries{std::nullopt, ""};
    std::string expected;
    append_text(expected, "lo6rs.resource-mapping.v1");
    append_text(expected, "resources");
    append_count(expected, 2);
    expected.push_back('\0');
    expected.push_back('\1');
    append_text(expected, "");
    const auto result =
        canonical_resource_mapping_impl("resources", entries, {expected.size(), 64}, ctx);
    check(!result.encounteredError() && result.value() == expected);
    check(canonical_resource_mapping_impl("", entries, {}, ctx).encounteredError());
    check(canonical_resource_mapping_impl("resources", entries, {expected.size() - 1, 64}, ctx)
              .encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool rejected = false;
    try {
        (void)canonical_resource_mapping_impl("", entries, {}, throwing);
    } catch (const CException& error) {
        rejected =
            error.error().code() == ErrorCode::INVALID_STREAM_CONFIGURATION && error.context();
    }
    check(rejected);
#endif
}
} // namespace
int main() {
    dictionary();
    classes_and_vocabulary();
    resource_mapping();
    std::cout << "canonical fingerprint results PASS\n";
}
