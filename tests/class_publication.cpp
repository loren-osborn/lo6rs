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

struct CBase : CObject {
    int value = 3;
    int get() const {
        return value;
    }
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBase, "Base", "Publication Base")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_METHOD(get, "Get", integer_type<int>());
LO6RS_END_CLASS()

struct CBridge : CBase {
    const CClassInfo& descriptor;
    explicit CBridge(const CClassInfo& d) : descriptor(d) {}
    const CClassInfo& classInfo() const override {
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
    auto pending = std::make_unique<CClassInfo>(CName{"PublicationRuntime", "Publication Runtime"},
                                                &CBase::staticClassInfo());
    auto* alias = pending.get();
    // The compatibility profile is legal before publication.
    alias->addProfile({"original", "Original"}, {});
    const auto& cls = register_runtime_class(
        std::move(pending), [](const CClassInfo& d) { return std::make_unique<CBridge>(d); });
    CHECK(alias == &cls && cls.isPublished());
    const auto* profile = &cls.profile("original");
    const auto* property = &cls.property("value");
    const auto* method = &cls.method("get");
    if (mode != "profile")
        rejects_mutation([&] { alias->setFactory<CBase>(); });
    if (mode != "factory")
        rejects_mutation([&] { alias->addProfile({"late", "Late"}, {}); });
    rejects_mutation([&] { alias->markRecoveryOnly(); });
    rejects_mutation([&] { alias->setGeneratedBridges(nullptr, {}); });
    rejects_mutation([&] { alias->addMetadata("late", 1); });
    rejects_mutation([&] { alias->addPropertyMetadata("value", "late", 1); });
    rejects_mutation(
        [&] { alias->markRuntimeExtensible("get", RuntimeOverride::FALLBACK_ALLOWED); });
    rejects_mutation(
        [&] { alias->addProperty(CName{"newValue"}, &CBase::value, integer_type<int>()); });
    rejects_mutation(
        [&] { alias->addMethod(CName{"newMethod"}, &CBase::get, integer_type<int>()); });
    rejects_mutation([&] {
        alias->addManagedProperty(CName{"managedValue"}, &CBase::value, integer_type<int>(),
                                    [](CBase& b, const int& v) { b.value = v; });
    });
    CHECK(cls.profiles().size() == 1 && &cls.profile("original") == profile);
    CHECK(&cls.property("value") == property && &cls.method("get") == method);
    CHECK(!cls.recoveryOnly() && cls.constructible());
    auto instance = cls.create();
    CHECK(&instance->classInfo() == &cls && dynamic_cast<CBridge*>(instance.get()));
}

// A manually assembled native descriptor must not publish a mismatched
// instance merely because it was given a valid native default constructor.
static void check_native_factory() {
    static CClassInfo incorrect(CName{"IncorrectFactory", "Incorrect Factory"},
                                &CBase::staticClassInfo());
    incorrect.setFactory<CBase>();
    lo6rs::detail::register_class(incorrect);
    bool rejected = false;
    try {
        (void)incorrect.create();
    } catch (const std::logic_error&) {
        rejected = true;
    }
    CHECK(rejected);
    auto good = CBase::staticClassInfo().create();
    CHECK(good && &good->classInfo() == &CBase::staticClassInfo());
}

int main(int argc, char** argv) try {
    check_publication(argc > 1 ? argv[1] : "all");
    check_native_factory();
    std::cout << "class publication contract PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
