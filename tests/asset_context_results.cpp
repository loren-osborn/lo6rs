#include <lo6rs/formats/asset_context.hpp>
#include <cstdlib>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition) { if (!condition) std::abort(); }
}
int main() {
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
