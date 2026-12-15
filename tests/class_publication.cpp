#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

static_assert(!std::is_copy_constructible_v<CClassInfo> && !std::is_copy_assignable_v<CClassInfo>);
static_assert(!std::is_move_constructible_v<CClassInfo> && !std::is_move_assignable_v<CClassInfo>);

struct CBase : CObject {
    int m_value = 3;
    int get() const {
        return m_value;
    }
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBase, "Base", "Publication Base")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_METHOD(get, "Get", integer_type<int>());
LO6RS_END_CLASS()

struct CBridge : CBase {
    const CClassInfo& m_descriptor;
    explicit CBridge(const CClassInfo& d) : m_descriptor(d) {}
    const CClassInfo& GetClassInfo() const override {
        return m_descriptor;
    }
};

template <class Action> void rejects_mutation(Action action) {
    try {
        action();
    } catch (const std::logic_error& error) {
        LO6RS_TEST_CHECK(std::string_view(error.what()) == "class definition already published");
        return;
    }
    throw std::runtime_error("published descriptor accepted mutation");
}

static void check_publication(std::string_view mode) {
    auto pending_ptr = std::make_unique<CClassInfo>(
        CName{"PublicationRuntime", "Publication Runtime"}, &CBase::GetStaticClassInfo());
    auto* alias_ptr = pending_ptr.get();
    // The compatibility profile is legal before publication.
    alias_ptr->addProfile({"original", "Original"}, {});
    // Registration transfers the descriptor into the permanent registry. The
    // result is not a reference to the temporary ownership or factory argument.
    const auto* cls_ptr = &register_runtime_class(
        std::move(pending_ptr), [](const CClassInfo& d) { return std::make_unique<CBridge>(d); });
    const auto& cls = *cls_ptr;
    LO6RS_TEST_CHECK(alias_ptr == &cls && cls.isPublished());
    const auto* profile_ptr = &cls.profile("original");
    const auto* property_ptr = &cls.property("value");
    const auto* method_ptr = &cls.method("get");
    if (mode != "profile")
        rejects_mutation([&] { alias_ptr->setFactory<CBase>(); });
    if (mode != "factory")
        rejects_mutation([&] { alias_ptr->addProfile({"late", "Late"}, {}); });
    rejects_mutation([&] { alias_ptr->markRecoveryOnly(); });
    rejects_mutation([&] { alias_ptr->setGeneratedBridges(nullptr, {}); });
    rejects_mutation([&] { alias_ptr->addMetadata("late", 1); });
    rejects_mutation([&] { alias_ptr->addPropertyMetadata("value", "late", 1); });
    rejects_mutation(
        [&] { alias_ptr->markRuntimeExtensible("get", RuntimeOverride::FALLBACK_ALLOWED); });
    rejects_mutation(
        [&] { alias_ptr->addProperty(CName{"newValue"}, &CBase::m_value, integer_type<int>()); });
    rejects_mutation(
        [&] { alias_ptr->addMethod(CName{"newMethod"}, &CBase::get, integer_type<int>()); });
    rejects_mutation([&] {
        alias_ptr->addManagedProperty(CName{"managedValue"}, &CBase::m_value, integer_type<int>(),
                                      [](CBase& b, const int& v) { b.m_value = v; });
    });
    LO6RS_TEST_CHECK(cls.profiles().size() == 1 && &cls.profile("original") == profile_ptr);
    LO6RS_TEST_CHECK(&cls.property("value") == property_ptr && &cls.method("get") == method_ptr);
    LO6RS_TEST_CHECK(!cls.recoveryOnly() && cls.constructible());
    auto instance_ptr = cls.create();
    LO6RS_TEST_CHECK(&instance_ptr->GetClassInfo() == &cls &&
                     dynamic_cast<CBridge*>(instance_ptr.get()));
}

// A manually assembled native descriptor must not publish a mismatched
// instance merely because it was given a valid native default constructor.
static void check_native_factory() {
    static CClassInfo incorrect(CName{"IncorrectFactory", "Incorrect Factory"},
                                &CBase::GetStaticClassInfo());
    incorrect.setFactory<CBase>();
    lo6rs::detail::register_class(incorrect);
    bool rejected_bool = false;
    try {
        (void)incorrect.create();
    } catch (const std::logic_error&) {
        rejected_bool = true;
    }
    LO6RS_TEST_CHECK(rejected_bool);
    auto good_ptr = CBase::GetStaticClassInfo().create();
    LO6RS_TEST_CHECK(good_ptr && &good_ptr->GetClassInfo() == &CBase::GetStaticClassInfo());
}

int main(int argc, char** argv_ptr) try {
    check_publication(argc > 1 ? argv_ptr[1] : "all");
    check_native_factory();
    std::cout << "class publication contract PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
