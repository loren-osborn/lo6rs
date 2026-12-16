#include <lo6rs/bitfield.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <lo6rs/reflection/array.hpp>
#include <lo6rs/reflection/sequence.hpp>
#include <lo6rs/reflection/associative.hpp>
#include <lo6rs/reflection/enumeration.hpp>
#include <iostream>

namespace lo6rs_test_type_capabilities {

using namespace lo6rs;

#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

// A concrete descriptor exposes only the capabilities it implements. The
// erased CType facade is deliberately not a compile-time capability provider.
static_assert(NumericDescriptor<CIntegerType<int>>);
static_assert(NumericDescriptor<CFloatType<double>>);
static_assert(!NumericDescriptor<CNativeType<std::string>>);
static_assert(!NumericDescriptor<CType>);
static_assert(PackedFieldDescriptor<CIntegerType<int>>);
static_assert(PackedFieldDescriptor<CNativeType<bool>>);
static_assert(std::constructible_from<CBitfieldField, CName, std::size_t, std::size_t,
                                      std::shared_ptr<const CNativeType<bool>>>);
static_assert(!std::constructible_from<CBitfieldField, CName, std::size_t, std::size_t,
                                       std::shared_ptr<const CNativeType<int>>>);
static_assert(PackedFieldDescriptor<CEnumeratedType<unsigned>>);
static_assert(!PackedFieldDescriptor<CFloatType<double>>);
static_assert(!PackedFieldDescriptor<CNativeType<int>>);
static_assert(std::constructible_from<CBitfieldField, CName, std::size_t, std::size_t,
                                      std::shared_ptr<CIntegerType<int>>>);
static_assert(!std::constructible_from<CBitfieldField, CName, std::size_t, std::size_t,
                                       std::shared_ptr<CFloatType<double>>>);
static_assert(EnumerationDescriptor<CEnumeratedType<unsigned>>);
static_assert(!EnumerationDescriptor<CIntegerType<int>>);
static_assert(CollectionDescriptor<CArrayType<int, 2>>);
static_assert(CollectionDescriptor<CSequenceType<int>>);
static_assert(!CollectionDescriptor<CNativeType<int>>);
static_assert(AssociativeDescriptor<CAssociativeType<std::map<int, int>>>);
static_assert(!AssociativeDescriptor<CSequenceType<int>>);

// No capability interface inheritance is required for compile-time use.
struct CStandaloneNumeric {
    std::optional<CNumericBounds> capNumericBounds() const noexcept {
        return CNumericBounds{1, 9};
    }
};
static_assert(NumericDescriptor<CStandaloneNumeric>);

// A consumer can expose a capability without inheriting a numeric interface.
// The same ordinary method is used by both the concrete and erased caller.
class CCustomNumeric final : public CCapabilityType<CCustomNumeric, CNativeTypeBase<int>> {
public:
    std::optional<CNumericBounds> capNumericBounds() const noexcept {
        return CNumericBounds{1, 9};
    }
};
static_assert(NumericDescriptor<CCustomNumeric>);

// A throwing operation cannot populate a noexcept slot, and an exact
// result type is required even if another result would be convertible.
class CThrowingNumeric final : public CCapabilityType<CThrowingNumeric, CNativeTypeBase<int>> {
public:
    std::optional<CNumericBounds> capNumericBounds() const {
        return CNumericBounds{1, 9};
    }
};
class CWrongNumeric final : public CCapabilityType<CWrongNumeric, CNativeTypeBase<int>> {
public:
    CNumericBounds capNumericBounds() const noexcept {
        return {1, 9};
    }
};
static_assert(!detail::bind_numeric_capability_table<CThrowingNumeric>.m_pNumericBounds);
static_assert(!detail::bind_numeric_capability_table<CWrongNumeric>.m_pNumericBounds);
static_assert(!detail::bind_fallback_storage_pointer<CNativeType<std::string>>());

template <NumericDescriptor D> auto bounds(const D& descriptor) {
    return descriptor.capNumericBounds();
}

int run() {
    try {
        CIntegerType<int> concrete(-4, 15, 2);
        LO6RS_TEST_CHECK(concrete.tryFallbackFromDouble(4).hasValue());
        LO6RS_TEST_CHECK(concrete.tryFallbackFromDouble(1.5).encounteredError());
        LO6RS_TEST_CHECK(concrete.tryFallbackFromDouble(16).encounteredError());
        LO6RS_TEST_CHECK(concrete.tryFallbackFromWord(1).hasValue());
        LO6RS_TEST_CHECK(concrete.tryFallbackFromWord(1ULL << 40).encounteredError());
        LO6RS_TEST_CHECK(concrete.tryCapability<CNumericCapability>().hasValue());
        LO6RS_TEST_CHECK(concrete.tryCapability<CAssociativeCapability>().encounteredError());
        LO6RS_TEST_CHECK(bounds(concrete)->m_maximum == 15);
        LO6RS_TEST_CHECK(bounds(CStandaloneNumeric{})->m_minimum == 1);
        CThrowingNumeric throwing;
        CWrongNumeric wrong;
        LO6RS_TEST_CHECK(!throwing.hasCapability<CNumericCapability>());
        LO6RS_TEST_CHECK(!wrong.hasCapability<CNumericCapability>());
        LO6RS_TEST_CHECK(!string_type()->hasCapability<CFallbackStorageCapability>());
        LO6RS_TEST_CHECK(integer_type<int>()->hasCapability<CFallbackStorageCapability>());
        CCustomNumeric custom;
        LO6RS_TEST_CHECK(memory::any_cast<int>(custom.capFallbackFromDouble(1.0)) == 1);
        LO6RS_TEST_CHECK(custom.tryFallbackFromDouble(1.0).encounteredError());
        const CType& erased_custom = custom;
        LO6RS_TEST_CHECK(bounds(custom)->m_maximum == 9);
        LO6RS_TEST_CHECK(erased_custom.hasCapability<CNumericCapability>());
        LO6RS_TEST_CHECK(erased_custom.numericBounds()->m_minimum == 1);
        LO6RS_TEST_CHECK(!erased_custom.hasCapability<CEnumerationCapability>());
        auto integer_ptr = integer_type<int>(-4, 15, 2);
        auto packed_ptr = bitfield_type<std::uint8_t>(
            {CBitfieldField({"signed", "Signed"}, 0, 4,
                            memory::make_shared<CIntegerType<int>>(-8, 7, -2)),
             CBitfieldField({"flag", "Flag"}, 4, 1, boolean_type())});
        auto packed = packed_ptr->defaultValue();
        LO6RS_TEST_CHECK(memory::any_cast<int>(packed_ptr->bitfieldGet(packed, "signed")) == -2);
        LO6RS_TEST_CHECK(packed_ptr->hasCapability<CBitfieldCapability>());
        auto floating_ptr = float_type<double>(0, 1);
        auto text_ptr = string_type();
        auto enum_ptr = enum_type<unsigned>({{1, {"one", "One"}}, {2, {"two", "Two"}}});
        auto array_ptr = array_type<int, 2>(integer_ptr);
        auto other_ptr = integer_type<int>(-20, 100);
        LO6RS_TEST_CHECK(integer_ptr->hasCapability<CNumericCapability>());
        LO6RS_TEST_CHECK(other_ptr->hasCapability<CNumericCapability>());
        LO6RS_TEST_CHECK(integer_ptr->numericBounds()->m_maximum == 15);
        LO6RS_TEST_CHECK(other_ptr->numericBounds()->m_maximum == 100);
        LO6RS_TEST_CHECK(floating_ptr->hasCapability<CNumericCapability>());
        LO6RS_TEST_CHECK(!text_ptr->hasCapability<CNumericCapability>() &&
                         !text_ptr->numericBounds());
        LO6RS_TEST_CHECK(!integer_ptr->hasCapability<CEnumerationCapability>());
        LO6RS_TEST_CHECK(enum_ptr->hasCapability<CEnumerationCapability>());
        LO6RS_TEST_CHECK(enum_ptr->enumName(2U) == "two");
        LO6RS_TEST_CHECK(array_ptr->hasCapability<CCollectionCapability>());
        LO6RS_TEST_CHECK(array_ptr->fixedExtent() == 2 &&
                         array_ptr->elementType() == integer_ptr.get());
        LO6RS_TEST_CHECK(memory::any_cast<std::array<int, 2>>(array_ptr->compose({1, 2})) ==
                         (std::array<int, 2>{1, 2}));
        LO6RS_TEST_CHECK(!integer_ptr->hasCapability<CCollectionCapability>());
        LO6RS_TEST_CHECK(!integer_ptr->elementType() && !integer_ptr->fixedExtent());
        bool rejected_bool = false;
        try {
            (void)integer_ptr->compose({1});
        } catch (const std::logic_error&) {
            rejected_bool = true;
        }
        LO6RS_TEST_CHECK(rejected_bool);
        std::cout << "type capability contracts: pass\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_type_capabilities

#undef LO6RS_TEST_CHECK

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_type_capabilities::run();
}
#endif
