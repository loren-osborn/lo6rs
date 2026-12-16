#include <lo6rs/metadata_contract.hpp>
#include <lo6rs/unknown_definitions.hpp>
#include <lo6rs/reflection/generic_properties.hpp>
#include <array>
#include <cstdlib>
#include <iostream>
#include <type_traits>

using namespace lo6rs;
namespace {
void check(bool condition) {
    if (!condition)
        std::abort();
}
template <class T> void error(const CResult<T>& result, ErrorCode code) {
    check(result.encounteredError() && result.getError()->code() == code);
}
template <class T>
concept HasThrowingCreate = requires { T::create("name"); };
static_assert(HasThrowingCreate<CName> == bool(LO6RS_ENABLE_EXCEPTIONS));
void unknown_definitions() {
    error(CUnknownClass::tryCreate(nullptr), ErrorCode::INVALID_UNKNOWN_CLASS_DEFINITION);
    auto definition = memory::make_shared<CUnknownPropertySet>();
    definition->m_className = "Unresolved";
    definition->m_bUnresolvedClass = true;
    error(CUnknownClass::tryCreate(definition), ErrorCode::INVALID_UNKNOWN_CLASS_DEFINITION);
    // Only identity presence is validated by the factory. A real descriptor
    // and its lifetime are exercised by the full unknown-definition tests.
    definition->m_nativeClass = CClassReference(static_cast<ClassAccessor>(nullptr));
    error(CUnknownClass::tryCreate(definition), ErrorCode::INVALID_UNKNOWN_CLASS_DEFINITION);
    // Presence validation must not resolve the incomplete class identity.
    definition->m_nativeClass = CClassReference(+[]() -> const CClassInfo& { std::abort(); });
    definition->m_bUnresolvedClass = false;
    error(CUnknownClass::tryCreate(definition), ErrorCode::INVALID_UNKNOWN_CLASS_DEFINITION);
    definition->m_bUnresolvedClass = true;
    definition->m_className.clear();
    error(CUnknownClass::tryCreate(definition), ErrorCode::INVALID_UNKNOWN_CLASS_DEFINITION);
    definition->m_className = "Unresolved";
    auto result = CUnknownClass::tryCreate(definition, {memory::String("required")});
    check(result.hasValue() && result.value()->name() == "Unresolved" &&
          result.value()->m_pDefinitions == definition &&
          result.value()->m_missingRequiredMetadata.size() == 1);
    std::array<CSerializedMetadata, 2> values{{{"one", "abc", {}}, {"two", "x", {}}}};
    serialization::CSerializationLimits limits;
    auto budget = tryCheckMetadataCaptureBudget(values, limits, 10);
    check(budget.hasValue() && budget.value() == 0);
    auto rejected = tryCheckMetadataCaptureBudget(values, limits, 9);
    error(rejected, ErrorCode::METADATA_CAPTURE_LIMIT);
    check(rejected.context()->m_pInner->m_fieldName == "two");
    limits.m_maxString = 2;
    error(tryCheckMetadataCaptureBudget(values, limits, 10), ErrorCode::METADATA_CAPTURE_LIMIT);
    limits.m_maxString = 3;
    limits.m_maxCollection = 1;
    error(tryCheckMetadataCaptureBudget(values, limits, 10), ErrorCode::METADATA_CAPTURE_LIMIT);
#if LO6RS_ENABLE_EXCEPTIONS
    bool caught = false;
    try {
        (void)CUnknownClass::create(nullptr);
    } catch (const CSpecificException<CError>& e) {
        caught = e.error().code() == ErrorCode::INVALID_UNKNOWN_CLASS_DEFINITION;
    }
    check(caught);
    limits.m_maxCollection = 2;
    caught = false;
    try {
        (void)checkMetadataCaptureBudget(values, limits, 9);
    } catch (const CSpecificException<CError>& e) {
        caught = e.describe() == rejected.describeError();
    }
    check(caught);
#endif
}
// This probe never accesses class metadata: retained edits operate only on
// owned recovery data. The reflected integration suite covers real objects.
struct CEditProbe final : CObject {
    const CClassInfo& GetClassInfo() const override {
        std::abort();
    }
};
template <class T>
concept HasThrowingGenericEdit = requires(T& object) {
    object.editGenericProperty("key", serialization::CGenericValue{});
    object.replaceGenericProperty(serialization::CGenericProperty{});
};
static_assert(HasThrowingGenericEdit<CObject> == bool(LO6RS_ENABLE_EXCEPTIONS));
void retained_edits() {
    using namespace serialization;
    CEditProbe object;
    auto absent = object.tryEditGenericProperty("Missing", {});
    error(absent, ErrorCode::UNKNOWN_PROPERTY);
    check(absent.context()->m_fieldName == "Missing" && !object.genericData());
    auto data_ptr = std::make_unique<CGenericData>();
    CGenericValue old_value;
    old_value.m_spelling = "42";
    data_ptr->m_properties.emplace_back("Value", old_value);
    auto source = data_ptr->m_properties.front();
    object.replaceGenericData(std::move(data_ptr));
    CGenericValue next;
    next.m_spelling = "99";
    check(object.tryEditGenericProperty("Value", next).hasValue());
    check(object.genericProperties().front().m_value.render() == "99");
    check(object.tryReplaceGenericProperty(source).hasValue());
    check(object.genericProperties().front() == source);
    auto invalid = source;
    invalid.m_key = "Missing";
    error(object.tryReplaceGenericProperty(std::move(invalid)), ErrorCode::UNKNOWN_PROPERTY);
    check(object.genericProperties().front() == source);
    auto guarded = std::make_unique<CGenericData>(*object.genericData());
    guarded->m_pStreamProvenance = std::make_shared<COpaqueStreamProvenance>();
    object.replaceGenericData(std::move(guarded));
    const auto restricted = object.tryEditGenericProperty("Value", next);
    error(restricted, ErrorCode::OPAQUE_CONTEXT_RESTRICTED);
#if LO6RS_HAS_EXCEPTIONS
    bool legacy_caught = false;
    try {
        lo6rs::detail::legacy_edit_generic_property(object, "Value", next);
    } catch (const CLegacyException& exception) {
        legacy_caught = exception.code() == ErrorCode::OPAQUE_CONTEXT_RESTRICTED &&
                        exception.describe() == restricted.describeError();
    }
    check(legacy_caught);
#endif
    check(object.genericProperties().front() == source);
    auto overridden = std::make_unique<CGenericData>(*object.genericData());
    overridden->m_pStreamProvenance.reset();
    overridden->m_properties.front().m_pOverrideNative =
        reinterpret_cast<const CProperty*>(&object);
    object.replaceGenericData(std::move(overridden));
    const auto denied = object.tryEditGenericProperty("Value", next);
    error(denied, ErrorCode::NATIVE_OVERRIDE_REQUIRES_TYPED_EDIT);
    check(object.genericProperties().front().m_value.render() == "42");
#if LO6RS_ENABLE_EXCEPTIONS
    bool caught = false;
    try {
        object.editGenericProperty("Value", next);
    } catch (const CSpecificException<CError>& e) {
        caught = e.describe() == denied.describeError();
    }
    check(caught);
    object.replaceGenericProperty(source);
    object.editGenericProperty("Value", next);
    check(object.genericProperties().front().m_value.render() == "99");
#endif
}
} // namespace
int main() {
    unknown_definitions();
    retained_edits();
    auto name = CName::tryCreate("someValue");
    check(name.hasValue() && name.value().m_human == "Some Value");
    auto exact = CName::tryCreate("HTTP", "HTTP");
    check(exact.hasValue() && exact.value().m_human == "HTTP");
    error(CName::tryCreate(""), ErrorCode::INVALID_REFLECTION_NAME);
    error(CName::tryCreate("x", ""), ErrorCode::INVALID_REFLECTION_NAME);
    CName bad = name.value();
    bad.m_human.clear();
    error(bad.tryValidate(), ErrorCode::INVALID_REFLECTION_NAME);
    // The schema only checks the presence of a type descriptor, not its
    // behavior; use an opaque non-dereferenced alias to exercise this header
    // without completing CType or bootstrapping the registry.
    auto owner_ptr = std::make_shared<int>(0);
    const TypePtr type_ptr(owner_ptr, reinterpret_cast<const CType*>(owner_ptr.get()));
    const CMetadataDefinition cls{{"x"}, MetadataTarget::CLASS_DEFINITION, type_ptr, true};
    const CMetadataDefinition prop{{"x"}, MetadataTarget::PROPERTY, type_ptr, false};
    const auto schema = CMetadataSchema::tryCreate({cls, prop});
    check(schema.hasValue() && schema.value().definitions().size() == 2);
    check(schema.value().find("x", MetadataTarget::CLASS_DEFINITION)->m_bRequired);
    check(!schema.value().find("x", MetadataTarget::PROPERTY)->m_bRequired);
    check(!schema.value().find("unknown", MetadataTarget::PROPERTY));
    error(CMetadataSchema::tryCreate({cls, cls}), ErrorCode::DUPLICATE_METADATA_DEFINITION);
    error(CMetadataSchema::tryCreate({cls, {{"other", "X"}, MetadataTarget::BOTH, type_ptr}}),
          ErrorCode::DUPLICATE_METADATA_DEFINITION);
    error(CMetadataSchema::tryCreate({{{"missing"}, MetadataTarget::BOTH, {}}}),
          ErrorCode::INVALID_METADATA_DEFINITION);
    error(CMetadataSchema::tryCreate({{{"x"}, static_cast<MetadataTarget>(99), type_ptr}}),
          ErrorCode::INVALID_METADATA_DEFINITION);
    error(CMetadataSchema::tryCreate({{bad, MetadataTarget::BOTH, type_ptr}}),
          ErrorCode::INVALID_REFLECTION_NAME);
    MetadataValues values;
    check(tryAppendMetadata(values, "x", 42, "test").hasValue());
    error(tryAppendMetadata(values, "x", 99, "test"), ErrorCode::INVALID_METADATA_KEY);
    error(tryAppendMetadata(values, "", 99, "test"), ErrorCode::INVALID_METADATA_KEY);
    check(values.size() == 1);
    const auto found = tryRequireMetadataValue(values, "x");
    check(found.hasValue() && found.value() == &values.front());
    check(memory::any_cast<int>(found.value()->m_value) == 42);
    error(tryRequireMetadataValue(values, "missing"), ErrorCode::MISSING_METADATA_VALUE);
#if LO6RS_ENABLE_EXCEPTIONS
    check(CName::create("camelCase").m_human == "Camel Case");
    check(CMetadataSchema::create({cls}).definitions().size() == 1);
    appendMetadata(values, "new", 17, "test");
    check(memory::any_cast<int>(requireMetadataValue(values, "new").m_value) == 17);
    bool caught = false;
    try {
        (void)CMetadataSchema::create({cls, cls});
    } catch (const CException& e) {
        caught = e.error().code() == ErrorCode::DUPLICATE_METADATA_DEFINITION &&
                 e.error().context() && e.error().context()->m_operation == "metadata schema";
    }
    check(caught);
    caught = false;
    try {
        (void)CName::create("");
    } catch (const CException& e) {
        caught = e.error().code() == ErrorCode::INVALID_REFLECTION_NAME;
    }
    check(caught);
#endif
#if LO6RS_HAS_EXCEPTIONS
    bool legacy = false;
    try {
        CMetadataSchema duplicate{cls, cls};
    } catch (const std::invalid_argument&) {
        legacy = true;
    }
    check(legacy);
    legacy = false;
    try {
        (void)detail::take_fresh_success(CName::tryCreate("valid"));
        append_metadata(values, "x", 0, "test");
    } catch (const std::invalid_argument&) {
        legacy = true;
    }
    check(legacy);
#endif
    std::cout << "metadata result contracts PASS\n";
}
