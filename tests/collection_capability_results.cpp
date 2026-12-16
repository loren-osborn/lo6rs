#include <lo6rs/reflection/array.hpp>
#include <lo6rs/reflection/sequence.hpp>
#include <lo6rs/reflection/optional.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <lo6rs/editor/detail/collection_path.hpp>
#include <cstdio>
#include <cstdlib>
#include <source_location>
using namespace lo6rs;
namespace {
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", loc.line());
        std::abort();
    }
}
template <class Storage> void check_collection(const CType& type, Storage initial) {
    CCallStackDebugContext ctx;
    auto count = type.elementCountImpl(&initial, ctx);
    check(count.hasValue());
    auto items = type.elementsImpl(memory::any(initial), ctx);
    check(items.hasValue() && items.value().size() == count.value());
    auto rebuilt = type.composeImpl(items.value(), ctx);
    check(rebuilt.hasValue() && memory::any_cast<const Storage&>(rebuilt.value()) == initial);
    check(type.elementsImpl(memory::any(1), ctx).encounteredError());
    check(type.elementCountImpl(nullptr, ctx).encounteredError());
    check(type.elementAddressImpl(static_cast<void*>(nullptr), 0, ctx).encounteredError());
    check(type.elementAddressImpl(&initial, count.value(), ctx).encounteredError());
    check(type.elementAddressImpl(static_cast<const void*>(&initial), count.value(), ctx)
              .encounteredError());
    if (count.value()) {
        auto mut = type.elementAddressImpl(&initial, 0, ctx);
        auto constant = type.elementAddressImpl(static_cast<const void*>(&initial), 0, ctx);
        check(mut.hasValue() && constant.hasValue() && mut.value() == constant.value());
        auto invalid = items.value();
        invalid[0] = std::string("wrong");
        check(type.composeImpl(invalid, ctx).encounteredError());
        invalid[0] = 99;
        check(type.composeImpl(invalid, ctx).encounteredError());
    }
}
void test() {
    CCallStackDebugContext ctx;
    auto scalar = integer_type<int>(1, 10);
    auto sequence = sequence_type(scalar);
    auto optional = optional_type(scalar);
    auto array = array_type<int, 2>(scalar);
    check_collection(*sequence, std::vector<int>{2, 4});
    check_collection(*optional, std::optional<int>{2});
    check_collection(*optional, std::optional<int>{});
    check_collection(*array, std::array<int, 2>{2, 4});
    check_collection(*array_type<int, 0>(scalar), std::array<int, 0>{});
    check(array->composeImpl({2}, ctx).encounteredError());
    check(optional->composeImpl({2, 4}, ctx).encounteredError());
    check(scalar->elementsImpl(memory::any(1), ctx).encounteredError());
    auto pmr = sequence_type<int, std::pmr::polymorphic_allocator<int>>(scalar);
    auto composed = pmr->composeImpl({2, 3}, ctx);
    check(composed.hasValue() && memory::any_cast<const std::pmr::vector<int>&>(composed.value())
                                         .get_allocator()
                                         .resource() == memory::resource());
    using Nested = std::vector<std::optional<int>>;
    auto nested = sequence_type(optional);
    const Nested original{2, 4};
    const std::array<std::size_t, 2> path{1, 0};
    auto located = editor::internal::locate_value_impl(*nested, &original, path, ctx);
    check(located.hasValue() && located.value().first->equals(*scalar) &&
          *static_cast<const int*>(located.value().second) == 4);
    auto edit = [](const CType& type, const memory::any&,
                   CCallStackDebugContext& context) -> CResult<memory::any> {
        auto valid = type.validateBoxedImpl(memory::any(7), context);
        if (valid.encounteredError())
            return CResult<memory::any>::propagateFailure(valid);
        return memory::any(7);
    };
    auto updated =
        editor::internal::transform_path_impl(*nested, memory::any(original), path, edit, ctx);
    check(updated.hasValue() && memory::any_cast<const Nested&>(updated.value()) == Nested({2, 7}));
    const std::array<std::size_t, 2> wrong{1, 1};
    check(editor::internal::transform_path_impl(*nested, memory::any(original), wrong, edit, ctx)
              .encounteredError());
    check(editor::internal::locate_value_impl(*nested, &original, wrong, ctx).encounteredError());
    auto invalid = [](const CType&, const memory::any&,
                      CCallStackDebugContext&) -> CResult<memory::any> { return memory::any(99); };
    check(editor::internal::transform_path_impl(*nested, memory::any(original), path, invalid, ctx)
              .encounteredError());
    check(original == Nested({2, 4}));
}
} // namespace
int main() {
    test();
}
