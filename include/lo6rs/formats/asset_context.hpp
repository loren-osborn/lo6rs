/** @file
 * @brief Long-lived, isolated compatibility policy and reconstruction evidence.
 */
#pragma once
#include <lo6rs/formats/opaque.hpp>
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
        memory::Map<const CClassInfo*, std::shared_ptr<const CCompatibilityProfile>> m_profiles;
        memory::Vector<std::shared_ptr<const CClassInfo>> m_classes;
        memory::Vector<std::shared_ptr<const CUnknownPropertySet>> m_observations;
        std::size_t m_observationCost = 0;
        detail::CCatalogBindings m_catalogs;
        using AlternateTypes = memory::Vector<std::shared_ptr<const CType>>;
        memory::Map<const CClassInfo*, memory::Map<const CProperty*, AlternateTypes>>
            m_overrideTypes;
    };
    CompatibilityMode m_ceiling;
    std::size_t m_maxObservations;
    std::shared_ptr<CState> m_pState;
    bool m_bReading = false;
    bool m_bFrozen = false;

    void requireMutable() const {
        if (m_bFrozen)
            throw CError("frozen compatibility context cannot change definitions");
    }
    static void transition(CState& state, CompatibilityMode ceiling, CompatibilityMode mode) {
        if (mode < state.m_mode || mode > ceiling)
            throw CError("unauthorized compatibility mode transition");
        state.m_mode = mode;
    }
    static void selectProfile(CState&, const CClassInfo&, CCompatibilityProfile);
    static void selectProfile(CState&, const CClassInfo&, std::string);
    static const CClassInfo& addClass(CState&, std::unique_ptr<CClassInfo>,
                                      std::function<std::unique_ptr<CObject>(const CClassInfo&)>);
    static bool visible(const CState&, const CClassInfo&);
    static void allowOverride(CState&, const CClassInfo&, std::string_view,
                              std::shared_ptr<const CType>);
    void requireIdle() const {
        if (m_bReading)
            throw CError("asset context has an active read");
    }

public:
    explicit CAssetContext(CompatibilityMode mode = CompatibilityMode::STRICT)
        : CAssetContext(mode, mode) {}
    CAssetContext(CompatibilityMode mode, CompatibilityMode ceiling,
                  std::size_t max_observations = 4096)
        : m_ceiling(ceiling), m_maxObservations(max_observations),
          m_pState(memory::make_shared<CState>(CState{mode, {}, {}, {}, 0, {}, {}})) {
        if (mode < CompatibilityMode::STRICT || mode > ceiling ||
            ceiling > CompatibilityMode::PERMISSIVE)
            throw std::invalid_argument("invalid compatibility mode or ceiling");
    }
    CAssetContext(const CAssetContext&) = delete;
    CAssetContext& operator=(const CAssetContext&) = delete;
    CompatibilityMode mode() const noexcept {
        return m_pState->m_mode;
    }
    CompatibilityMode ceiling() const noexcept {
        return m_ceiling;
    }
    void transitionTo(CompatibilityMode mode) {
        requireIdle();
        requireMutable();
        transition(*m_pState, m_ceiling, mode);
    }
    void select(const CClassInfo& cls, std::string profile) {
        requireIdle();
        requireMutable();
        selectProfile(*m_pState, cls, std::move(profile));
    }
    /// Install a context-specific bidirectional field/class migration without
    /// altering the compiled CClassInfo or its registered profiles.
    void select(const CClassInfo&, CCompatibilityProfile);
    /// Publish a runtime definition in this environment only. The descriptor
    /// and its parent remain alive while any constructed instance needs them.
    const CClassInfo& addClass(std::unique_ptr<CClassInfo>,
                               std::function<std::unique_ptr<CObject>(const CClassInfo&)>);
    /// Bind a concrete, owned catalog (including its tag) to this environment.
    /// Bindings are fixed; a different source uses a different context.
    template <class List> void bindCatalog(std::shared_ptr<List> list_ptr) {
        requireIdle();
        requireMutable();
        m_pState->m_catalogs.bind(std::move(list_ptr));
    }
    template <class List> std::shared_ptr<List> catalog() const {
        return m_pState->m_catalogs.find<List>();
    }
    /// Add a trusted, value-only alternate descriptor for one property of
    /// one class in this permissive environment. Order is significant.
    void allowPropertyOverride(const CClassInfo&, std::string_view, std::shared_ptr<const CType>);
    /// Create a non-learning compatibility snapshot. Definitions remain shared
    /// and immutable; future observations in this bubble do not change it.
    std::shared_ptr<CAssetContext> freeze() const {
        requireIdle();
        auto frozen_ptr = memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
        frozen_ptr->m_pState = memory::make_shared<CState>(*m_pState);
        frozen_ptr->m_pState->m_mode = CompatibilityMode::TRANSLATED;
        frozen_ptr->m_bFrozen = true;
        return frozen_ptr;
    }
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
