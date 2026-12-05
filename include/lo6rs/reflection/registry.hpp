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
    for (auto pP : registry()) {
        if (pP == &info)
            return;
        if (pP->name().m_programmatic == info.name().m_programmatic ||
            pP->name().m_human == info.name().m_human)
            throw std::invalid_argument("duplicate class name");
    }
    // Even internal-only reflection requires an explicit provider. Internal
    // machinery has no application-defined metadata obligations.
    (void)metadata_schema();
    validate_metadata(info.m_metadata, MetadataTarget::CLASS_DEFINITION, info.name().m_programmatic,
                      !internal);
    info.validatePropertyMetadata(!internal);
    info.validateRuntimeDefinition();
    registry().push_back(&info);
    info.m_published = true;
}
inline void register_native_class(CClassInfo& info, bool internal = false) {
    try {
        register_class(info, internal);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "LO6RS class registration '%s': %s\n",
                     info.name().m_programmatic.c_str(), e.what());
        throw;
    }
}
} // namespace detail
/// Transfer ownership of a fully built descriptor to the permanent class registry.
/// Native bridge code is responsible for implementing its declared C++ base.
/// Registration is append-only and, like other registry operations, single-threaded.
inline const CClassInfo& register_runtime_class(std::unique_ptr<CClassInfo> pInfo,
                                                RuntimeClassFactory factory) {
    if (!pInfo || !factory)
        throw std::invalid_argument("runtime class requires a descriptor and factory");
    auto& registry = detail::registry();
    if (!pInfo->parent() || pInfo->parent()->recoveryOnly() ||
        std::find(registry.begin(), registry.end(), pInfo->parent()) == registry.end())
        throw std::invalid_argument("runtime class requires a registered parent");
    auto* pDescriptor = pInfo.get();
    pInfo->m_factory = [pDescriptor, factory = std::move(factory)] {
        return factory(*pDescriptor); // CClassInfo::create validates the result.
    };
    // Acquire ownership before publishing the non-owning registry pointer.
    // On duplicate names or allocation failure, leave the registry unchanged.
    static memory::Vector<std::unique_ptr<const CClassInfo>> owned;
    owned.push_back(std::move(pInfo));
    try {
        detail::register_class(*pDescriptor);
    } catch (...) {
        owned.pop_back();
        throw;
    }
    return *pDescriptor;
}

namespace detail {
inline std::unique_ptr<CObject> make_unknown(const CClassInfo& base);
}
inline const memory::Vector<const CClassInfo*>& class_registry() {
    return detail::registry();
}
inline const CClassInfo& CObject::staticClassInfo() {
    static const auto pInfo = [] {
        auto pP = std::make_unique<CClassInfo>(CName{"lo6rs::CObject", "Object"}, nullptr);
        detail::register_native_class(*pP, true);
        return pP;
    }();
    return *pInfo;
}
} // namespace lo6rs
