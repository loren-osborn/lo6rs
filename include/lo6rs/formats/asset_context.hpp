/** @file
 * @brief Long-lived, isolated compatibility policy and reconstruction evidence.
 */
#pragma once
#include <lo6rs/formats/opaque.hpp>
#include <lo6rs/reflection/class_reference.hpp>
#include <lo6rs/failure_reporting.hpp>
#include <lo6rs/formats/catalog_bindings.hpp>
#include <memory>
#include <vector>
#include <map>
#include <functional>

namespace lo6rs {
struct CCompatibilityProfile;
namespace serialization {
enum class CompatibilityMode { STRICT, TRANSLATED, PERMISSIVE };
struct CContext;
namespace detail {
class CAssetReadScope;
class CAssetClassBatch;
} // namespace detail
/// A reusable asset environment. Native descriptors are never mutated.
/// Reads stage their changes until the enclosing document succeeds. Single-threaded.
class CAssetContext {
    friend struct CContext;
    friend class detail::CAssetReadScope;
    friend class detail::CAssetClassBatch;
    struct CState {
        CompatibilityMode m_mode;
        memory::Map<CClassReference, std::shared_ptr<const CCompatibilityProfile>,
                    CClassReferenceLess>
            m_profiles;
        memory::Vector<std::shared_ptr<const CClassInfo>> m_classes;
        memory::Vector<std::shared_ptr<const CUnknownPropertySet>> m_observations;
        std::size_t m_observationCost = 0;
        detail::CCatalogBindings m_catalogs;
        using AlternateTypes = memory::Vector<std::shared_ptr<const CType>>;
        memory::Map<CClassReference, memory::Map<const CProperty*, AlternateTypes>,
                    CClassReferenceLess>
            m_overrideTypes;
    };
    CompatibilityMode m_ceiling;
    std::size_t m_maxObservations;
    std::shared_ptr<CState> m_pState;
    bool m_bReading = false;
    bool m_bFrozen = false;

