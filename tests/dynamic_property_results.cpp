#include <lo6rs/lo6rs.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>
using namespace lo6rs;
namespace {
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) { std::fprintf(stderr, "failed at %u\n", loc.line()); std::abort(); }
}
struct CItem : CObject {
    int m_value = 3;
    LO6RS_DECLARE_CLASS(CItem, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CItem, "DynamicItem", "Dynamic Item")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_END_CLASS()
void test() {
    CItem object;
    CCallStackDebugContext ctx;
    check(object.addDynamicPropertyImpl("x", "int", 3, ctx).encounteredError());
    configure_dynamic_properties({{"int", integer_type<int>(1, 10)}, {"text", string_type()}});
    check(object.addDynamicPropertyImpl("x", "int", 3, ctx).hasValue());
    check(object.addDynamicPropertyImpl("y", "text", std::string("hello"), ctx).hasValue());
    const auto* address = object.dynamicProperty("x").m_value.address();
    check(object.addDynamicPropertyImpl("Value", "int", 4, ctx).encounteredError());
    check(object.addDynamicPropertyImpl("value", "int", 4, ctx).encounteredError());
    check(object.addDynamicPropertyImpl("x", "int", 4, ctx).encounteredError());
    check(object.addDynamicPropertyImpl("z", "missing", 4, ctx).encounteredError());
    check(object.addDynamicPropertyImpl(DYNAMIC_SECTION_NAME, "int", 4, ctx).encounteredError());
    auto invalid = object.setDynamicPropertyImpl("x", 11, ctx);
    check(invalid.encounteredError() && invalid.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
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
    try { (void)object.setDynamicPropertyImpl("z", 0, throwing); }
    catch (const CException& e) { caught = e.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION; }
    check(caught && object.dynamicProperty("z").m_value.get<int>() == 7);
#endif
}
}
int main() { test(); }
