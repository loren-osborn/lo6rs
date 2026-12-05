#include <lo6rs/lo6rs.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

static_assert(!std::is_copy_constructible_v<CClassInfo> && !std::is_copy_assignable_v<CClassInfo>);
static_assert(!std::is_move_constructible_v<CClassInfo> && !std::is_move_assignable_v<CClassInfo>);

struct Base : CObject {
    int value = 3;
    int get() const {
        return value;
    }
    LO6RS_DECLARE_CLASS(Base, CObject);
};
LO6RS_BEGIN_CLASS(Base, "Publication Base")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_METHOD(get, "Get", integer_type<int>());
LO6RS_END_CLASS()

struct Bridge : Base {
    const CClassInfo& descriptor;
    explicit Bridge(const CClassInfo& d) : descriptor(d) {}
    const CClassInfo& class_info() const override {
        return descriptor;
    }
};

template <class Action> void rejects_mutation(Action action) {
    try {
        action();
    } catch (const std::logic_error& error) {
        CHECK(std::string_view(error.what()) == "class definition already published");
        return;
    }
    throw std::runtime_error("published descriptor accepted mutation");
}

static void check_publication(std::string_view mode) {
    auto pending = std::make_unique<CClassInfo>(Name{"PublicationRuntime", "Publication Runtime"},
                                                &Base::static_class_info());
    auto* alias = pending.get();
    // The compatibility profile is legal before publication.
    alias->add_profile({"original", "Original"}, {});
    const auto& cls = register_runtime_class(
        std::move(pending), [](const CClassInfo& d) { return std::make_unique<Bridge>(d); });
    CHECK(alias == &cls && cls.is_published());
    const auto* profile = &cls.profile("original");
    const auto* property = &cls.property("value");
    const auto* method = &cls.method("get");
    if (mode != "profile")
        rejects_mutation([&] { alias->set_factory<Base>(); });
    if (mode != "factory")
        rejects_mutation([&] { alias->add_profile({"late", "Late"}, {}); });
    rejects_mutation([&] { alias->mark_recovery_only(); });
    rejects_mutation([&] { alias->set_generated_bridges(nullptr, {}); });
    rejects_mutation([&] { alias->add_metadata("late", 1); });
    rejects_mutation([&] { alias->add_property_metadata("value", "late", 1); });
    rejects_mutation(
        [&] { alias->mark_runtime_extensible("get", RuntimeOverride::FALLBACK_ALLOWED); });
    rejects_mutation(
        [&] { alias->add_property(Name{"newValue"}, &Base::value, integer_type<int>()); });
    rejects_mutation(
        [&] { alias->add_method(Name{"newMethod"}, &Base::get, integer_type<int>()); });
    rejects_mutation([&] {
        alias->add_managed_property(Name{"managedValue"}, &Base::value, integer_type<int>(),
                                    [](Base& b, const int& v) { b.value = v; });
    });
    CHECK(cls.profiles().size() == 1 && &cls.profile("original") == profile);
    CHECK(&cls.property("value") == property && &cls.method("get") == method);
    CHECK(!cls.recovery_only() && cls.constructible());
    auto instance = cls.create();
    CHECK(&instance->class_info() == &cls && dynamic_cast<Bridge*>(instance.get()));
}

// A manually assembled native descriptor must not publish a mismatched
// instance merely because it was given a valid native default constructor.
static void check_native_factory() {
    static CClassInfo incorrect(Name{"IncorrectFactory", "Incorrect Factory"},
                                &Base::static_class_info());
    incorrect.set_factory<Base>();
    lo6rs::detail::register_class(incorrect);
    bool rejected = false;
    try {
        (void)incorrect.create();
    } catch (const std::logic_error&) {
        rejected = true;
    }
    CHECK(rejected);
    auto good = Base::static_class_info().create();
    CHECK(good && &good->class_info() == &Base::static_class_info());
}

int main(int argc, char** argv) try {
    check_publication(argc > 1 ? argv[1] : "all");
    check_native_factory();
    std::cout << "class publication contract PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
