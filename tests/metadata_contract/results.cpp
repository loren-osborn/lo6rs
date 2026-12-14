#include <lo6rs/metadata_contract.hpp>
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
template <class T> concept HasThrowingCreate = requires { T::create("name"); };
static_assert(HasThrowingCreate<CName> == bool(LO6RS_ENABLE_EXCEPTIONS));
} // namespace
int main() {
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
    try { (void)CMetadataSchema::create({cls, cls}); }
    catch (const CException& e) {
        caught = e.error().code() == ErrorCode::DUPLICATE_METADATA_DEFINITION &&
                 e.error().context() && e.error().context()->m_frame.m_operation == "metadata schema";
    }
    check(caught);
    caught = false;
    try { (void)CName::create(""); }
    catch (const CException& e) { caught = e.error().code() == ErrorCode::INVALID_REFLECTION_NAME; }
    check(caught);
#endif
#if LO6RS_HAS_EXCEPTIONS
    bool legacy = false;
    try { CMetadataSchema duplicate{cls, cls}; }
    catch (const std::invalid_argument&) { legacy = true; }
    check(legacy);
    legacy = false;
    try { (void)detail::take_fresh_success(CName::tryCreate("valid")); append_metadata(values, "x", 0, "test"); }
    catch (const std::invalid_argument&) { legacy = true; }
    check(legacy);
#endif
    std::cout << "metadata result contracts PASS\n";
}
