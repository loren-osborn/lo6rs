#include <lo6rs/lo6rs.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>

using namespace lo6rs;
namespace {
struct CNode : CObject { LO6RS_DECLARE_CLASS(CNode, CObject); };
struct COther : CObject { LO6RS_DECLARE_CLASS(COther, CObject); };
LO6RS_BEGIN_CLASS_NAMED(CNode, "ReferenceNode", "Reference Node") LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(COther, "ReferenceOther", "Reference Other") LO6RS_END_CLASS()
void check(bool condition, std::source_location location = std::source_location::current()) {
    if (!condition) { std::fprintf(stderr, "failed at %u\n", location.line()); std::abort(); }
}
void test() {
    CCallStackDebugContext ctx;
    auto owner = std::make_shared<CNode>();
    COther other;
    CNode stack;
    auto raw = object_pointer_type<CNode>(false);
    auto constant = object_pointer_type<const CNode>();
    auto shared = shared_object_type<CNode>(false);
    auto weak = weak_object_type<CNode>(false);
    auto const_shared = shared_object_type<const CNode>();
    const auto raw_value = raw->objectValueImpl(owner.get(), false, ctx);
    check(raw_value.hasValue() && memory::any_cast<CNode*>(raw_value.value()) == owner.get());
    const auto observed_raw = raw->objectFromValueImpl(raw_value.value(), ctx);
    check(observed_raw.hasValue() && observed_raw.value() == owner.get());
    check(raw->objectFromValueImpl(memory::any(1), ctx).getError()->code() == ErrorCode::INVALID_BOXED_PROPERTY_TYPE);
    check(raw->objectValueImpl(&other, false, ctx).encounteredError());
    check(raw->objectValueImpl(owner.get(), true, ctx).encounteredError());
    check(raw->objectValueImpl(nullptr, false, ctx).encounteredError());
    check(constant->objectValueImpl(owner.get(), true, ctx).hasValue());
    check(constant->defaultValueImpl(ctx).hasValue());
    check(raw->defaultValueImpl(ctx).encounteredError());
    auto* destination_ptr = owner.get();
    check(raw->assignValueImpl(&destination_ptr, memory::any(static_cast<CNode*>(nullptr)), ctx).encounteredError());
    check(destination_ptr == owner.get());
    check(raw->assignValueImpl(&destination_ptr, memory::any(&stack), ctx).hasValue() && destination_ptr == &stack);
    check(raw->validateImpl(nullptr, ctx).encounteredError());
    check(raw->restoreValueImpl(&destination_ptr, memory::any(static_cast<CNode*>(nullptr)), ctx).hasValue());
    check(!destination_ptr && raw->validateImpl(&destination_ptr, ctx).encounteredError());
    auto shared_value = shared->objectValueImpl(owner.get(), false, ctx);
    check(shared_value.hasValue() && memory::any_cast<const std::shared_ptr<CNode>&>(shared_value.value()) == owner);
    check(shared->objectValueImpl(&stack, false, ctx).encounteredError());
    check(shared->objectValueImpl(&other, false, ctx).encounteredError());
    check(shared->objectValueImpl(owner.get(), true, ctx).encounteredError());
    check(const_shared->objectValueImpl(owner.get(), true, ctx).hasValue());
    const auto before = owner.use_count();
    auto weak_value = weak->objectValueImpl(owner.get(), false, ctx);
    check(weak_value.hasValue() && owner.use_count() == before);
    const auto observed_weak = weak->objectFromValueImpl(weak_value.value(), ctx);
    check(observed_weak.hasValue() && observed_weak.value() == owner.get());
    check(weak->objectValueImpl(&stack, false, ctx).encounteredError());
    auto owned = CRuntimeValue::createImpl(shared, shared_value.value(), ctx);
    check(owned.hasValue() && owned.value().get<std::shared_ptr<CNode>>() == owner);
    check(owned.value().boxedImpl(ctx).hasValue());
    std::weak_ptr<CNode> expired;
    { auto temp = std::make_shared<CNode>(); expired = temp; }
    check(weak->validateImpl(&expired, ctx).encounteredError());
    const auto observed_expired = weak->objectFromValueImpl(memory::any(expired), ctx);
    check(observed_expired.hasValue() && observed_expired.value() == nullptr);
    check(weak->defaultValueImpl(ctx).encounteredError());
    check(value_type<int>()->objectValueImpl(nullptr, false, ctx).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try { (void)shared->objectValueImpl(&stack, false, throwing); }
    catch (const CException& error) { caught = error.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION; }
    check(caught);
#endif
}
}
int main() { test(); }
