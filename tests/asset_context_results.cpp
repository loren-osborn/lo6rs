#include <lo6rs/formats/context.hpp>
#include <lo6rs/reflection/object_base.hpp>
#include <cstdlib>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition) { if (!condition) std::abort(); }
}
struct CContextObject : CObject {
    const CClassInfo& classInfo() const override { std::abort(); }
};
void nesting() {
    CContext context;
    context.limits().m_maxDepth = 2;
    context.limits().m_maxBlobBytes = 10;
    context.formatState() = 42;
    auto field = context.atField({nullptr, nullptr, nullptr, "value", 0});
    auto child = field.trySequenceElement();
    check(child.hasValue() && child.value().field().m_sequenceDepth == 1);
    check(child.value().field().m_name == "value" && child.value().limits().m_maxDepth == 1);
    check(child.value().tryNested().encounteredError());
    check(child.value().trySequenceElement().encounteredError());
    check(child.value().tryNestedDocumentInheritingKnowledge().encounteredError());
    auto inherited = field.tryNestedDocumentInheritingKnowledge();
    check(inherited.hasValue() && !inherited.value().formatState().has_value());
    check(inherited.value().field().m_name.empty() && inherited.value().limits().m_maxDepth == 1);
    CSerializationOptions options;
    options.limits().m_maxBlobBytes = 99;
    auto isolated = context.tryNestedDocumentIsolated(options);
    check(isolated.hasValue() && isolated.value().limits().m_maxBlobBytes == 10);
    options.limits().m_maxDepth = 0;
    check(context.tryNestedDocumentIsolated(options).encounteredError());
    CContextObject object;
    check(context.tryClaimRecordObject(object).hasValue());
    check(context.tryClaimRecordObject(object, true).encounteredError());
    check(context.tryTransitionCompatibility(CompatibilityMode::TRANSLATED).encounteredError());
    CTextSyntax syntax;
    check(syntax.tryValidate().hasValue());
    syntax.m_assignment = 'x';
    check(syntax.tryValidate().encounteredError());
    syntax.m_assignment = ':';
    syntax.m_indentation = "x";
    check(syntax.tryValidate().encounteredError());
    syntax.m_indentation = "  ";
    check(syntax.tryValidate().hasValue());
}
int main() {
    nesting();
    using Mode = CompatibilityMode;
    CAssetContext strict;
    check(strict.tryTransitionTo(Mode::PERMISSIVE).encounteredError());
    check(strict.mode() == Mode::STRICT);
    check(CAssetContext::tryCreate(Mode::TRANSLATED, Mode::STRICT).encounteredError());
    check(CAssetContext::tryCreate(static_cast<Mode>(-1), Mode::STRICT).encounteredError());
    check(CAssetContext::tryCreate(Mode::STRICT, static_cast<Mode>(99)).encounteredError());
    auto created = CAssetContext::tryCreate(Mode::STRICT, Mode::PERMISSIVE);
    check(created.hasValue());
    auto asset_ptr = created.value();
    check(asset_ptr->tryTransitionTo(Mode::TRANSLATED).hasValue());
    check(asset_ptr->tryTransitionTo(Mode::STRICT).encounteredError());
    check(asset_ptr->mode() == Mode::TRANSLATED);
    auto frozen = asset_ptr->tryFreeze();
    check(frozen.hasValue() && frozen.value()->frozen());
    check(frozen.value()->tryTransitionTo(Mode::TRANSLATED).encounteredError());
    check(asset_ptr->tryTransitionTo(Mode::PERMISSIVE).hasValue());
    check(frozen.value()->mode() == Mode::TRANSLATED && !asset_ptr->frozen());
#if LO6RS_ENABLE_EXCEPTIONS
    bool caught = false;
    auto expected = CAssetContext::tryCreate(Mode::PERMISSIVE, Mode::STRICT);
    try { (void)CAssetContext::create(Mode::PERMISSIVE, Mode::STRICT); }
    catch (const CSpecificException<CError>& e) { caught = e.describe() == expected.describeError(); }
    check(caught);
#endif
}
