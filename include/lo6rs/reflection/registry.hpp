/** @file
 * @brief Class publication, runtime factory ownership and root class identity.
 */
#pragma once
#include <lo6rs/reflection/class_info.hpp>
#include <cstdio>

namespace lo6rs {
namespace detail {
inline memory::Vector<const CClassInfo*>& registry() {
    static memory::Vector<const CClassInfo*> value;
    return value;
}
inline void register_class(CClassInfo& info, bool internal) {
    for (auto p : registry()) {
        if (p == &info)
            return;
        if (p->name().programmatic == info.name().programmatic ||
            p->name().human == info.name().human)
            throw std::invalid_argument("duplicate class name");
    }
    // Even internal-only reflection requires an explicit provider. Internal
    // machinery has no application-defined metadata obligations.
    (void)metadata_schema();
    validate_metadata(info.metadata_, MetadataTarget::class_definition, info.name().programmatic,
                      !internal);
    info.validate_property_metadata(!internal);
    info.validate_runtime_definition();
    registry().push_back(&info);
    info.metadata_sealed_ = true;
}
inline void register_native_class(CClassInfo& info, bool internal = false) {
    try {
        register_class(info, internal);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "LO6RS class registration '%s': %s\n",
                     info.name().programmatic.c_str(), e.what());
        throw;
    }
}
} // namespace detail
// Transfer ownership of a fully built descriptor to the permanent class registry.
// Native bridge code is responsible for implementing its declared C++ base.
// Registration is append-only and, like other registry operations, single-threaded.
inline const CClassInfo& register_runtime_class(std::unique_ptr<CClassInfo> info,
                                                RuntimeClassFactory factory) {
    if (!info || !factory)
        throw std::invalid_argument("runtime class requires a descriptor and factory");
    auto& registry = detail::registry();
    if (!info->parent() || info->parent()->recovery_only() ||
        std::find(registry.begin(), registry.end(), info->parent()) == registry.end())
        throw std::invalid_argument("runtime class requires a registered parent");
    auto* descriptor = info.get();
    info->factory_ = [descriptor, factory = std::move(factory)] {
        auto object = factory(*descriptor);
        if (!object || &object->class_info() != descriptor)
            throw std::logic_error("runtime factory returned an incompatible object");
        descriptor->validate_runtime_instance(*object);
        return object;
    };
    // Acquire ownership before publishing the non-owning registry pointer.
    // On duplicate names or allocation failure, leave the registry unchanged.
    static memory::Vector<std::unique_ptr<const CClassInfo>> owned;
    owned.push_back(std::move(info));
    try {
        detail::register_class(*descriptor);
    } catch (...) {
        owned.pop_back();
        throw;
    }
    return *descriptor;
}

namespace detail {
inline std::unique_ptr<CObject> make_unknown(const CClassInfo& base);
}
inline const memory::Vector<const CClassInfo*>& class_registry() {
    return detail::registry();
}
inline const CClassInfo& CObject::static_class_info() {
    static const auto info = [] {
        auto p = std::make_unique<CClassInfo>(Name{"lo6rs::CObject", "Object"}, nullptr);
        detail::register_native_class(*p, true);
        return p;
    }();
    return *info;
}
} // namespace lo6rs
