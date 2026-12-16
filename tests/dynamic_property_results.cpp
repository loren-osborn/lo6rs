#include <lo6rs/lo6rs.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>
using namespace lo6rs;
namespace {
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", loc.line());
        std::abort();
    }
}
struct CItem : CObject {
    int m_value = 3;
    LO6RS_DECLARE_CLASS(CItem, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CItem, "DynamicItem", "Dynamic Item")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_END_CLASS()
void test_section(const CItem& source, const serialization::CFormat& f) {
    using namespace serialization;
    CContext context;
    CCallStackDebugContext ctx;
    std::ostringstream native, legacy;
    check(serialization::detail::write_dynamic_section_impl(native, source, f, context, ctx)
              .hasValue());
    serialization::detail::write_dynamic_section(legacy, source, f, context);
    check(native.str() == legacy.str());
    // Independently form the same two sorted triples using the public native
    // dispatch/framing contracts rather than the dynamic section writer.
    auto raw_section = [&](std::string_view second_key, std::string_view first_tag, int number) {
        std::ostringstream raw;
        auto entry = context.sequenceElement();
        auto item = entry.sequenceElement();
        auto triple = [&](std::size_t index, std::string key, std::string tag, const auto& value) {
            serialization::detail::sequence_item_begin(raw, f, context, index);
            serialization::detail::sequence_begin(raw, f, 3, entry);
            auto write = [&](std::size_t ordinal, const auto& payload) {
                serialization::detail::sequence_item_begin(raw, f, entry, ordinal);
                write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, raw, payload, item);
                serialization::detail::sequence_item_end(raw, f, entry);
            };
            write(0, key);
            write(1, tag);
            write(2, value);
            serialization::detail::sequence_end(raw, f, entry);
            serialization::detail::sequence_item_end(raw, f, context);
        };
        serialization::detail::sequence_begin(raw, f, 2, context);
        triple(0, "x", std::string(first_tag), number);
        triple(1, std::string(second_key), "text", std::string("hello"));
        serialization::detail::sequence_end(raw, f, context);
        return raw.str();
    };
    check(native.str() == raw_section("y", "int", 3));
    for (const auto& malformed : {raw_section("x", "int", 3), raw_section("y", "missing", 3),
                                  raw_section("y", "int", 99)}) {
        std::istringstream invalid(malformed);
        auto rejected = serialization::detail::read_dynamic_section_impl(invalid, f, context, ctx);
        check(rejected.encounteredError() && rejected.context());
    }
    std::istringstream legacy_input(native.str());
    auto legacy_read = serialization::detail::read_dynamic_section(legacy_input, f, context);
    check(legacy_read.at("x").m_value.get<int>() == 3);

    CItem target;
    check(target.addDynamicPropertyImpl("old", "int", 2, ctx).hasValue());
    std::istringstream good(native.str());
    auto result = serialization::detail::read_dynamic_section_impl(good, f, context, ctx);
    check(result.hasValue());
    check(target.setDynamicPropertiesImpl(lo6rs::detail::take_fresh_success(std::move(result)), ctx)
              .hasValue());
    check(target.dynamicProperties().size() == 2);
    check(target.dynamicProperty("x").m_value.get<int>() == 3);
    check(target.dynamicProperty("y").m_value.get<std::string>() == "hello");
    const auto* original = target.dynamicProperty("x").m_value.address();
    for (std::size_t n = 0; n < native.str().size(); ++n) {
        std::istringstream truncated(native.str().substr(0, n));
        auto rejected =
            serialization::detail::read_dynamic_section_impl(truncated, f, context, ctx);
        check(rejected.encounteredError());
        check(target.dynamicProperty("x").m_value.address() == original);
    }
    context.limits().m_maxCollection = 1;
    std::ostringstream limited;
    check(serialization::detail::write_dynamic_section_impl(limited, source, f, context, ctx)
              .encounteredError());
    check(limited.str().empty());
    std::istringstream too_many(native.str());
    check(serialization::detail::read_dynamic_section_impl(too_many, f, context, ctx)
              .encounteredError());
}
void test() {
    CItem object;
    CCallStackDebugContext ctx;
    check(object.addDynamicPropertyImpl("x", "int", 3, ctx).encounteredError());
    check(CDynamicPropertySchema::createImpl({{"", integer_type<int>()}}, ctx).encounteredError());
    check(CDynamicPropertySchema::createImpl({{"x", TypePtr{}}}, ctx).encounteredError());
    check(
        CDynamicPropertySchema::createImpl({{"x", integer_type<int>()}, {"x", string_type()}}, ctx)
            .encounteredError());
    check(!dynamic_property_schema());
    auto schema = CDynamicPropertySchema::createImpl(
        {{"int", integer_type<int>(1, 10)}, {"text", string_type()}}, ctx);
    check(schema.hasValue());
    check(schema.value().requireImpl("int", ctx).hasValue());
    check(schema.value().requireImpl("missing", ctx).encounteredError());
    check(configure_dynamic_properties_impl(schema.value(), ctx).hasValue());
    check(configure_dynamic_properties_impl(schema.value(), ctx).encounteredError());
    check(dynamic_property_schema()->types().size() == 2);
    check(object.addDynamicPropertyImpl("x", "int", 3, ctx).hasValue());
    check(object.addDynamicPropertyImpl("y", "text", std::string("hello"), ctx).hasValue());
    for (auto f : serialization::formats())
        test_section(object, *f);
    const auto* address = object.dynamicProperty("x").m_value.address();
    check(object.addDynamicPropertyImpl("Value", "int", 4, ctx).encounteredError());
    check(object.addDynamicPropertyImpl("value", "int", 4, ctx).encounteredError());
    check(object.addDynamicPropertyImpl("x", "int", 4, ctx).encounteredError());
    check(object.addDynamicPropertyImpl("z", "missing", 4, ctx).encounteredError());
    check(object.addDynamicPropertyImpl(DYNAMIC_SECTION_NAME, "int", 4, ctx).encounteredError());
    auto invalid = object.setDynamicPropertyImpl("x", 11, ctx);
    check(invalid.encounteredError() &&
          invalid.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(object.dynamicProperty("x").m_value.address() == address);
    check(object.renameDynamicPropertyImpl("x", "y", ctx).encounteredError());
    check(object.eraseDynamicPropertyImpl("missing", ctx).encounteredError());
    check(object.dynamicPropertyImpl("missing", ctx).encounteredError());
    auto snapshot = object.dynamicSnapshotImpl(ctx);
    check(snapshot.hasValue() && snapshot.value().entries().size() == 2);
    check(object.setDynamicPropertyImpl("x", 7, ctx).hasValue());
    check(snapshot.value().at("x").m_value.get<int>() == 3);
    check(object.renameDynamicPropertyImpl("x", "z", ctx).hasValue());
    check(object.dynamicProperty("z").m_value.get<int>() == 7);
    check(object.eraseDynamicPropertyImpl("y", ctx).hasValue());
    check(object.dynamicProperties().size() == 1);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)object.setDynamicPropertyImpl("z", 0, throwing);
    } catch (const CException& e) {
        caught = e.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION;
    }
    check(caught && object.dynamicProperty("z").m_value.get<int>() == 7);
#endif
}
} // namespace
int main() {
    test();
}
