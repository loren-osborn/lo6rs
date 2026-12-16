#include <lo6rs/reflection.hpp>
#include <cstdlib>
#include <memory_resource>
using namespace lo6rs;
namespace {
void check(bool value) {
    if (!value)
        std::abort();
}
} // namespace
int main() {
    auto integer = integer_type<int>(1, 9);
    auto text = value_type<std::pmr::string>();
    auto variant = variant_type(integer, text);
    CMetadataSchema schema{{{"version"}, MetadataTarget::CLASS_DEFINITION, integer, true},
                           {{"note"}, MetadataTarget::CLASS_DEFINITION, text, false},
                           {{"variant"}, MetadataTarget::CLASS_DEFINITION, variant, false}};
    std::pmr::monotonic_buffer_resource source;
    MetadataValues values;
    values.push_back({memory::String("version"), 4, {}});
    values.push_back(
        {memory::String("note"), std::pmr::string("allocator-sensitive metadata", &source), {}});
    CCallStackDebugContext ctx;
    auto normalized = detail::prepare_metadata_impl(
        schema, values, MetadataTarget::CLASS_DEFINITION, "Test", true, ctx);
    check(normalized.hasValue() && normalized.value()[0].m_pType == integer && !values[0].m_pType);
    const auto& note = memory::any_cast<const std::pmr::string&>(normalized.value()[1].m_value);
    check(note == "allocator-sensitive metadata" &&
          note.get_allocator().resource() == memory::resource());
    using Variant = std::variant<int, std::pmr::string>;
    auto boxed = memory::any(Variant(std::in_place_index<1>, "variant metadata string", &source));
    auto copy = variant->copyBoxedImpl(boxed, ctx);
    check(copy.hasValue() &&
          std::get<1>(memory::any_cast<const Variant&>(copy.value())).get_allocator().resource() ==
              memory::resource());
    values.push_back({memory::String("bad"), 1, {}});
    auto invalid = detail::prepare_metadata_impl(schema, values, MetadataTarget::CLASS_DEFINITION,
                                                 "Test", true, ctx);
    check(invalid.encounteredError() &&
          invalid.getError()->code() == ErrorCode::INVALID_METADATA_DEFINITION);
    check(!values[0].m_pType && !values[1].m_pType && values.size() == 3);
    values.pop_back();
    values[0].m_value = 10;
    auto range = detail::prepare_metadata_impl(schema, values, MetadataTarget::CLASS_DEFINITION,
                                               "Test", true, ctx);
    check(range.encounteredError() &&
          range.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(range.context() && range.context()->m_fieldName == "version");
    values.erase(values.begin());
    auto missing = detail::prepare_metadata_impl(schema, values, MetadataTarget::CLASS_DEFINITION,
                                                 "Test", true, ctx);
    check(missing.encounteredError() &&
          missing.getError()->code() == ErrorCode::MISSING_METADATA_VALUE);
    auto wrong_target =
        detail::prepare_metadata_impl(schema, values, MetadataTarget::PROPERTY, "Test", false, ctx);
    check(wrong_target.encounteredError());
    values.push_back(values.front());
    auto duplicate = detail::prepare_metadata_impl(schema, values, MetadataTarget::CLASS_DEFINITION,
                                                   "Test", false, ctx);
    check(duplicate.encounteredError() &&
          duplicate.getError()->code() == ErrorCode::INVALID_METADATA_KEY);
}
