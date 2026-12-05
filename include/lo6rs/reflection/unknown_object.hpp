/** @file
 * @brief Built-in unknown object and explicit permissive factory requirements.
 */
#pragma once
#include <lo6rs/reflection/registry.hpp>

namespace lo6rs {
class CUnknownObject final : public CObject {
public:
    static const CClassInfo& static_class_info() {
        static const auto info = [] {
            auto p = std::make_unique<CClassInfo>(Name{"lo6rs::CUnknownObject", "Unknown Object"},
                                                  &CObject::static_class_info());
            p->set_factory<CUnknownObject>();
            p->mark_recovery_only();
            detail::register_native_class(*p, true);
            return p;
        }();
        return *info;
    }
    const CClassInfo& class_info() const override {
        return static_class_info();
    }
};
inline std::unique_ptr<CObject> CObject::lo6rs_make_unknown() {
    return std::make_unique<CUnknownObject>();
}
namespace detail {
// The built-in placeholder is a native class too, not a lazily appearing
// exception to the startup-registration contract. Its accessor initializes CObject first.
[[maybe_unused]] inline const auto* const unknown_object_registration =
    &CUnknownObject::static_class_info();
// Strict reflection does not impose a recovery factory dependency. An explicit
// permissive base pack requires exceptional custom factories at link time.
template <class Base> void require_unknown_factory() {
    static_assert(std::derived_from<Base, CObject> && !std::is_final_v<Base>,
                  "unknown recovery target must be a non-final CObject class");
    if constexpr (!std::same_as<Base, CObject>) {
        static_assert(Base::lo6rs_bridge_contract != NativeBridgeContract::DISABLED,
                      "nonrecoverable native class cannot be a permissive target");
        const auto& descriptor = Base::static_class_info();
        if constexpr (Base::lo6rs_bridge_contract == NativeBridgeContract::CUSTOM) {
            const auto maker = &Base::lo6rs_make_custom_unknown;
            const auto& factories = unknown_factories();
            if (std::none_of(factories.begin(), factories.end(), [&](const auto& entry) {
                    return &entry.first() == &descriptor && entry.second == maker;
                }))
                throw serialization::Error("unregistered unknown-object factory: " +
                                           std::string(descriptor.name().programmatic));
        } else if (!descriptor.generated_unknown_factory()) {
            throw serialization::Error("unregistered unknown-object factory: " +
                                       std::string(descriptor.name().programmatic));
        }
    }
}
inline std::unique_ptr<CObject> make_unknown(const CClassInfo& base) {
    if (&base == &CObject::static_class_info())
        return CObject::lo6rs_make_unknown();
    for (auto [accessor, factory] : unknown_factories())
        if (&accessor() == &base)
            return factory();
    if (auto factory = base.generated_unknown_factory())
        return factory();
    throw serialization::Error("no compatible unknown-object factory: " +
                               std::string(base.name().programmatic));
}
} // namespace detail
} // namespace lo6rs
