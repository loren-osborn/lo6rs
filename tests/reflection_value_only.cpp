#include <lo6rs/reflection/scalar_types.hpp>
#include <lo6rs/runtime_value.hpp>
#include <lo6rs/reflection/array.hpp>
#include <lo6rs/reflection/sequence.hpp>
#include <lo6rs/reflection/optional.hpp>
#include <lo6rs/geometry.hpp>
#include <lo6rs/byte_buffer.hpp>
#include <lo6rs/cstring.hpp>
#include <lo6rs/static_enum.hpp>
#include <lo6rs/bitfield.hpp>
#include <iostream>

// This program deliberately does not supply application_metadata_schema.
// Constructing and using independent native values must not register a class.
namespace {
template <class T>
concept Complete = requires { sizeof(T); };
static_assert(!LO6RS_HAS_RTTI);
static_assert(Complete<lo6rs::CObject>);
static_assert(std::derived_from<lo6rs::CType, lo6rs::CObject>);
static_assert(!Complete<lo6rs::CClassInfo>);
using namespace lo6rs;
void check(bool value_bool) {
    if (!value_bool)
        throw std::runtime_error("independent native value contract failed");
}
template <class Exception, class Action> void rejects(Action action) {
    try {
        action();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error("expected native value rejection");
}

void check_value_transitions() {
    const auto small_ptr = integer_type<int>(1, 5, 3);
    const auto large_ptr = integer_type<int>(10, 20, 15);
    CRuntimeValue small(small_ptr, 4);
    CRuntimeValue large(large_ptr, 18);
    const auto* small_address = small.address();
    const auto* large_address = large.address();
    small.swap(large);
    check(small.descriptor() == large_ptr && small.address() == large_address);
    check(large.descriptor() == small_ptr && large.address() == small_address);
    check(memory::any_cast<int>(small.boxed()) == 18 && large.get<int>() == 4);
    rejects<std::out_of_range>([&] { small.assign(4); });
    check(small.address() == large_address && small.get<int>() == 18);

    // Assignment through an alias must retain both storage and descriptor.
    auto& alias = small;
    small = alias;
    small = std::move(alias);
    check(small.address() == large_address && small.descriptor() == large_ptr);
    large = std::move(small);
    check(large.address() == large_address && large.get<int>() == 18);
    check(!small && !small.descriptor());
    rejects<std::logic_error>([&] { (void)small.address(); });
    rejects<std::logic_error>([&] { (void)small.boxed(); });
    rejects<std::logic_error>([&] { small.assign(15); });
    rejects<std::logic_error>([&] { small.reset(); });
    rejects<std::logic_error>([&] { (void)small.get<int>(); });
    CRuntimeValue empty_copy(small);
    check(!empty_copy && !empty_copy.descriptor());
    large = empty_copy;
    check(!large && !large.descriptor());
    small = CRuntimeValue(small_ptr);
    check(small.get<int>() == 3);
    large.swap(small);
    check(!small && large.descriptor() == small_ptr && large.get<int>() == 3);
}

class CCustomDefault final : public CNativeTypeBase<int> {
    int m_default;

public:
    explicit CCustomDefault(int value) : m_default(value) {}
    memory::any defaultValue() const override {
        return m_default;
    }
};
void check_exact_descriptor_contract() {
    static_assert(std::is_final_v<CNativeType<int>>);
    auto plain_ptr = value_type<int>();
    auto other_plain_ptr = value_type<int>();
    check(plain_ptr == other_plain_ptr);
    check(plain_ptr->supportsDirectNativeAssignment());
    check(object_cast<const CNativeType<int>>(plain_ptr.get()) != nullptr);
    auto first_ptr = make_type<CCustomDefault>(3);
    auto second_ptr = make_type<CCustomDefault>(7);
    check(first_ptr != second_ptr && !first_ptr->equals(*second_ptr));
    check(first_ptr->equals(*first_ptr));
    check(!plain_ptr->equals(*first_ptr) && !first_ptr->equals(*plain_ptr));
    check(!first_ptr->supportsDirectNativeAssignment());
    check(object_cast<const CNativeType<int>>(first_ptr.get()) == nullptr);
    check(CRuntimeValue(first_ptr).get<int>() == 3);
    check(CRuntimeValue(second_ptr).get<int>() == 7);
    auto default_ptr = value_type(5);
    check(!plain_ptr->equals(*default_ptr));
    check(default_ptr == value_type(5));
    check(byte_buffer_type() == byte_buffer_type());
    check(void_type() == void_type());
}

void check_descriptor_interning() {
    rejects<std::invalid_argument>([] { (void)canonical_type<int>({}); });
    std::weak_ptr<const CNativeTypeBase<int>> weak;
    {
        const auto first_ptr = integer_type<int>(101, 109, 104);
        const auto equal_ptr = integer_type<int>(101, 109, 104);
        const auto different_ptr = integer_type<int>(101, 109, 105);
        check(first_ptr == equal_ptr && first_ptr != different_ptr);
        weak = first_ptr;
    }
    check(weak.expired());
    const auto renewed_ptr = integer_type<int>(101, 109, 104);
    check(CRuntimeValue(renewed_ptr).get<int>() == 104);
    check(renewed_ptr == integer_type<int>(101, 109, 104));
}

void check_result_scalar_contract() {
    using serialization::CContext;
    auto type_ptr = integer_type<int>(1, 5, 3);
    const CType& type = *type_ptr;
    CCallStackDebugContext ctx;
    CCallStackDebugContext::CFrame frame(ctx, {"property transaction"});
    check(type.supportsResultValueOperations());
    int target = 3;
    const auto invalid = type.assignValueImpl(&target, memory::any(9), ctx);
    check(invalid.encounteredError() &&
          invalid.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(invalid.context() && invalid.context()->m_operation == "property transaction");
    check(target == 3);
    const auto wrong = type.assignValueImpl(&target, memory::any(4.0), ctx);
    check(wrong.encounteredError() &&
          wrong.getError()->code() == ErrorCode::INVALID_BOXED_PROPERTY_TYPE);
    check(target == 3);
    check(type.assignValueImpl(&target, memory::any(5), ctx).hasValue() && target == 5);
    check(type.restoreValueImpl(&target, memory::any(9), ctx).hasValue() && target == 9);
    const auto snapshot = type.copyValueImpl(&target, ctx);
    check(snapshot.hasValue() && memory::any_cast<int>(snapshot.value()) == 9);
    check(type.validateImpl(nullptr, ctx).encounteredError());
    check(type.restoreValueImpl(nullptr, memory::any(3), ctx).encounteredError());
    alignas(int) std::byte storage[sizeof(int)];
    check(type.constructOwnedValueImpl(storage, memory::any(9), ctx).encounteredError());
    check(type.constructOwnedValueImpl(storage, memory::any(2), ctx).hasValue());
    check(*std::launder(reinterpret_cast<int*>(storage)) == 2);
    type.destroyOwnedValue(storage);
    for (auto format_ptr : serialization::formats()) {
        CContext c;
        check(type.supportsResultIO(*format_ptr, c));
        std::stringstream bytes;
        check(type.writeImpl(bytes, &target, *format_ptr, c, ctx).encounteredError());
        check(bytes.str().empty());
        const int valid = 4;
        check(type.writeImpl(bytes, &valid, *format_ptr, c, ctx).hasValue());
        const auto decoded = type.readValueImpl(bytes, &target, *format_ptr, c, ctx);
        check(decoded.hasValue() && memory::any_cast<int>(decoded.value()) == 4 && target == 9);
        bytes.clear();
        bytes.seekg(0);
        check(type.readImpl(bytes, &target, *format_ptr, c, ctx).hasValue() && target == 4);
        std::stringstream truncated;
        check(type.readImpl(truncated, &target, *format_ptr, c, ctx).encounteredError() &&
              target == 4);
        std::stringstream out_of_range;
        const auto plain = value_type<int>();
        const int bad = 9;
        check(plain->writeImpl(out_of_range, &bad, *format_ptr, c, ctx).hasValue());
        const auto rejected = type.readImpl(out_of_range, &target, *format_ptr, c, ctx);
        check(rejected.encounteredError() &&
              rejected.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
        check(target == 4);
        target = 9;
    }
    const auto custom = make_type<CCustomDefault>(3);
    check(!custom->supportsResultValueOperations());
    check(custom->validateImpl(&target, ctx).encounteredError());
    const auto floating = float_type<float>(-1, 1);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    check(floating->validateImpl(&nan, ctx).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    try {
        (void)type.assignValueImpl(&target, memory::any(9), throwing);
        check(false);
    } catch (const CSpecificException<CError>& exception) {
        check(exception.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    }
#endif
}

template <class S> void check_result_strings() {
    using namespace serialization;
    const auto type = value_type<S>();
    CCallStackDebugContext ctx;
    S target("old");
    const S expected("a\n\"b");
    for (auto f : formats()) {
        CContext c;
        check(type->supportsResultIO(*f, c));
        std::stringstream bytes, legacy;
        check(type->writeImpl(bytes, &expected, *f, c, ctx).hasValue());
        if (f->m_type == ilcpl::type_id<CText>())
            CCodec<S, CText>::write(legacy, expected, c);
        else if (f->m_type == ilcpl::type_id<CLegacyText>())
            CCodec<S, CLegacyText>::write(legacy, expected, c);
        else if (f->m_type == ilcpl::type_id<CBinary>())
            CCodec<S, CBinary>::write(legacy, expected, c);
        else if (f->m_type == ilcpl::type_id<CWire>())
            CCodec<S, CWire>::write(legacy, expected, c);
        check(bytes.str() == legacy.str());
        check(type->readImpl(bytes, &target, *f, c, ctx).hasValue() && target == expected);
        std::stringstream truncated(legacy.str().substr(0, legacy.str().size() - 1));
        check(type->readImpl(truncated, &target, *f, c, ctx).encounteredError());
        check(target == expected);
        check(type->assignValueImpl(&target, memory::any(3), ctx).encounteredError());
    }
}

void check_result_enumerations() {
    using namespace serialization;
    enum class Choice : int { FIRST = -2, SECOND = 7 };
    const auto type = enum_type<Choice>(
        {{Choice::FIRST, {"first", "First"}}, {Choice::SECOND, {"second", "Second"}}});
    const auto plain = value_type<Choice>();
    CCallStackDebugContext ctx;
    Choice target = Choice::FIRST;
    check(type->supportsResultValueOperations());
    check(type->assignValueImpl(&target, memory::any(Choice::SECOND), ctx).hasValue());
    check(type->assignValueImpl(&target, memory::any(static_cast<Choice>(9)), ctx)
              .encounteredError());
    check(target == Choice::SECOND);
    check(type->validateImpl(nullptr, ctx).encounteredError());
    for (auto f : formats()) {
        CContext c;
        check(plain->supportsResultIO(*f, c));

        check(type->supportsResultIO(*f, c));
        std::stringstream stream;
        const auto invalid = static_cast<Choice>(9);
        check(type->writeImpl(stream, &invalid, *f, c, ctx).encounteredError());
        check(stream.str().empty());
        if (f->m_bHumanReadable || f->m_bNamedEnumerations) {
            const auto text = value_type<std::string>();
            const std::string unknown = "unknown";
            check(text->writeImpl(stream, &unknown, *f, c, ctx).hasValue());
        } else
            check(plain->writeImpl(stream, &invalid, *f, c, ctx).hasValue());
        check(type->readImpl(stream, &target, *f, c, ctx).encounteredError());
        check(target == Choice::SECOND);
        std::stringstream valid;
        const auto first = Choice::FIRST;
        check(type->writeImpl(valid, &first, *f, c, ctx).hasValue());
        check(type->readImpl(valid, &target, *f, c, ctx).hasValue());
        check(target == first);
        target = Choice::SECOND;
    }
}

void check_result_collections() {
    using namespace serialization;
    using Storage = std::vector<std::optional<int>>;
    const auto bounded = integer_type<int>(1, 5, 3);
    const auto type_ptr = sequence_type(optional_type(bounded));
    const auto plain_ptr = sequence_type(optional_type(value_type<int>()));
    const CType& type = *type_ptr;
    CCallStackDebugContext ctx;
    const Storage values{2, std::nullopt, 5}, invalid{1, 9};
    check(type.supportsResultValueOperations());
    Storage target{3};
    const auto wrong = type.assignValueImpl(&target, memory::any(invalid), ctx);
    check(wrong.encounteredError() &&
          wrong.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
    check(target == Storage{3});
    check(type.assignValueImpl(&target, memory::any(values), ctx).hasValue() && target == values);
    check(type.restoreValueImpl(&target, memory::any(invalid), ctx).hasValue() &&
          target == invalid);
    const auto snapshot = type.copyValueImpl(&target, ctx);
    check(snapshot.hasValue() && memory::any_cast<Storage>(snapshot.value()) == invalid);
    check(!sequence_type(make_type<CCustomDefault>(3))->supportsResultValueOperations());
    for (auto format_ptr : formats()) {
        CContext c;
        check(type.supportsResultIO(*format_ptr, c));
        std::stringstream bytes, golden;
        check(type.writeImpl(bytes, &values, *format_ptr, c, ctx).hasValue());
        const auto output = bytes.str();
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), *format_ptr, golden, values, c);
        check(output == golden.str());
        check(type.readImpl(bytes, &target, *format_ptr, c, ctx).hasValue() && target == values);
        std::stringstream invalid_bytes;
        check(plain_ptr->writeImpl(invalid_bytes, &invalid, *format_ptr, c, ctx).hasValue());
        const auto rejected = type.readImpl(invalid_bytes, &target, *format_ptr, c, ctx);
        check(rejected.encounteredError() &&
              rejected.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
        check(rejected.describeError().find("read collection element 1") != std::string::npos);
        check(target == values);
        std::stringstream no_output;
        check(type.writeImpl(no_output, &invalid, *format_ptr, c, ctx).encounteredError());
        check(no_output.str().empty());
        for (std::size_t n = 0; n < output.size(); ++n) {
            std::stringstream truncated(output.substr(0, n));
            check(type.readImpl(truncated, &target, *format_ptr, c, ctx).encounteredError());
            check(target == values);
        }
        CContext limited;
        limited.limits().m_maxCollection = 1;
        std::stringstream excess(output);
        check(type.readImpl(excess, &target, *format_ptr, limited, ctx).encounteredError());
        check(target == values);
        CContext shallow;
        shallow.limits().m_maxDepth = 1;
        std::stringstream shallow_bytes(output);
        check(type.readImpl(shallow_bytes, &target, *format_ptr, shallow, ctx).encounteredError());
        check(target == values);
        std::pmr::monotonic_buffer_resource resource;
        const auto pmr = sequence_type<int, std::pmr::polymorphic_allocator<int>>(bounded);
        const std::pmr::vector<int> pmr_source{1, 5};
        std::pmr::vector<int> pmr_target(&resource);
        std::stringstream pmr_bytes;
        check(pmr->writeImpl(pmr_bytes, &pmr_source, *format_ptr, c, ctx).hasValue());
        check(pmr->readImpl(pmr_bytes, &pmr_target, *format_ptr, c, ctx).hasValue());
        check(pmr_target == pmr_source && pmr_target.get_allocator().resource() == &resource);
        const auto optional = optional_type(bounded);
        const std::vector<int> two{1, 2};
        auto vector_ptr = sequence_type(bounded);
        std::stringstream two_bytes;
        check(vector_ptr->writeImpl(two_bytes, &two, *format_ptr, c, ctx).hasValue());
        std::optional<int> optional_target{3};
        check(optional->readImpl(two_bytes, &optional_target, *format_ptr, c, ctx)
                  .encounteredError());
        check(optional_target == 3);
    }
}

void check_result_arrays() {
    using namespace serialization;
    using Storage = std::array<int, 2>;
    const auto bounded = integer_type<int>(1, 5, 3);
    const auto type = array_type<int, 2>(bounded);
    const auto plain = array_type<int, 2>(value_type<int>());
    const Storage valid{2, 5}, invalid{1, 9};
    Storage target{3, 4};
    CCallStackDebugContext ctx;
    check(type->supportsResultValueOperations());
    check(type->assignValueImpl(&target, memory::any(invalid), ctx).encounteredError());
    check(target == Storage{3, 4});
    check(type->assignValueImpl(&target, memory::any(valid), ctx).hasValue() && target == valid);
    check(type->restoreValueImpl(&target, memory::any(invalid), ctx).hasValue() &&
          target == invalid);
    check(type->assignValueImpl(&target, memory::any(1), ctx).encounteredError());
    check(type->restoreValueImpl(nullptr, memory::any(valid), ctx).encounteredError());
    check(!array_type<int, 2>(make_type<CCustomDefault>(3))->supportsResultValueOperations());
    check(
        !array_type<std::vector<int>, 2>(sequence_type(bounded))->supportsResultValueOperations());
    const auto nested = array_type<Storage, 2>(type);
    check(nested->supportsResultValueOperations());
    for (auto format_ptr : formats()) {
        CContext c;
        check(type->supportsResultIO(*format_ptr, c));
        std::stringstream bytes, golden;
        check(type->writeImpl(bytes, &valid, *format_ptr, c, ctx).hasValue());
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), *format_ptr, golden, valid, c);
        check(bytes.str() == golden.str());
        check(type->readImpl(bytes, &target, *format_ptr, c, ctx).hasValue() && target == valid);
        for (std::size_t n = 0; n < golden.str().size(); ++n) {
            std::stringstream truncated(golden.str().substr(0, n));
            check(type->readImpl(truncated, &target, *format_ptr, c, ctx).encounteredError());
            check(target == valid);
        }
        std::stringstream bad;
        check(plain->writeImpl(bad, &invalid, *format_ptr, c, ctx).hasValue());
        const auto rejected = type->readImpl(bad, &target, *format_ptr, c, ctx);
        check(rejected.encounteredError() &&
              rejected.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
        check(rejected.describeError().find("read collection element 1") != std::string::npos);
        check(target == valid);
        std::stringstream no_output;
        check(type->writeImpl(no_output, &invalid, *format_ptr, c, ctx).encounteredError());
        check(no_output.str().empty());
        for (const std::vector<int>& wrong : {std::vector<int>{1}, std::vector<int>{1, 2, 3}}) {
            std::stringstream cardinality;
            write_dispatch(static_cast<ConfiguredFormats*>(nullptr), *format_ptr, cardinality,
                           wrong, c);
            check(type->readImpl(cardinality, &target, *format_ptr, c, ctx).encounteredError());
            check(target == valid);
        }
        CContext limited;
        limited.limits().m_maxCollection = 1;
        std::stringstream excess(golden.str());
        check(type->readImpl(excess, &target, *format_ptr, limited, ctx).encounteredError());
        check(target == valid);
        const auto empty = array_type<int, 0>(bounded);
        std::array<int, 0> empty_value{};
        std::stringstream zero;
        check(empty->writeImpl(zero, &empty_value, *format_ptr, c, ctx).hasValue());
        check(empty->readImpl(zero, &empty_value, *format_ptr, c, ctx).hasValue());
        const std::array<Storage, 2> nested_value{valid, valid};
        std::array<Storage, 2> nested_target{};
        std::stringstream nested_bytes;
        check(nested->writeImpl(nested_bytes, &nested_value, *format_ptr, c, ctx).hasValue());
        check(nested->readImpl(nested_bytes, &nested_target, *format_ptr, c, ctx).hasValue());
        check(nested_target == nested_value);
    }
}

void check_native_assignment() {
    const auto type_ptr = integer_type<int>(1, 5, 3);
    check(type_ptr->supportsDirectNativeAssignment());
    int target = 3;
    const int valid = 5, invalid = 9;
    type_ptr->assignNativeValue(&target, &valid);
    check(target == 5);
    rejects<std::out_of_range>([&] { type_ptr->assignNativeValue(&target, &invalid); });
    check(target == 5);
    // A rollback restores the saved native representation, not a new edit.
    type_ptr->restoreNativeValue(&target, &invalid);
    check(target == 9);
    rejects<std::out_of_range>([&] { type_ptr->assignNativeValue(&target, &target); });
    check(target == 9);
    type_ptr->restoreNativeValue(&target, &target);
    check(target == 9);
    type_ptr->assignNativeValue(&target, &valid);
    type_ptr->assignNativeValue(&target, &target);
    check(target == 5);
}
} // namespace
int main() try {
    check_value_transitions();
    check_descriptor_interning();
    check_exact_descriptor_contract();
    check_native_assignment();
    check_result_scalar_contract();
    check_result_enumerations();
    check_result_strings<std::string>();
    check_result_strings<memory::String>();
    check_result_strings<std::pmr::string>();
    check_result_collections();
    check_result_arrays();
    auto type_ptr = integer_type<int>(1, 5, 3);
    check(type_ptr->definitionObject());
    // The optional metaclasses are not registered merely by creating a type.
    try {
        (void)type_ptr->GetClassInfo();
        throw std::runtime_error("unexpected value-only metaclass bootstrap");
    } catch (const std::logic_error&) {
        // Correct: no metadata provider or class registry linked here.
    }
    CRuntimeValue value(type_ptr);
    check(value.get<int>() == 3);
    value.assign(5);
    try {
        value.assign(6);
        throw std::runtime_error("out-of-range assignment accepted");
    } catch (const std::out_of_range&) {
        check(value.get<int>() == 5);
    }
    for (auto format_ptr : serialization::formats()) {
        serialization::CContext context;
        std::stringstream bytes;
        type_ptr->write(bytes, value.address(), *format_ptr, context);
        CRuntimeValue decoded(type_ptr, type_ptr->readDefault(bytes, *format_ptr, context));
        check(decoded.get<int>() == 5);
    }
    CRuntimeValue array(array_type<int, 2>(type_ptr));
    check(array.get<std::array<int, 2>>() == std::array<int, 2>{3, 3});
    CRuntimeValue point(point_type(type_ptr));
    check(point.get<CPoint2<int>>() == CPoint2<int>{3, 3});
    std::cout << "independent value storage passed\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
