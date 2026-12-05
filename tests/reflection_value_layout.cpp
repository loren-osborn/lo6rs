#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <iostream>

using namespace lo6rs;
namespace {
void check(bool value, const char* message) {
    if (!value)
        throw std::runtime_error(message);
}
template <class Action> void rejects(Action action, const char* message) {
    try {
        action();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error(message);
}
class InvalidLayout final : public CNativeType<int> {
    std::size_t size_, alignment_;
    bool m_owned;

public:
    InvalidLayout(std::size_t size, std::size_t alignment, bool owned)
        : size_(size), alignment_(alignment), m_owned(owned) {}
    std::size_t size() const noexcept override {
        return size_;
    }
    std::size_t alignment() const noexcept override {
        return alignment_;
    }
    bool supportsOwnedValue() const noexcept override {
        return m_owned;
    }
};
void exercise(const TypedType<int>& type) {
    rejects([&] { (void)CRuntimeValue(type, 3); }, "invalid runtime value accepted");
    CRuntimeDefinedClass cls({"InvalidLayout", "Invalid Layout"}, &CObject::static_class_info());
    rejects([&] { cls.add_runtime_property({"value", "Value"}, type); },
            "invalid runtime property accepted");
    check(cls.own_properties().empty(), "failed property publication changed class");
    rejects([&] { (void)CDynamicPropertySchema{{"invalid", type}}; },
            "invalid owned layout accepted by dynamic vocabulary");
}
} // namespace
int main() try {
    for (const auto& type : {memory::make_shared<InvalidLayout>(0, alignof(int), true),
                             memory::make_shared<InvalidLayout>(sizeof(int), 0, true),
                             memory::make_shared<InvalidLayout>(sizeof(int), 3, true),
                             memory::make_shared<InvalidLayout>(sizeof(int), alignof(int), false)})
        exercise(type);
    auto type = integer_type<int>(1, 5, 3);
    CDynamicPropertySchema vocabulary{{"rank", type}};
    check(vocabulary.require("rank").type == type, "valid descriptor rejected");
    CRuntimeDefinedClass cls({"GoodLayout", "Good Layout"}, &CObject::static_class_info());
    cls.add_runtime_property({"rank", "Rank"}, type);
    check(cls.own_properties().size() == 1, "valid runtime property rejected");
    CRuntimeValue value(type);
    check(value.get<int>() == 3, "valid native default changed");
    rejects([&] { (void)CDynamicPropertySchema{{"rank", nullptr}}; }, "null descriptor accepted");
    rejects([&] { (void)CDynamicPropertySchema{{"rank", type}, {"rank", type}}; },
            "duplicate tag accepted");
    std::cout << "owned value layout contracts passed\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
