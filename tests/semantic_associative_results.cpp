#include <lo6rs/reflection/associative.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <cstdlib>
#include <memory_resource>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good) {
    if (!good)
        std::abort();
}
template <class M> void test(const TypedType<M>& type, M& target, const CFormat& f) {
    CCallStackDebugContext ctx;
    CContext c;
    check(type->supportsResultValueOperations() && type->supportsResultIO(f, c));
    M good(target.get_allocator());
    good.emplace("z", 8);
    good.emplace("a", 1);
    M invalid(target.get_allocator());
    invalid.emplace("a", 30);
    M original(target, target.get_allocator());
    check(type->validateImpl(nullptr, ctx).encounteredError());
    auto wrong = type->validateBoxedImpl(memory::any(4), ctx);
    check(wrong.encounteredError() &&
          wrong.getError()->code() == ErrorCode::INVALID_BOXED_PROPERTY_TYPE);
    auto rejected = type->assignValueImpl(&target, memory::any(invalid), ctx);
    check(rejected.encounteredError() &&
          rejected.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION && target == original);
    check(type->assignValueImpl(&target, memory::any(good), ctx).hasValue() && target == good);
    check(type->restoreValueImpl(&target, memory::any(invalid), ctx).hasValue() &&
          target == invalid);
    check(type->validateImpl(&target, ctx).encounteredError());
    auto copied = type->copyValueImpl(&good, ctx);
    check(copied.hasValue() && memory::any_cast<M>(copied.value()) == good);
    const CType& erased = *type;
    const memory::any key(std::string("a")), other_key(std::string("z")),
        new_key(std::string("new"));
    auto entries = erased.entriesImpl(copied.value(), ctx);
    check(entries.hasValue() && entries.value().size() == 2);
    check(memory::any_cast<std::string>(entries.value()[0].first) == "a");
    auto composed = erased.composeEntriesImpl(entries.value(), ctx);
    check(composed.hasValue() && memory::any_cast<M>(composed.value()) == good);
    auto duplicates = entries.value();
    duplicates.push_back(duplicates.front());
    auto duplicate_edit = erased.composeEntriesImpl(duplicates, ctx);
    check(duplicate_edit.encounteredError() &&
          duplicate_edit.getError()->code() == ErrorCode::DUPLICATE_ASSOCIATIVE_KEY);
    auto changed = erased.mapSetImpl(copied.value(), key, memory::any(5), ctx);
    check(changed.hasValue() && memory::any_cast<M>(changed.value()).at("a") == 5);
    check(memory::any_cast<M>(copied.value()) == good);
    auto renamed = erased.mapRenameImpl(changed.value(), key, new_key, ctx);
    check(renamed.hasValue() && memory::any_cast<M>(renamed.value()).at("new") == 5);
    auto collision = erased.mapRenameImpl(copied.value(), key, other_key, ctx);
    check(collision.encounteredError() &&
          collision.getError()->code() == ErrorCode::DUPLICATE_ASSOCIATIVE_KEY);
    auto removed = erased.mapEraseImpl(renamed.value(), other_key, ctx);
    check(removed.hasValue() && memory::any_cast<M>(removed.value()).size() == 1);
    check(erased.assignValueImpl(&target, removed.value(), ctx).hasValue());
    check(target.size() == 1 && target.at("new") == 5 &&
          target.get_allocator() == original.get_allocator());
    check(erased.mapEraseImpl(copied.value(), new_key, ctx).encounteredError());
    check(erased.mapSetImpl(copied.value(), key, memory::any(99), ctx).encounteredError());
    check(erased.mapSetImpl(memory::any(8), key, memory::any(5), ctx).encounteredError());
    check(erased.entriesImpl(memory::any(8), ctx).encounteredError());
    check(string_type()->entriesImpl(memory::any(8), ctx).encounteredError());
    std::ostringstream out, raw;
    check(type->writeImpl(out, &good, f, c, ctx).hasValue());
    check(write_dispatch_impl(f, raw, good, c, ctx).hasValue() && raw.str() == out.str());
    std::istringstream input(out.str());
    check(type->readImpl(input, &target, f, c, ctx).hasValue() && target == good);
    for (std::size_t i = 0; i < out.str().size(); ++i) {
        target = original;
        std::istringstream truncated(out.str().substr(0, i));
        check(type->readImpl(truncated, &target, f, c, ctx).encounteredError() &&
              target == original);
    }
    std::ostringstream malformed;
    check(write_dispatch_impl(f, malformed, invalid, c, ctx).hasValue());
    std::istringstream invalid_input(malformed.str());
    auto failure = type->readImpl(invalid_input, &target, f, c, ctx);
    check(failure.encounteredError() &&
          failure.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION && target == original);
    std::ostringstream duplicate;
    // Manufacture a two-entry map with identical keys using the shared grammar.
    auto child = c.sequenceElement();
    auto item = child.sequenceElement();
    using namespace serialization::detail;
    check(sequence_begin_impl(duplicate, f, 2, c, ctx).hasValue());
    for (std::size_t i = 0; i < 2; ++i) {
        check(sequence_item_begin_impl(duplicate, f, c, i, ctx).hasValue());
        check(sequence_begin_impl(duplicate, f, 2, child, ctx).hasValue());
        check(sequence_item_begin_impl(duplicate, f, child, 0, ctx).hasValue());
        check(write_dispatch_impl(f, duplicate, std::string("a"), item, ctx).hasValue());
        check(sequence_item_end_impl(duplicate, f, child, ctx).hasValue());
        check(sequence_item_begin_impl(duplicate, f, child, 1, ctx).hasValue());
        check(write_dispatch_impl(f, duplicate, 1, item, ctx).hasValue());
        check(sequence_item_end_impl(duplicate, f, child, ctx).hasValue());
        check(sequence_end_impl(duplicate, f, child, ctx).hasValue());
        check(sequence_item_end_impl(duplicate, f, c, ctx).hasValue());
    }
    check(sequence_end_impl(duplicate, f, c, ctx).hasValue());
    std::istringstream duplicate_in(duplicate.str());
    check(type->readImpl(duplicate_in, &target, f, c, ctx).encounteredError() &&
          target == original);
    std::ostringstream bad_out;
    check(type->writeImpl(bad_out, &invalid, f, c, ctx).encounteredError() &&
          bad_out.str().empty());
    c.limits().m_maxCollection = 1;
    std::ostringstream limited;
    check(type->writeImpl(limited, &good, f, c, ctx).encounteredError() && limited.str().empty());
    check(target.get_allocator() == original.get_allocator());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)type->validateImpl(&invalid, throwing);
    } catch (const CException& e) {
        caught = e.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION;
    }
    check(caught);
#endif
}
} // namespace
int main() {
    for (auto f : formats()) {
        std::map<std::string, int> ordered{{"original", 3}};
        test(map_type<std::string, int>(string_type(), integer_type<int>(0, 10)), ordered, *f);
        std::unordered_map<std::string, int> hashed{{"original", 3}};
        test(unordered_map_type<std::string, int>(string_type(), integer_type<int>(0, 10)), hashed,
             *f);
        std::pmr::monotonic_buffer_resource resource;
        std::pmr::map<std::string, int> pmr(&resource);
        pmr.emplace("original", 3);
        test(map_type<std::string, int, std::less<std::string>,
                      std::pmr::polymorphic_allocator<std::pair<const std::string, int>>>(
                 string_type(), integer_type<int>(0, 10)),
             pmr, *f);
        check(pmr.get_allocator().resource() == &resource);
    }
}