    static bool validMode(CompatibilityMode mode, CompatibilityMode ceiling) noexcept {
        return mode >= CompatibilityMode::STRICT && mode <= ceiling &&
               ceiling <= CompatibilityMode::PERMISSIVE;
    }
    CResult<std::monostate> checkMutable(CCallStackDebugContext& context) const {
        if (m_bFrozen)
            LO6RS_FAIL(context, CError("frozen compatibility context cannot change definitions"));
        return std::monostate{};
    }
    CResult<std::monostate> checkIdle(CCallStackDebugContext& context) const {
        if (m_bReading)
            LO6RS_FAIL(context, CError("asset context has an active read"));
        return std::monostate{};
    }
    static CResult<std::monostate> transitionImpl(CState& state, CompatibilityMode ceiling,
                                                  CompatibilityMode mode,
                                                  CCallStackDebugContext& context) {
        if (mode < state.m_mode || mode > ceiling)
            LO6RS_FAIL(context, CError("unauthorized compatibility mode transition"));
        state.m_mode = mode;
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary adapters for the unmigrated profile/definition operations.
    /// @exceptionsonly
    void requireMutable() const {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(checkMutable(context));
    }
    /// @exceptionsonly
    void requireIdle() const {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(checkIdle(context));
    }
#endif
    class CValidatedMode {
        friend class CAssetContext;
        CompatibilityMode m_mode, m_ceiling;
        CValidatedMode(CompatibilityMode mode, CompatibilityMode ceiling) noexcept
            : m_mode(mode), m_ceiling(ceiling) {}
    };
    static CResult<std::shared_ptr<CAssetContext>> createImpl(CompatibilityMode mode,
                                                              CompatibilityMode ceiling,
                                                              std::size_t max_observations,
                                                              CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(context, {"create asset context"});
        if (!validMode(mode, ceiling))
            LO6RS_FAIL(context, CError("invalid compatibility mode or ceiling"));
        return memory::make_shared<CAssetContext>(CValidatedMode{mode, ceiling}, max_observations);
    }
    CResult<std::monostate> transitionToImpl(CompatibilityMode mode,
                                             CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(context, {"transition compatibility mode"});
        auto idle = checkIdle(context);
        if (idle.encounteredError())
            return idle;
        auto writable = checkMutable(context);
        if (writable.encounteredError())
            return writable;
        return transitionImpl(*m_pState, m_ceiling, mode, context);
    }
    template <class List>
    CResult<std::monostate> bindCatalogImpl(std::shared_ptr<List> list_ptr,
                                            CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(context, {"bind asset catalog"});
        auto idle = checkIdle(context);
        if (idle.encounteredError())
            return idle;
        auto writable = checkMutable(context);
        if (writable.encounteredError())
            return writable;
        return bindCatalogTo(*m_pState, std::move(list_ptr), context);
    }
    template <class List>
    static CResult<std::monostate> bindCatalogTo(CState& state, std::shared_ptr<List> list_ptr,
                                                 CCallStackDebugContext& context) {
        using Status = detail::CCatalogBindings::BindResult;
        switch (state.m_catalogs.tryBind(std::move(list_ptr))) {
        case Status::SUCCESS:
            return std::monostate{};
        case Status::NULL_CATALOG:
            LO6RS_FAIL(context, CError("null asset catalog"));
        case Status::DUPLICATE_TYPE:
            LO6RS_FAIL(context, CError("asset catalog type already bound"));
        }
        std::terminate();
    }
    CResult<std::shared_ptr<CAssetContext>> freezeImpl(CCallStackDebugContext& context) const {
        CCallStackDebugContext::CFrame frame(context, {"freeze asset context"});
        auto idle = checkIdle(context);
        if (idle.encounteredError())
            return CResult<std::shared_ptr<CAssetContext>>::propagateFailure(idle);
        auto frozen_ptr = memory::make_shared<CAssetContext>(
            CValidatedMode{CompatibilityMode::TRANSLATED, CompatibilityMode::TRANSLATED}, 4096);
        frozen_ptr->m_pState = memory::make_shared<CState>(*m_pState);
        frozen_ptr->m_pState->m_mode = CompatibilityMode::TRANSLATED;
        frozen_ptr->m_bFrozen = true;
        return frozen_ptr;
    }
    static CResult<std::monostate>
    selectProfileImpl(CState&, const CClassInfo&, CCompatibilityProfile, CCallStackDebugContext&);
    static CResult<std::monostate> selectProfileImpl(CState&, const CClassInfo&, std::string,
                                                     CCallStackDebugContext&);
    static CResult<const CClassInfo*>
    addClassImpl(CState&, std::unique_ptr<CClassInfo>,
                 std::function<std::unique_ptr<CObject>(const CClassInfo&)>,
                 CCallStackDebugContext&, bool);
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    static const CClassInfo& addClass(CState&, std::unique_ptr<CClassInfo>,
                                      std::function<std::unique_ptr<CObject>(const CClassInfo&)>);
#endif
    static bool visible(const CState&, const CClassInfo&);
    static void allowOverride(CState&, const CClassInfo&, std::string_view,
                              std::shared_ptr<const CType>);

public:
    // The private token is issued only after validation. Public for allocate_shared.
    CAssetContext(CValidatedMode modes, std::size_t max_observations)
        : m_ceiling(modes.m_ceiling), m_maxObservations(max_observations),
          m_pState(memory::make_shared<CState>(CState{modes.m_mode, {}, {}, {}, 0, {}, {}})) {}
    CAssetContext()
        : CAssetContext(CValidatedMode{CompatibilityMode::STRICT, CompatibilityMode::STRICT},
                        4096) {}
#if LO6RS_HAS_EXCEPTIONS
    // Transitional constructor for existing callers. Prefer tryCreate().
    /// @exceptionsonly
    explicit CAssetContext(CompatibilityMode mode) : CAssetContext(mode, mode) {}
    /// @exceptionsonly
    CAssetContext(CompatibilityMode mode, CompatibilityMode ceiling,
                  std::size_t max_observations = 4096)
        : CAssetContext(CValidatedMode{mode, ceiling}, max_observations) {
        if (!validMode(mode, ceiling))
            throw std::invalid_argument("invalid compatibility mode or ceiling");
    }
#endif
    [[nodiscard]] static CResult<std::shared_ptr<CAssetContext>>
    tryCreate(CompatibilityMode mode, CompatibilityMode ceiling,
              std::size_t max_observations = 4096) {
        CCallStackDebugContext context;
        return createImpl(mode, ceiling, max_observations, context);
    }
    [[nodiscard]] static CResult<std::shared_ptr<CAssetContext>> tryCreate(CompatibilityMode mode) {
        return tryCreate(mode, mode);
    }
#if LO6RS_ENABLE_EXCEPTIONS
    /// @throwingoptin
    static std::shared_ptr<CAssetContext> create(CompatibilityMode mode, CompatibilityMode ceiling,
                                                 std::size_t max_observations = 4096) {
        CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
        return lo6rs::detail::take_fresh_success(
            createImpl(mode, ceiling, max_observations, context));
    }
#endif
    CAssetContext(const CAssetContext&) = delete;
    CAssetContext& operator=(const CAssetContext&) = delete;
    CompatibilityMode mode() const noexcept {
        return m_pState->m_mode;
    }
    CompatibilityMode ceiling() const noexcept {
        return m_ceiling;
    }
    [[nodiscard]] CResult<std::monostate> tryTransitionTo(CompatibilityMode mode) {
        CCallStackDebugContext context;
        return transitionToImpl(mode, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Existing consumers still catch CLegacyException. Remove on call-chain migration.
    /// @exceptionsonly
    void transitionTo(CompatibilityMode mode) {
        (void)detail::legacy_result_value(tryTransitionTo(mode));
    }
    /// @exceptionsonly
    void select(const CClassInfo&, std::string);
    /// @exceptionsonly
    void select(const CClassInfo&, CCompatibilityProfile);
#endif
    /// Select an exclusive named or contextual profile. Changes are checked
    /// before publication and cannot bypass strict/frozen/active-read policy.
    CResult<std::monostate> selectImpl(const CClassInfo&, std::string, CCallStackDebugContext&);
    CResult<std::monostate> selectImpl(const CClassInfo&, CCompatibilityProfile,
                                       CCallStackDebugContext&);
    [[nodiscard]] CResult<std::monostate> trySelect(const CClassInfo&, std::string);
    [[nodiscard]] CResult<std::monostate> trySelect(const CClassInfo&, CCompatibilityProfile);
    /// Publish a runtime definition in this environment only. The descriptor
    /// and its parent remain alive while any constructed instance needs them.
    [[nodiscard]] CResult<const CClassInfo*>
        tryAddClass(std::unique_ptr<CClassInfo>,
                    std::function<std::unique_ptr<CObject>(const CClassInfo&)>);
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    const CClassInfo& addClass(std::unique_ptr<CClassInfo>,
                               std::function<std::unique_ptr<CObject>(const CClassInfo&)>);
#endif
    /// Bind a concrete, owned catalog (including its tag) to this environment.
    /// Bindings are fixed; a different source uses a different context.
    template <class List>
    [[nodiscard]] CResult<std::monostate> tryBindCatalog(std::shared_ptr<List> list_ptr) {
        CCallStackDebugContext context;
        return bindCatalogImpl(std::move(list_ptr), context);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <class List> void bindCatalog(std::shared_ptr<List> list_ptr) {
        (void)detail::legacy_result_value(tryBindCatalog(std::move(list_ptr)));
    }
#endif
    template <class List> std::shared_ptr<List> catalog() const {
        return m_pState->m_catalogs.find<List>();
    }
    /// Add a trusted, value-only alternate descriptor for one property of
    /// one class in this permissive environment. Order is significant.
    void allowPropertyOverride(const CClassInfo&, std::string_view, std::shared_ptr<const CType>);
    /// Create a non-learning compatibility snapshot. Definitions remain shared
    /// and immutable; future observations in this bubble do not change it.
    [[nodiscard]] CResult<std::shared_ptr<CAssetContext>> tryFreeze() const {
        CCallStackDebugContext context;
        return freezeImpl(context);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::shared_ptr<CAssetContext> freeze() const {
        return detail::legacy_result_value(tryFreeze());
    }
#endif
    bool frozen() const noexcept {
        return m_bFrozen;
    }
    const auto& classes() const noexcept {
        return m_pState->m_classes;
    }
    const auto& observations() const noexcept {
        return m_pState->m_observations;
    }
};
} // namespace serialization
} // namespace lo6rs
