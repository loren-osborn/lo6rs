#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <iostream>

using namespace lo6rs;
namespace {
void check(bool value_bool, const char* message_ptr) {
    if (!value_bool)
        throw std::runtime_error(message_ptr);
}
template <class Action> void rejects(Action action, const char* message_ptr) {
    try {
        action();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error(message_ptr);
}
struct CMoveOnly {
    int m_value = 3;
    CMoveOnly() = default;
    CMoveOnly(const CMoveOnly&) = delete;
    CMoveOnly& operator=(const CMoveOnly&) = delete;
    CMoveOnly(CMoveOnly&&) = default;
    CMoveOnly& operator=(CMoveOnly&&) = default;
};
void check_unboxable_assignment() {
    CNativeType<CMoveOnly> descriptor;
    CMoveOnly value;
    // Neither std::any nor the Boost compatibility backend can box this type.
    for (const auto& boxed : {memory::any{}, memory::any(42)}) {
        bool rejected_bool = false;
        try {
            descriptor.assignValue(&value, boxed);
        } catch (const memory::bad_any_cast&) {
            rejected_bool = true;
        }
        check(rejected_bool && value.m_value == 3, "unboxable assignment changed native value");
    }
}
class CInvalidLayout final : public CNativeTypeBase<int> {
    std::size_t m_size, m_alignment;
    bool m_bOwned;

public:
    CInvalidLayout(std::size_t size, std::size_t alignment, bool owned_bool)
        : m_size(size), m_alignment(alignment), m_bOwned(owned_bool) {}
    std::size_t size() const noexcept override {
        return m_size;
    }
    std::size_t alignment() const noexcept override {
        return m_alignment;
    }
    bool supportsOwnedValue() const noexcept override {
        return m_bOwned;
    }
};
void exercise(const TypedType<int>& type) {
    rejects([&] { (void)CRuntimeValue(type, 3); }, "invalid runtime value accepted");
    CRuntimeDefinedClass cls({"InvalidLayout", "Invalid Layout"}, &CObject::GetStaticClassInfo());
    rejects([&] { cls.addRuntimeProperty({"value", "Value"}, type); },
            "invalid runtime property accepted");
    check(cls.ownProperties().empty(), "failed property publication changed class");
    rejects([&] { (void)CDynamicPropertySchema{{"invalid", type}}; },
            "invalid owned layout accepted by dynamic vocabulary");
}
} // namespace
int main() try {
    check_unboxable_assignment();
    for (const auto& type : {memory::make_shared<CInvalidLayout>(0, alignof(int), true),
                             memory::make_shared<CInvalidLayout>(sizeof(int), 0, true),
                             memory::make_shared<CInvalidLayout>(sizeof(int), 3, true),
                             memory::make_shared<CInvalidLayout>(sizeof(int), alignof(int), false)})
        exercise(type);
    auto type_ptr = integer_type<int>(1, 5, 3);
    CDynamicPropertySchema vocabulary{{"rank", type_ptr}};
    check(vocabulary.require("rank").m_pType == type_ptr, "valid descriptor rejected");
    CRuntimeDefinedClass cls({"GoodLayout", "Good Layout"}, &CObject::GetStaticClassInfo());
    cls.addRuntimeProperty({"rank", "Rank"}, type_ptr);
    check(cls.ownProperties().size() == 1, "valid runtime property rejected");
    CRuntimeValue value(type_ptr);
    check(value.get<int>() == 3, "valid native default changed");
    rejects([&] { (void)CDynamicPropertySchema{{"rank", nullptr}}; }, "null descriptor accepted");
    rejects([&] { (void)CDynamicPropertySchema{{"rank", type_ptr}, {"rank", type_ptr}}; },
            "duplicate tag accepted");
    std::cout << "owned value layout contracts passed\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
