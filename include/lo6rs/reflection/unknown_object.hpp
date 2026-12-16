/** @file
 * @brief Built-in unknown object and explicit permissive factory requirements.
 */
#pragma once
#include <lo6rs/reflection/registry.hpp>

namespace lo6rs {
class CUnknownObject final : public CObject {
public:
    static const CClassInfo& GetStaticClassInfo() {
        std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
        static std::unique_ptr<CNormalClassInfo> owner_ptr;
        static CNormalClassInfo* info_ptr = nullptr;
        if (info_ptr)
            return *info_ptr;
        lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
        auto class_ptr = std::make_unique<CNormalClassInfo>(
            &info_ptr, CName{"lo6rs::CUnknownObject", "Unknown Object"},
            &CObject::GetStaticClassInfo, &CUnknownObject::GetStaticClassInfo);
        class_ptr->setFactory<CUnknownObject>();
        class_ptr->markRecoveryOnly();
        detail::register_native_class(*class_ptr, true);
        owner_ptr = std::move(class_ptr);
        guard.m_bComplete = true;
        return *info_ptr;
    }
    LO6RS_DECLARE_NATIVE_CAST(CUnknownObject, CObject);
    const CClassInfo& GetClassInfo() const override {
        return GetStaticClassInfo();
    }
};
inline std::unique_ptr<CObject> CObject::lo6rsMakeUnknown() {
    return std::make_unique<CUnknownObject>();
}
namespace detail {
// The built-in placeholder is a native class too, not a lazily appearing
// exception to the startup-registration contract. Its accessor initializes CObject first.
[[maybe_unused]] inline const bool UNKNOWN_OBJECT_REGISTRATION =
    ((void)CUnknownObject::GetStaticClassInfo(), true);
// Strict reflection does not impose a recovery factory dependency. An explicit
// permissive base pack requires exceptional custom factories at link time.
template <class Base>
CResult<std::monostate> require_unknown_factory_impl(CCallStackDebugContext& ctx) {
    static_assert(std::derived_from<Base, CObject> && !std::is_final_v<Base>,
                  "unknown recovery target must be a non-final CObject class");
    if constexpr (!std::same_as<Base, CObject>) {
        static_assert(Base::LO6RS_BRIDGE_CONTRACT != NativeBridgeContract::DISABLED,
                      "nonrecoverable native class cannot be a permissive target");
        const auto& descriptor = Base::GetStaticClassInfo();
        CCallStackDebugContext::CFrame frame(
            ctx,
            {"require unknown factory", {}, {}, std::string(descriptor.name().m_programmatic)});
        if constexpr (Base::LO6RS_BRIDGE_CONTRACT == NativeBridgeContract::CUSTOM) {
            const auto maker = &Base::lo6rsMakeCustomUnknown;
            const auto& factories = unknown_factories();
            if (std::none_of(factories.begin(), factories.end(), [&](const auto& entry) {
                    return &entry.first() == &descriptor && entry.second == maker;
                }))
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_FACTORY_RESULT,
                                       "unregistered unknown-object factory: " +
                                           std::string(descriptor.name().m_programmatic)));
        } else if (!descriptor.generatedUnknownFactory()) {
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_FACTORY_RESULT,
                                   "unregistered unknown-object factory: " +
                                       std::string(descriptor.name().m_programmatic)));
        }
    }
    return std::monostate{};
}
/// Resolve the registered recovery factory without requiring native exceptions.
[[nodiscard]] inline CResult<std::unique_ptr<CObject>>
make_unknown_impl(const CClassInfo& base, CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(
        ctx, {"construct unknown placeholder", {}, {}, std::string(base.name().m_programmatic)});
    if (&base == &CObject::GetStaticClassInfo())
        return CObject::lo6rsMakeUnknown();
    for (auto [accessor, factory] : unknown_factories())
        if (&accessor() == &base)
            return factory();
    if (auto factory_ptr = base.generatedUnknownFactory())
        return factory_ptr();
    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_FACTORY_RESULT,
                           "no compatible unknown-object factory: " +
                               std::string(base.name().m_programmatic)));
}
#if LO6RS_HAS_EXCEPTIONS
inline std::unique_ptr<CObject> make_unknown(const CClassInfo& base) {
    CCallStackDebugContext ctx;
    auto result = make_unknown_impl(base, ctx);
    if (result.encounteredError())
        throw serialization::CLegacyException(result.shareError(), result.shareContext());
    return take_fresh_success(std::move(result));
}
#endif
} // namespace detail
} // namespace lo6rs
