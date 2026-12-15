#include <lo6rs/reflection/variant.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <cstdlib>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good) { if (!good) std::abort(); }
using Choice = std::variant<int, std::string, int>;
void test(const CFormat& f) {
    auto type = variant_type(integer_type<int>(1, 10, 3), string_type(),
                             integer_type<int>(100, 200, 150));
    CCallStackDebugContext ctx;
    CContext c;
    check(type->supportsResultValueOperations() && type->supportsResultIO(f, c));
    Choice target(std::in_place_index<1>, "original");
    Choice good(std::in_place_index<2>, 140), invalid(std::in_place_index<2>, 5);
    auto wrong = type->validateBoxedImpl(memory::any(4), ctx);
    check(wrong.encounteredError() && wrong.getError()->code() == ErrorCode::INVALID_BOXED_PROPERTY_TYPE);
    check(type->validateImpl(nullptr, ctx).encounteredError());
    auto bad = type->assignValueImpl(&target, memory::any(invalid), ctx);
    check(bad.encounteredError() && bad.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(target.index() == 1 && std::get<1>(target) == "original");
    check(type->assignValueImpl(&target, memory::any(good), ctx).hasValue() && target == good);
    check(type->restoreValueImpl(&target, memory::any(invalid), ctx).hasValue() && target == invalid);
    check(type->validateImpl(&target, ctx).encounteredError());
    auto snapshot = type->copyValueImpl(&good, ctx);
    check(snapshot.hasValue() && memory::any_cast<Choice>(snapshot.value()) == good);
    alignas(Choice) unsigned char storage[sizeof(Choice)];
    check(type->constructOwnedValueImpl(storage, memory::any(invalid), ctx).encounteredError());
    check(type->constructOwnedValueImpl(storage, memory::any(good), ctx).hasValue());
    check(*reinterpret_cast<const Choice*>(storage) == good);
    type->destroyOwnedValue(storage);
    std::ostringstream out, raw;
    check(type->writeImpl(out, &good, f, c, ctx).hasValue());
    check(write_dispatch_impl(f, raw, good, c, ctx).hasValue() && raw.str() == out.str());
    std::istringstream input(out.str());
    check(type->readImpl(input, &target, f, c, ctx).hasValue() && target == good);
    for (std::size_t i = 0; i < out.str().size(); ++i) {
        std::istringstream truncated(out.str().substr(0, i));
        target.emplace<1>("original");
        check(type->readImpl(truncated, &target, f, c, ctx).encounteredError());
        check(target.index() == 1 && std::get<1>(target) == "original");
    }
    std::ostringstream malformed;
    check(write_dispatch_impl(f, malformed, invalid, c, ctx).hasValue());
    std::istringstream invalid_input(malformed.str());
    auto rejected = type->readImpl(invalid_input, &target, f, c, ctx);
    check(rejected.encounteredError() && rejected.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(target.index() == 1 && std::get<1>(target) == "original");
    std::ostringstream bad_out;
    check(type->writeImpl(bad_out, &invalid, f, c, ctx).encounteredError() && bad_out.str().empty());
    c.limits().m_maxCollection = 1;
    std::ostringstream limited;
    check(type->writeImpl(limited, &good, f, c, ctx).encounteredError() && limited.str().empty());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try { (void)type->validateImpl(&invalid, throwing); }
    catch (const CException& e) { caught = e.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION; }
    check(caught);
#endif
}
}
int main() {
    for (auto f : formats()) test(*f);
}
