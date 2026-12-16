/** @file
 * @brief Class publication, runtime factory ownership and root class identity.
 */
#pragma once
#include <lo6rs/reflection/class_info.hpp>
#include <cstdio>
#include <mutex>
#include <ranges>

namespace lo6rs {
namespace detail {
// Serialize native builders across classes, including recursive requests.
inline std::recursive_mutex& native_class_build_mutex() {
    static std::recursive_mutex mutex;
    return mutex;
}
struct CNativeClassBuildGuard {
    CNormalClassInfo*& m_pSlot;
    bool m_bComplete = false;
    ~CNativeClassBuildGuard() {
        if (!m_bComplete)
            m_pSlot = nullptr;
    }
};
// Fixed foundation descriptors have static storage; only their variable-sized
// contents use the allocation provider. Keep the provisional identity valid
// throughout recursive configuration and clear it before destroying a failed
// definition. This guard does not publish a class in the registry.
class CStaticClassBuild {
    std::optional<CNormalClassInfo>& m_storage;
    CNormalClassInfo*& m_pSlot;
    bool m_bComplete = false;

public:
    CStaticClassBuild(std::optional<CNormalClassInfo>& storage, CNormalClassInfo*& slot)
        : m_storage(storage), m_pSlot(slot) {
        assert(!storage && !slot);
    }
    CStaticClassBuild(const CStaticClassBuild&) = delete;
    CStaticClassBuild& operator=(const CStaticClassBuild&) = delete;
    ~CStaticClassBuild() {
        if (!m_bComplete) {
            m_pSlot = nullptr;
            m_storage.reset();
        }
    }
    CNormalClassInfo* construct(CName name, ClassAccessor parent, ClassAccessor accessor) {
        return &m_storage.emplace(&m_pSlot, std::move(name), parent, accessor);
    }
    void complete() noexcept {
        assert(m_storage && m_pSlot == &*m_storage && m_storage->isPublished());
        m_bComplete = true;
    }
};
inline memory::Vector<CClassReference>& registry_entries() {
    static memory::Vector<CClassReference> value;
    return value;
}
inline const auto& registry() {
    static const auto view =
        std::views::all(std::as_const(registry_entries())) |
        std::views::transform([](const CClassReference& entry) { return entry.get(); });
    return view;
}
inline CResult<std::monostate>
publish_class_impl(CClassInfo& info, const CMetadataSchema& (*schema)(), bool require_keys_bool,
                   CCallStackDebugContext& ctx, bool allow_legacy_bool) {
    CCallStackDebugContext::CFrame frame(
        ctx, {"publish class", {}, {}, std::string(info.name().m_programmatic)});
    auto check_names = [&]() -> CResult<bool> {
        for (auto class_ptr : registry()) {
            if (class_ptr == &info)
                return false; // already registered: idempotent native registration
            if (class_ptr->name().m_programmatic == info.name().m_programmatic ||
                class_ptr->name().m_human == info.name().m_human)
                LO6RS_FAIL(ctx, CError(ErrorCode::DUPLICATE_CLASS_NAME, "duplicate class name"));
        }
        if (info.isPublished())
            LO6RS_FAIL(ctx, CError(ErrorCode::CLASS_DEFINITION_PUBLISHED,
                                   "class definition already published"));
        return true;
    };
    auto names = check_names();
    if (names.encounteredError())
        return CResult<std::monostate>::propagateFailure(names);
    if (!names.value())
        return std::monostate{};
    auto staged = info.preparePublicationImpl(schema(), require_keys_bool, ctx, allow_legacy_bool);
    if (staged.encounteredError())
        return CResult<std::monostate>::propagateFailure(staged);
    // Application metadata descriptors may re-enter the registry during validation.
    const auto rechecked = check_names();
    if (rechecked.encounteredError())
        return CResult<std::monostate>::propagateFailure(rechecked);
    if (!rechecked.value())
        return std::monostate{};
    registry_entries().emplace_back(&info);
    info.publishMetadata(take_fresh_success(std::move(staged)));
    info.m_bPublished = true;
    return std::monostate{};
}
// Application definitions still require the application's vocabulary, including
// internal definitions with application-supplied optional metadata.
inline CResult<std::monostate> register_class_impl(CClassInfo& info, bool internal_bool,
                                                   CCallStackDebugContext& ctx,
                                                   bool allow_legacy_bool = false) {
    return publish_class_impl(info, &metadata_schema, !internal_bool, ctx, allow_legacy_bool);
}
// Library-owned fundamental definitions contain no application metadata.
// Do not invoke the application provider while constructing its own descriptors.
inline CResult<std::monostate> register_builtin_class_impl(CClassInfo& info,
                                                           CCallStackDebugContext& ctx) {
    return publish_class_impl(
        info,
        []() -> const CMetadataSchema& {
            static const CMetadataSchema empty;
            return empty;
        },
        false, ctx, false);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void register_builtin_class(CClassInfo& info) {
    CCallStackDebugContext ctx;
    auto result = register_builtin_class_impl(info, ctx);
    if (result.encounteredError())
        throw std::invalid_argument(result.describeError());
}
/// @exceptionsonly
inline void register_class(CClassInfo& info, bool internal_bool) {
    CCallStackDebugContext ctx;
    const auto result = register_class_impl(info, internal_bool, ctx, true);
    if (result.encounteredError())
        throw std::invalid_argument(result.describeError());
}
/// @exceptionsonly
inline void register_native_class(CClassInfo& info, bool internal_bool = false) {
    try {
        register_class(info, internal_bool);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "LO6RS class registration '%s': %s\n",
                     info.name().m_programmatic.c_str(), e.what());
        throw;
    }
}
#endif
} // namespace detail
namespace detail {
// Transfer ownership before publication and remove this exact owner on any
// failed validation, including reentrant registration of another class.
inline CResult<const CClassInfo*> register_runtime_class_impl(std::unique_ptr<CClassInfo> info_ptr,
                                                              RuntimeClassFactory factory,
                                                              CCallStackDebugContext& ctx,
                                                              bool allow_legacy_bool = false) {
    if (!info_ptr || !factory || info_ptr->inspectionOnly() || info_ptr->isPublished())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                               "runtime class requires an unpublished descriptor and factory"));
    const auto& registered = registry();
    if (!info_ptr->parent() || info_ptr->parent()->recoveryOnly() ||
        info_ptr->parent()->inspectionOnly() ||
        std::find(registered.begin(), registered.end(), info_ptr->parent()) == registered.end())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                               "runtime class requires a registered parent"));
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
    auto status = register_class_impl(*descriptor_ptr, false, ctx, allow_legacy_bool);
    if (status.encounteredError())
        return CResult<const CClassInfo*>::propagateFailure(status);
    (void)guard.release();
    return descriptor_ptr;
}
} // namespace detail
/// Transfer an unpublished runtime class to the permanent registry. The
/// supplied factory is retained, not called until an instance is requested.
[[nodiscard]] inline CResult<const CClassInfo*>
try_register_runtime_class(std::unique_ptr<CClassInfo> info_ptr, RuntimeClassFactory factory) {
    CCallStackDebugContext ctx;
    return detail::register_runtime_class_impl(std::move(info_ptr), std::move(factory), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline const CClassInfo& register_runtime_class(std::unique_ptr<CClassInfo> info_ptr,
                                                RuntimeClassFactory factory) {
    CCallStackDebugContext ctx;
    const auto result =
        detail::register_runtime_class_impl(std::move(info_ptr), std::move(factory), ctx, true);
    if (result.encounteredError())
        throw std::invalid_argument(result.describeError());
    return *result.value();
}
#endif

namespace detail {
inline std::unique_ptr<CObject> make_unknown(const CClassInfo& base);
}
inline const auto& class_registry() {
    return detail::registry();
}
inline const CClassInfo& CObject::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::optional<CNormalClassInfo> storage;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CStaticClassBuild guard{storage, info_ptr};
    auto class_ptr =
        guard.construct(CName{"lo6rs::CObject", "Object"}, nullptr, &CObject::GetStaticClassInfo);
    class_ptr->setNativeObjectType<CObject>();
    detail::register_builtin_class(*class_ptr);
    guard.complete();
    return *info_ptr;
}
} // namespace lo6rs
