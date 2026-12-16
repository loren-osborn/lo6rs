#include <lo6rs/lo6rs.hpp>
#include <cstdio>
#include <cstdlib>
#include <source_location>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
struct CBase : CObject {
    int m_value = 1;
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
struct CDerived : CBase {
    int m_other = 2;
    LO6RS_DECLARE_CLASS(CDerived, CBase);
};
LO6RS_BEGIN_CLASS_NAMED(CBase, "ProfileBase", "Profile Base")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_PROFILE("old", "Old", {{"value", "Old Value"}});
LO6RS_PROFILE("empty", "Empty", {});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CDerived, "ProfileDerived", "Profile Derived")
LO6RS_PROPERTY_NAMED(m_other, "other", "Other", integer_type<int>());
LO6RS_PROFILE("conflict", "Conflict", {{"other", "Old Value"}});
LO6RS_END_CLASS()
void check(bool condition, std::source_location location = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "check failed at %u\n", location.line());
        std::abort();
    }
}
void test_selection() {
    CCallStackDebugContext ctx;
    const auto& base = CBase::GetStaticClassInfo();
    const auto& derived = CDerived::GetStaticClassInfo();
    const auto inherited = derived.propertyImpl("value", ctx);
    check(inherited.hasValue() && inherited.value() == base.findProperty("value"));
    check(derived.propertyImpl("missing", ctx).encounteredError());
    check(base.profileImpl("missing", ctx).getError()->code() ==
          ErrorCode::UNKNOWN_COMPATIBILITY_PROFILE);
    CContext c;
    const auto initial = c.selectedProfileImpl(base, ctx);
    check(initial.hasValue() && initial.value() == nullptr);
    check(c.trySelect(base, "missing").encounteredError());
    check(c.trySelect(base, "old").hasValue());
    check(c.trySelect(base, "missing").encounteredError());
    const auto selected = c.selectedProfileImpl(base, ctx);
    check(selected.hasValue() && selected.value() == base.findProfile("old"));
    const auto fields = serialization::detail::fieldsImpl(derived, c, ctx);
    check(fields.hasValue() && fields.value().size() == 2);
    check(fields.value()[0].m_name == "Old Value" && fields.value()[1].m_name == "Other");
    check(c.trySelect(derived, "conflict").hasValue());
    check(serialization::detail::fieldsImpl(derived, c, ctx).getError()->code() ==
          ErrorCode::INVALID_COMPATIBILITY_PROFILE);
    check(c.trySelect(base, "empty").hasValue());
    const auto exclusive = serialization::detail::fieldsImpl(derived, c, ctx);
    check(exclusive.hasValue() && exclusive.value().size() == 1 &&
          exclusive.value()[0].m_name == "Old Value");
    CCompatibilityProfile invalid{
        CName{"invalid", "Invalid"}, {{"value", "A"}, {"value", "B"}}, {}};
    const auto duplicate = base.validateProfileImpl(invalid, ctx);
    check(duplicate.encounteredError() &&
          duplicate.getError()->code() == ErrorCode::INVALID_COMPATIBILITY_PROFILE);
    check(duplicate.describeError().find("validate compatibility profile") != std::string::npos);
    invalid.m_fields.pop_back();
    invalid.m_fields[0].m_customWrite = [](std::ostream&, const CObject&, const CFormat&,
                                           const CContext&) {};
    check(base.validateProfileImpl(invalid, ctx).encounteredError());
    CClassInfo pending(CName{"PendingProfile", "Pending Profile"}, &base);
    CCompatibilityProfile empty{CName{"empty", "Empty"}, {}, {}};
    check(pending.tryAddProfile(empty).hasValue());
    check(pending.tryAddProfile(empty).encounteredError());
    check(pending.tryAddProfile(invalid).encounteredError());
    check(pending.findProfile("invalid") == nullptr);
}
void test_asset() {
    CCallStackDebugContext ctx;
    const auto& base = CBase::GetStaticClassInfo();
    using Mode = CompatibilityMode;
    using Scope = serialization::detail::CAssetReadScope;
    CContext c;
    auto created = CAssetContext::tryCreate(Mode::STRICT, Mode::PERMISSIVE);
    check(created.hasValue());
    auto asset = created.value();
    c.knowledge().m_pAssetContext = asset;
    check(c.trySelect(base, "old").encounteredError());
    check(c.trySelectCompatibility(base, "old").encounteredError());
    {
        auto scope = Scope::tryBegin(c);
        check(scope.hasValue());
        const auto& active = scope.value()->options();
        check(active.tryTransitionCompatibility(Mode::TRANSLATED).hasValue());
        check(active.trySelectCompatibility(base, "old").hasValue());
        check(active.trySelectCompatibility(base, "old").hasValue());
        check(active.trySelectCompatibility(base, "empty").encounteredError());
        check(asset->trySelect(base, "old").encounteredError());
        const auto selected = active.selectedProfileImpl(base, ctx);
        check(selected.hasValue() && selected.value() != nullptr);
        const auto unpublished = c.selectedProfileImpl(base, ctx);
        check(unpublished.hasValue() && unpublished.value() == nullptr);
    }
    check(asset->mode() == Mode::STRICT);
    {
        auto scope = Scope::tryBegin(c);
        check(scope.hasValue());
        const auto& active = scope.value()->options();
        check(active.tryTransitionCompatibility(Mode::TRANSLATED).hasValue());
        check(active.trySelectCompatibility(base, "old").hasValue());
        scope.value()->commit();
    }
    const auto published = c.selectedProfileImpl(base, ctx);
    check(published.hasValue() && published.value() != nullptr);
    const auto frozen = asset->tryFreeze();
    check(frozen.hasValue());
    check(frozen.value()->trySelect(base, "old").encounteredError());
}
struct CLocalBridge : CBase {
    const CClassInfo& m_descriptor;
    explicit CLocalBridge(const CClassInfo& descriptor) : m_descriptor(descriptor) {}
    const CClassInfo& GetClassInfo() const override {
        return m_descriptor;
    }
};
void test_contextual_classes() {
    using Mode = CompatibilityMode;
    using Scope = serialization::detail::CAssetReadScope;
    const auto& base = CBase::GetStaticClassInfo();
    auto definition = [&](std::string_view name, const CClassInfo* parent = nullptr) {
        return std::make_unique<CClassInfo>(CName{name}, parent ? parent : &base);
    };
    auto factory = [](const CClassInfo& descriptor) {
        return std::make_unique<CLocalBridge>(descriptor);
    };
    const auto registry_count = class_registry().size();
    auto created = CAssetContext::tryCreate(Mode::STRICT, Mode::TRANSLATED);
    check(created.hasValue());
    auto asset = created.value();
    CContext c;
    c.knowledge().m_pAssetContext = asset;
    check(asset->tryAddClass(definition("StrictRejected"), factory).encounteredError());
    check(c.tryAddCompatibilityClass(definition("InactiveRejected"), factory).encounteredError());
    {
        auto scope = Scope::tryBegin(c);
        check(scope.hasValue());
        const auto& active = scope.value()->options();
        check(active.tryTransitionCompatibility(Mode::TRANSLATED).hasValue());
        auto pending = active.tryAddCompatibilityClass(definition("DiscardedClass"), factory);
        check(pending.hasValue() && active.contextualClasses().size() == 1 &&
              c.contextualClasses().empty());
        check(asset->tryAddClass(definition("BusyRejected"), factory).encounteredError());
    }
    check(c.contextualClasses().empty() && asset->mode() == Mode::STRICT);
    check(asset->tryTransitionTo(Mode::TRANSLATED).hasValue());
    const CClassInfo* child_ptr = nullptr;
    std::weak_ptr<const CClassInfo> parent_owner;
    {
        auto scope = Scope::tryBegin(c);
        check(scope.hasValue());
        const auto& active = scope.value()->options();
        auto parent = active.tryAddCompatibilityClass(definition("LocalParent"), factory);
        check(parent.hasValue());
        parent_owner = parent.value()->contextOwner();
        auto duplicate = active.tryAddCompatibilityClass(definition("LocalParent"), factory);
        check(duplicate.encounteredError() &&
              duplicate.getError()->code() == ErrorCode::DUPLICATE_CLASS_NAME);
        auto child =
            active.tryAddCompatibilityClass(definition("LocalChild", parent.value()), factory);
        check(child.hasValue());
        child_ptr = child.value();
        check(child_ptr->parent() == parent.value() && c.contextualClasses().empty());
        scope.value()->commit();
    }
    check(c.contextualClasses().size() == 2 && class_registry().size() == registry_count);
    auto instance = child_ptr->create();
    check(instance && &instance->GetClassInfo() == child_ptr && !parent_owner.expired());
    auto frozen = asset->tryFreeze();
    check(frozen.hasValue() &&
          frozen.value()->tryAddClass(definition("FrozenRejected"), factory).encounteredError());
    auto other = CAssetContext::tryCreate(Mode::TRANSLATED);
    check(other.hasValue());
    auto invisible = other.value()->tryAddClass(definition("InvisibleParent", child_ptr), factory);
    check(invisible.encounteredError());
    auto independent = other.value()->tryAddClass(definition("LocalParent"), factory);
    check(independent.hasValue() && independent.value() != child_ptr->parent());
}

} // namespace
int main() {
    test_selection();
    test_asset();
    test_contextual_classes();
}
