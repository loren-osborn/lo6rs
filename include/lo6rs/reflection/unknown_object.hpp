/** @file
 * @brief Built-in unknown object and explicit permissive factory requirements.
 */
#pragma once
#include <lo6rs/reflection/registry.hpp>

namespace lo6rs {
class CUnknownObject final : public CObject {
public:
    static const CClassInfo& staticClassInfo() {
        static const auto pInfo = [] {
            auto pP = std::make_unique<CClassInfo>(CName{"lo6rs::CUnknownObject", "Unknown Object"},
                                                  &CObject::staticClassInfo());
            pP->setFactory<CUnknownObject>();
            pP->markRecoveryOnly();
            detail::register_native_class(*pP, true);
            return pP;
        }();
        return *pInfo;
    }
    const CClassInfo& classInfo() const override {
        return staticClassInfo();
    }
};
inline std::unique_ptr<CObject> CObject::lo6rs_make_unknown() {
    return std::make_unique<CUnknownObject>();
}
namespace detail {
// The built-in placeholder is a native class too, not a lazily appearing
// exception to the startup-registration contract. Its accessor initializes CObject first.
[[maybe_unused]] inline const auto* const unknown_object_registration =
    &CUnknownObject::staticClassInfo();
// Strict reflection does not impose a recovery factory dependency. An explicit
// permissive base pack requires exceptional custom factories at link time.
template <class Base> void require_unknown_factory() {
    static_assert(std::derived_from<Base, CObject> && !std::is_final_v<Base>,
                  "unknown recovery target must be a non-final CObject class");
    if constexpr (!std::same_as<Base, CObject>) {
        static_assert(Base::lo6rs_bridge_contract != NativeBridgeContract::DISABLED,
                      "nonrecoverable native class cannot be a permissive target");
        const auto& descriptor = Base::staticClassInfo();
        if constexpr (Base::lo6rs_bridge_contract == NativeBridgeContract::CUSTOM) {
            const auto maker = &Base::lo6rs_make_custom_unknown;
            const auto& factories = unknown_factories();
            if (std::none_of(factories.begin(), factories.end(), [&](const auto& entry) {
                    return &entry.first() == &descriptor && entry.second == maker;
                }))
                throw serialization::CError("unregistered unknown-object factory: " +
                                           std::string(descriptor.name().m_programmatic));
        } else if (!descriptor.generatedUnknownFactory()) {
            throw serialization::CError("unregistered unknown-object factory: " +
                                       std::string(descriptor.name().m_programmatic));
        }
    }
}
inline std::unique_ptr<CObject> make_unknown(const CClassInfo& base) {
    if (&base == &CObject::staticClassInfo())
        return CObject::lo6rs_make_unknown();
    for (auto [accessor, factory] : unknown_factories())
        if (&accessor() == &base)
            return factory();
    if (auto factory = base.generatedUnknownFactory())
        return factory();
    throw serialization::CError("no compatible unknown-object factory: " +
                               std::string(base.name().m_programmatic));
}
} // namespace detail
} // namespace lo6rs
