#include <lo6rs/serialization/read_policy.hpp>
#include <cstdlib>
#include <source_location>
#include <cstdio>

using namespace lo6rs;
using namespace lo6rs::serialization;
using lo6rs::serialization::detail::permissive_policy_impl;
using lo6rs::serialization::detail::strict_read_options_impl;
namespace {
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "check failed at %s:%u\n", loc.file_name(), loc.line());
        std::abort();
    }
}
} // namespace
int main() {
    CContext options;
    CCallStackDebugContext ctx;
    auto strict = strict_read_options_impl(options, ctx);
    check(strict.hasValue() && strict.value() == &options);
    auto rejects = [&](auto change) {
        auto candidate = options;
        change(candidate.policy());
        auto result = strict_read_options_impl(candidate, ctx);
        check(result.encounteredError() &&
              result.getError()->code() == ErrorCode::INVALID_COMPATIBILITY_PROFILE);
        check(result.context() && result.context()->m_operation == "strict reconstruction options");
    };
    rejects([](auto& policy) { policy.m_unknownClasses = UnknownClassPolicy::PRESERVE; });
    rejects([](auto& policy) { policy.m_unknownFields = UnknownFieldPolicy::PRESERVE; });
    rejects([](auto& policy) { policy.m_unknownFallback = UnknownFieldPolicy::PRESERVE; });
    rejects([](auto& policy) { policy.m_bPromoteUnknownProperties = true; });
    rejects([](auto& policy) { policy.m_bAllowBinaryKnownFieldMismatch = true; });
    rejects([](auto& policy) {
        policy.m_resolveInvalidBinaryBoolean = [](const CInvalidBoolean&) {
            return std::optional<bool>{true};
        };
    });
    auto permissive = permissive_policy_impl(options, ctx);
    check(permissive.hasValue() &&
          permissive.value().policy().m_unknownClasses == UnknownClassPolicy::PRESERVE);
    check(permissive.value().policy().m_unknownFields == UnknownFieldPolicy::PRESERVE);
    check(permissive.value().policy().m_bAllowBinaryKnownFieldMismatch);
    check(options.policy().m_unknownClasses == UnknownClassPolicy::REJECT &&
          !options.policy().m_bAllowBinaryKnownFieldMismatch);
    using Mode = CompatibilityMode;
    for (auto mode : {Mode::STRICT, Mode::TRANSLATED, Mode::PERMISSIVE}) {
        auto asset = CAssetContext::tryCreate(mode);
        check(asset.hasValue());
        options.knowledge().m_pAssetContext = asset.value();
        check(strict_read_options_impl(options, ctx).hasValue() == (mode == Mode::STRICT));
        auto selected = permissive_policy_impl(options, ctx);
        check(selected.hasValue() == (mode == Mode::PERMISSIVE));
        if (selected.hasValue())
            check(selected.value().knowledge().m_pAssetContext == asset.value() &&
                  selected.value().policy().m_unknownClasses == UnknownClassPolicy::REJECT);
    }
    auto transitional = CAssetContext::tryCreate(Mode::STRICT, Mode::PERMISSIVE);
    options.knowledge().m_pAssetContext = transitional.value();
    check(strict_read_options_impl(options, ctx).encounteredError());
    check(permissive_policy_impl(options, ctx).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)strict_read_options_impl(options, throwing);
    } catch (const CException& error) {
        caught = error.error().code() == ErrorCode::INVALID_COMPATIBILITY_PROFILE;
    }
    check(caught);
#endif
}
