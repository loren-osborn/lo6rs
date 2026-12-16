#include <lo6rs/reflection/scalar_types.hpp>
#include <lo6rs/runtime_value.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>

namespace probe {
std::size_t outstanding();
bool owns(const void*);
} // namespace probe
using namespace lo6rs;
namespace {
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", loc.line());
        std::abort();
    }
}
void test() {
    CCallStackDebugContext ctx;
    auto type = integer_type<int>(1, 10, 3);
    auto void_descriptor = void_type();
    const auto baseline = probe::outstanding();
    auto invalid = CRuntimeValue::createImpl(type, memory::any(99), ctx);
    check(invalid.encounteredError() &&
          invalid.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(invalid.context() && probe::outstanding() == baseline);
    check(CRuntimeValue::createImpl({}, memory::any(3), ctx).encounteredError());
    check(CRuntimeValue::createImpl(void_descriptor, memory::any(3), ctx).encounteredError());
    check(CRuntimeValue::createImpl(type, memory::any(std::string("3")), ctx).encounteredError());
    {
        auto created = CRuntimeValue::createImpl(type, memory::any(4), ctx);
        check(created.hasValue());
        auto owned = detail::take_fresh_success(std::move(created));
        const auto* address = owned.address();
        check(probe::owns(address) && owned.get<int>() == 4);
        auto bad = owned.assignImpl(memory::any(11), ctx);
        check(bad.encounteredError() && owned.address() == address && owned.get<int>() == 4);
        auto snapshot = owned.boxedImpl(ctx);
        check(snapshot.hasValue() && memory::any_cast<int>(snapshot.value()) == 4);
        auto copy = owned.copyImpl(ctx);
        check(copy.hasValue() && copy.value().address() != owned.address() &&
              copy.value().get<int>() == 4);
        check(owned.assignImpl(memory::any(8), ctx).hasValue() && owned.get<int>() == 8);
        check(copy.value().get<int>() == 4);
        CRuntimeValue moved(std::move(owned));
        check(owned.boxedImpl(ctx).encounteredError() &&
              owned.assignImpl(memory::any(3), ctx).encounteredError());
        auto empty = owned.copyImpl(ctx);
        check(empty.hasValue() && !empty.value());
        check(moved.get<int>() == 8);
#if LO6RS_ENABLE_EXCEPTIONS
        CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
        bool caught = false;
        const auto before = probe::outstanding();
        try {
            (void)moved.assignImpl(memory::any(-1), throwing);
        } catch (const CException& e) {
            caught = e.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION;
        }
        check(caught && moved.get<int>() == 8 && probe::outstanding() == before);
#endif
    }
    check(probe::outstanding() == baseline);
}
} // namespace
int main() {
    test();
}
