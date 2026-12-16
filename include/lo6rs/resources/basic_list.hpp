/** @file
 * @brief Static and dynamic resource identity, loading, retention and purge.
 */
#pragma once
#include <lo6rs/resources/borrow.hpp>
#include <lo6rs/resources/detail/operations.hpp>
#include <lo6rs/resources/detail/name_directory.hpp>
#include <lo6rs/resources/detail/cycle_collection.hpp>
#include <lo6rs/reflection/class_info.hpp>
#include <lo6rs/reflection/native_type.hpp>
#include <climits>

namespace lo6rs::resources {
/// Owns catalog payloads and preserves canonical names across deletion/reinstatement.
/// Visit must enumerate each actual, counted same-list reference in a payload
/// exactly once, without lookup, loading or mutation.
template <class T, class Tag, bool Dynamic, class Order = CAsciibetical, bool Permanent = false>
class CBasicResourceList final : public CResourceList {
public:
    using TagType = Tag;
    using PayloadType = T;
    using Loader = std::function<std::unique_ptr<T>()>;
    using Visit = std::function<void(std::int32_t)>;
    using Edges = std::function<void(const T&, const Visit&)>;
    static constexpr bool DYNAMIC = Dynamic, PERMANENT = Permanent;
    static constexpr bool RESULT_NATIVE_NAMES_AND_RETENTION = true;

private:
    struct CEntry {
        CName m_name;
        std::uint32_t m_count{};
        std::unique_ptr<T> m_pObject;
        Loader m_load;
        bool m_bLoading{}, m_bPurging{};
        std::int32_t m_previous = -1, m_next = -1;
        bool m_bQueued{};
    };
    memory::Vector<memory::UniquePtr<CEntry>> m_entries;
    catalog_detail::CNameDirectory m_names;
    TypedType<std::unique_ptr<T>> m_pElement = value_type<std::unique_ptr<T>>();
    Order m_comparator{};
    Edges m_edges;
    bool m_bSealed{}, m_bPurging{};
    static constexpr bool TRACK_CANDIDATES =
        !Permanent && same_list_policy<Tag> == SameList::PROHIBITED;
    std::int32_t m_candidateHead = -1;
    std::size_t m_candidates{};
    void unlinkCandidate(std::int32_t i) noexcept {
        if constexpr (!Permanent) {
            auto& e = slot(i);
            if (!e.m_bQueued)
                return;
            if (e.m_previous < 0)
                m_candidateHead = e.m_next;
            else
                slot(e.m_previous).m_next = e.m_next;
            if (e.m_next >= 0)
                slot(e.m_next).m_previous = e.m_previous;
            e.m_previous = e.m_next = -1;
            e.m_bQueued = false;
            --m_candidates;
        }
    }
    void updateCandidate(std::int32_t i) noexcept {
        if constexpr (!Permanent) {
            auto& e = slot(i);
            // Non-cyclic catalogs track zero-count residents; cyclic catalogs
            // track every resident, regardless of its incoming reference count.
            if (!e.m_pObject || (TRACK_CANDIDATES && e.m_count) || e.m_bPurging) {
                unlinkCandidate(i);
                return;
            }
            if (e.m_bQueued)
                return;
            e.m_next = m_candidateHead;
            e.m_previous = -1;
            e.m_bQueued = true;
            if (m_candidateHead >= 0)
                slot(m_candidateHead).m_previous = i;
            m_candidateHead = i;
            ++m_candidates;
        }
    }
    void validatePayloadDependencies(const T& payload) const
        requires std::derived_from<T, CObject>
    {
        visit_owned_resource_references(
            payload, [this](const CResourceList& list, std::int32_t index) {
                catalog_detail::check_dependency_between(*this, list);
                if (!list.validId(index) || !list.count(index))
                    throw std::logic_error("invalid retained resource dependency");
            });
    }
    T& loadResource(std::int32_t i) {
        catalog_detail::check_dependency(*this);
        auto& e = live(i);
        if (e.m_bPurging || m_bPurging)
            throw std::logic_error("dereference during purge");
        if (e.m_pObject)
            return *e.m_pObject;
        if (e.m_bLoading)
            throw std::logic_error("recursive resource dereference during construction");
        // A payload is published only after its loader returns successfully.
        // Nested completed loads are independent residents, not a transaction.
        struct CLoadingFlag {
            bool& m_bFlag;
            explicit CLoadingFlag(bool& f_bool) : m_bFlag(f_bool) {
                m_bFlag = true;
            }
            ~CLoadingFlag() {
                m_bFlag = false;
            }
        } flag(e.m_bLoading);
        catalog_detail::CLoadingScope scope(this);
        auto next = e.m_load();
        if (!next)
            throw std::runtime_error("resource loader returned null");
        if constexpr (std::derived_from<T, CObject>)
            validatePayloadDependencies(*next);
        e.m_pObject = std::move(next);
        updateCandidate(i);
        return *e.m_pObject;
    }
    CEntry& slot(std::int32_t i) const {
        if (i < 0 || static_cast<std::size_t>(i) >= m_entries.size())
            throw std::out_of_range("invalid resource index");
        return *m_entries[static_cast<std::size_t>(i)];
    }
    CEntry& live(std::int32_t i) const {
        auto& e = slot(i);
        if (e.m_count == DELETED_REFCOUNT)
            throw std::out_of_range("deleted resource index");
        return e;
    }
    bool before(std::int32_t a, std::int32_t b) const {
        auto& x = slot(a).m_name;
        auto& y = slot(b).m_name;
        if (m_comparator(x, y))
            return true;
        if (m_comparator(y, x))
            return false;
        return a < b;
    }
    void checkMutation() const {
        catalog_detail::check_mutation();
        if (m_bPurging)
            throw std::logic_error("resource catalog mutation during purge");
    }
    struct CPurgeScope {
        bool& m_bFlag;
        explicit CPurgeScope(bool& f_bool) : m_bFlag(f_bool) {
            if (f_bool)
                throw std::logic_error("recursive purge");
            f_bool = true;
        }
        ~CPurgeScope() {
            m_bFlag = false;
        }
    };
    void destroyGroup(const memory::Vector<std::int32_t>& doomed) {
        memory::Vector<std::unique_ptr<T>> objects;
        objects.reserve(doomed.size());
        for (auto i : doomed) {
            auto& e = live(i);
            unlinkCandidate(i);
            e.m_bPurging = true;
            objects.push_back(std::move(e.m_pObject));
        }
        // Detach the whole group before calling any destructors. Destructors
        // may release retained indices, but must not dereference purged peers.
        objects.clear();
        for (auto i : doomed)
            live(i).m_bPurging = false;
    }

public:
    explicit CBasicResourceList(CName n, Edges edges = {}, Order order = {},
                                ListRegistration registration = ListRegistration::GLOBAL)
        : CResourceList(std::move(n), registration), m_comparator(std::move(order)),
          m_edges(std::move(edges)) {
        if constexpr (same_list_policy<Tag> != SameList::PROHIBITED && !Permanent) {
            if (!m_edges) {
                if constexpr (std::derived_from<T, CObject>)
                    m_edges = [this](const T& obj, const Visit& visit) {
                        visit_owned_resource_references(
                            obj, [&](const CResourceList& list, std::int32_t index) {
                                if (&list == this)
                                    visit(index);
                            });
                    };
                else
                    throw std::invalid_argument("same-list dependencies require an edge visitor");
            }
        }
    }
    ~CBasicResourceList() override {
        // The application must destroy external index values before their catalog,
        // and catalogs in dependent-first order. Keep all entries alive while
        // destructors release references, including same-list cycles.
        for (auto& e : m_entries)
            e->m_bPurging = true;
        for (auto& e : m_entries)
            e->m_pObject.reset();
    }
    ilcpl::CTypeId tagType() const noexcept override {
        return ilcpl::type_id<Tag>();
    }
    bool permits(ilcpl::CTypeId t) const noexcept override {
        return t == ilcpl::type_id<Tag>()
                   ? same_list_policy<Tag> != SameList::PROHIBITED
                   : catalog_detail::permits_tag(t, typename Tag::Dependencies{});
    }
    void seal() {
        checkMutation();
        m_bSealed = true;
    }
    bool sealed() const noexcept {
        return m_bSealed;
    }
    std::size_t purgeCandidateCount() const noexcept
        requires(TRACK_CANDIDATES)
    {
        return m_candidates;
    }
    std::size_t residentCount() const noexcept
        requires(!Permanent && !TRACK_CANDIDATES)
    {
        return m_candidates;
    }
    std::size_t size() const noexcept override {
        return m_names.order().size();
    }
    std::size_t extent() const noexcept override {
        return m_entries.size();
    }
    bool validId(std::int32_t i) const noexcept override {
        return i >= 0 && static_cast<std::size_t>(i) < m_entries.size() &&
               m_entries[i]->m_count != DELETED_REFCOUNT;
    }
    bool deleted(std::int32_t i) const {
        return slot(i).m_count == DELETED_REFCOUNT;
    }
    CResult<const CName*> itemNameImpl(std::int32_t i, CCallStackDebugContext& ctx) const override {
        if (!validId(i))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid resource index"));
        return &m_entries[static_cast<std::size_t>(i)]->m_name;
    }
    const CName& itemName(std::int32_t i) const override {
        CCallStackDebugContext ctx;
        return *catalog_detail::legacy_retention_result(itemNameImpl(i, ctx));
    }
    CResult<std::int32_t> findIdImpl(std::string_view s, bool human_bool,
                                     CCallStackDebugContext& ctx) const override {
        const auto id = m_names.findImpl(s, human_bool, ctx);
        if (id.encounteredError())
            return id;
        if (!validId(id.value()))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "unknown resource name"));
        return id;
    }
    std::int32_t findId(std::string_view s, bool human_bool = false) const override {
        CCallStackDebugContext ctx;
        return catalog_detail::legacy_retention_result(findIdImpl(s, human_bool, ctx));
    }
    std::int32_t findCanonicalId(std::string_view name) const {
        return findId(name, true);
    }
    const std::vector<std::int32_t>& orderedIds() const noexcept override {
        return m_names.order();
    }
    const CType& elementType() const noexcept override {
        return *m_pElement;
    }
    const void* itemAddress(std::int32_t i) const override {
        auto& e = live(i);
        if (e.m_bLoading)
            throw std::logic_error("resource not published");
        return &e.m_pObject;
    }
    std::uint32_t count(std::int32_t i) const override {
        return slot(i).m_count;
    }
    bool resident(std::int32_t i) const override {
        auto& e = slot(i);
        return bool(e.m_pObject);
    }
    // Single-name registration does not apply Name's camel-case transformation.
    std::int32_t appendNamed(std::string_view name, Loader load) {
        return append(CName{name, name}, std::move(load));
    }
    /// Register a lazy loader, or restore a tombstone with the same canonical name.
    /// A failed registration leaves live names and reserved slots unchanged.
    std::int32_t append(CName n, Loader load) {
        n.validate();
        checkMutation();
        if (m_bSealed && !Dynamic)
            throw std::logic_error("sealed static resource list");
        if (!load)
            throw std::invalid_argument("empty loader");
        auto previous = m_names.canonicalSlot(n.m_human);
        if (m_names.containsAlias(n.m_programmatic) || (previous && validId(*previous)))
            throw std::invalid_argument("duplicate resource name");
        if (!previous && m_entries.size() >= static_cast<std::size_t>(INT32_MAX))
            throw std::overflow_error("resource index exhausted");
        const auto id = previous.value_or(static_cast<std::int32_t>(m_entries.size()));
        auto replacement =
            memory::make_unique<CEntry>(CEntry{std::move(n), 0, {}, std::move(load)});
        using Publication = catalog_detail::CNameDirectory::Publication;
        // Stage the slot for the ordering policy. A reinstated tombstone is
        // retained in replacement until the directory transaction completes.
        if (previous)
            m_entries[id].swap(replacement);
        else
            m_entries.push_back(std::move(replacement));
        try {
            m_names.publish(slot(id).m_name, id,
                            previous ? Publication::REINSTATE : Publication::NEW_IDENTITY,
                            [this](auto a, auto b) { return before(a, b); });
        } catch (...) {
            if (previous)
                m_entries[id].swap(replacement);
            else
                m_entries.pop_back();
            throw;
        }
        return id;
    }
    void erase(std::int32_t i)
        requires Dynamic
    {
        checkMutation();
        auto& e = live(i);
        if (e.m_count || e.m_bLoading)
            throw std::logic_error("resource still referenced or loading");
        if (e.m_pObject) {
            if constexpr (Permanent)
                throw std::logic_error("permanent resource cannot be removed");
            else {
                catalog_detail::CPurgingScope guard;
                destroyGroup({i});
            }
        }
        m_names.retire(e.m_name, i);
        e.m_load = {};
        e.m_count = DELETED_REFCOUNT;
    }
    bool supportsResultRetention() const noexcept override {
        return true;
    }
    CResult<std::monostate> retainImpl(std::int32_t i, CCallStackDebugContext& ctx) override {
        const auto dependency = catalog_detail::check_dependency_impl(*this, ctx);
        if (dependency.encounteredError())
            return dependency;
        if (!validId(i))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid resource index"));
        auto& e = *m_entries[static_cast<std::size_t>(i)];
        if (e.m_bPurging || m_bPurging)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RESOURCE_OPERATION, "retain during purge"));
        const auto next = catalog_detail::increment_count_impl(e.m_count, ctx);
        if (next.encounteredError())
            return CResult<std::monostate>::propagateFailure(next);
        e.m_count = next.value();
        updateCandidate(i);
        return std::monostate{};
    }
    CResult<std::monostate> releaseImpl(std::int32_t i, CCallStackDebugContext& ctx) override {
        if (!validId(i))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid resource index"));
        auto& e = *m_entries[static_cast<std::size_t>(i)];
        const auto next = catalog_detail::decrement_count_impl(e.m_count, ctx);
        if (next.encounteredError())
            return CResult<std::monostate>::propagateFailure(next);
        e.m_count = next.value();
        updateCandidate(i);
        return std::monostate{};
    }
    void retain(std::int32_t i) override {
        CCallStackDebugContext ctx;
        (void)catalog_detail::legacy_retention_result(retainImpl(i, ctx));
    }
    void release(std::int32_t i) override {
        CCallStackDebugContext ctx;
        (void)catalog_detail::legacy_retention_result(releaseImpl(i, ctx));
    }
    T& get(std::int32_t i) {
        return loadResource(i);
    }
    [[nodiscard]] CResourceBorrow<CBasicResourceList> borrow(std::int32_t i) {
        return CResourceBorrow<CBasicResourceList>(*this, i);
    }
    void preload(std::int32_t i) override {
        (void)get(i);
    }
    // Inspect reflected owned references without loading or altering the payload.
    // Useful after native edits made outside the loader's dependency scope.
    void validateDependencies(std::int32_t i) const
        requires std::derived_from<T, CObject>
    {
        auto& e = live(i);
        if (e.m_pObject)
            validatePayloadDependencies(*e.m_pObject);
    }
    /// Reclaim unreferenced residents, or unreachable resident cycles, without deleting IDs.
    std::size_t purge() override {
        if constexpr (Permanent)
            return 0;
        catalog_detail::CPurgingScope guard;
        CPurgeScope scope(m_bPurging);
        memory::Vector<std::int32_t> doomed;
        if constexpr (same_list_policy<Tag> == SameList::PROHIBITED) {
            doomed.reserve(m_candidates);
            for (auto i = m_candidateHead; i >= 0; i = slot(i).m_next)
                doomed.push_back(i);
        } else {
            memory::Vector<std::int32_t> residents;
            residents.reserve(m_candidates);
            for (auto i = m_candidateHead; i >= 0; i = slot(i).m_next)
                residents.push_back(i);
            doomed = catalog_detail::unreachable_residents(
                *this, residents,
                [this](auto i, const auto& visit) { m_edges(*live(i).m_pObject, visit); });
        }
        destroyGroup(doomed);
        return doomed.size();
    }
};
template <class T, class Tag, class Order = CAsciibetical, bool Permanent = false>
using StaticResourceList = CBasicResourceList<T, Tag, false, Order, Permanent>;
template <class T, class Tag, class Order = CAsciibetical, bool Permanent = false>
using DynamicResourceList = CBasicResourceList<T, Tag, true, Order, Permanent>;
} // namespace lo6rs::resources
