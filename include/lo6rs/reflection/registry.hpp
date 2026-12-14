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
inline void register_class(CClassInfo& info, bool internal_bool) {
    for (auto class_ptr : registry()) {
        if (class_ptr == &info)
            return;
        if (class_ptr->name().m_programmatic == info.name().m_programmatic ||
            class_ptr->name().m_human == info.name().m_human)
            throw std::invalid_argument("duplicate class name");
    }
    // Even internal-only reflection requires an explicit provider. Internal
    // machinery has no application-defined metadata obligations.
    (void)metadata_schema();
    validate_metadata(info.m_metadata, MetadataTarget::CLASS_DEFINITION, info.name().m_programmatic,
                      !internal_bool);
    info.validatePropertyMetadata(!internal_bool);
    info.validateRuntimeDefinition();
    registry().push_back(&info);
    info.m_bPublished = true;
}
inline void register_native_class(CClassInfo& info, bool internal_bool = false) {
#if LO6RS_HAS_EXCEPTIONS
    try {
        register_class(info, internal_bool);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "LO6RS class registration '%s': %s\n",
                     info.name().m_programmatic.c_str(), e.what());
        throw;
    }
#else
    register_class(info, internal_bool);
#endif
}
} // namespace detail
/// Transfer ownership of a fully built descriptor to the permanent class registry.
/// Native bridge code is responsible for implementing its declared C++ base.
/// Registration is append-only and, like other registry operations, single-threaded.
inline const CClassInfo& register_runtime_class(std::unique_ptr<CClassInfo> info_ptr,
                                                RuntimeClassFactory factory) {
    if (!info_ptr || !factory || info_ptr->inspectionOnly())
        throw std::invalid_argument("runtime class requires a descriptor and factory");
    auto& registry = detail::registry();
    if (!info_ptr->parent() || info_ptr->parent()->recoveryOnly() ||
        info_ptr->parent()->inspectionOnly() ||
        std::find(registry.begin(), registry.end(), info_ptr->parent()) == registry.end())
        throw std::invalid_argument("runtime class requires a registered parent");
    auto* descriptor_ptr = info_ptr.get();
    info_ptr->m_factory = [descriptor_ptr, factory = std::move(factory)] {
        return factory(*descriptor_ptr); // CClassInfo::create validates the result.
    };
    // Acquire ownership before publishing the non-owning registry pointer.
    // On duplicate names or allocation failure, leave the registry unchanged.
    static memory::Vector<std::unique_ptr<const CClassInfo>> owned;
    owned.push_back(std::move(info_ptr));
    // Validation may call application metadata descriptors and re-enter the
    // registry. Roll back this exact owner, not necessarily the last entry.
    // Erasing a unique_ptr needs no allocation and moves remaining owners
    // without moving the descriptors themselves.
    auto rollback = [](CClassInfo* ptr) noexcept {
        auto found = std::find_if(owned.begin(), owned.end(),
                                  [ptr](const auto& owner_ptr) { return owner_ptr.get() == ptr; });
        if (found == owned.end())
            std::terminate();
        owned.erase(found);
    };
    std::unique_ptr<CClassInfo, decltype(rollback)> guard(descriptor_ptr, rollback);
    detail::register_class(*descriptor_ptr);
    (void)guard.release();
    return *descriptor_ptr;
}

namespace detail {
inline std::unique_ptr<CObject> make_unknown(const CClassInfo& base);
}
inline const memory::Vector<const CClassInfo*>& class_registry() {
    return detail::registry();
}
inline const CClassInfo& CObject::getClassInfo() {
    static const auto info_ptr = [] {
        auto class_ptr = std::make_unique<CClassInfo>(CName{"lo6rs::CObject", "Object"}, nullptr);
        class_ptr->setNativeObjectType<CObject>();
        detail::register_native_class(*class_ptr, true);
        return class_ptr;
    }();
    return *info_ptr;
}
} // namespace lo6rs
