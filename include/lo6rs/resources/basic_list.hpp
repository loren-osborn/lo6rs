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
class BasicResourceList final : public CResourceList {
public:
    using tag = Tag;
    using payload_type = T;
    using Loader = std::function<std::unique_ptr<T>()>;
    using Visit = std::function<void(std::int32_t)>;
    using Edges = std::function<void(const T&, const Visit&)>;
    static constexpr bool dynamic = Dynamic, permanent = Permanent;

private:
    struct Entry {
        Name name;
        std::uint32_t count{};
        std::unique_ptr<T> object;
        Loader load;
        bool loading{}, purging{};
        std::int32_t previous = -1, next = -1;
        bool queued{};
    };
    memory::Vector<memory::UniquePtr<Entry>> entries_;
    catalog_detail::CNameDirectory names_;
    TypedType<std::unique_ptr<T>> element_ = value_type<std::unique_ptr<T>>();
    Order comparator_{};
    Edges edges_;
    bool sealed_{}, purging_{};
    static constexpr bool track_candidates =
        !Permanent && same_list_policy<Tag> == SameList::PROHIBITED;
    std::int32_t candidate_head_ = -1;
    std::size_t candidates_{};
    void unlink_candidate(std::int32_t i) noexcept {
        if constexpr (!Permanent) {
            auto& e = slot(i);
            if (!e.queued)
                return;
            if (e.previous < 0)
                candidate_head_ = e.next;
            else
                slot(e.previous).next = e.next;
            if (e.next >= 0)
                slot(e.next).previous = e.previous;
            e.previous = e.next = -1;
            e.queued = false;
            --candidates_;
        }
    }
    void update_candidate(std::int32_t i) noexcept {
        if constexpr (!Permanent) {
            auto& e = slot(i);
            // Non-cyclic catalogs track zero-count residents; cyclic catalogs
            // track every resident, regardless of its incoming reference count.
            if (!e.object || (track_candidates && e.count) || e.purging) {
                unlink_candidate(i);
                return;
            }
            if (e.queued)
                return;
            e.next = candidate_head_;
            e.previous = -1;
            e.queued = true;
            if (candidate_head_ >= 0)
                slot(candidate_head_).previous = i;
            candidate_head_ = i;
            ++candidates_;
        }
    }
    void validate_payload_dependencies(const T& payload) const
        requires std::derived_from<T, CObject>
    {
        visit_owned_resource_references(payload, [this](const CListBase& list, std::int32_t index) {
            auto* resource = dynamic_cast<const CResourceList*>(&list);
            if (!resource)
                throw std::logic_error("resource reference visitor reported a non-resource list");
            catalog_detail::check_dependency_between(*this, *resource);
            if (!resource->valid_id(index) || !resource->count(index))
                throw std::logic_error("invalid retained resource dependency");
        });
    }
    T& load_resource(std::int32_t i) {
        catalog_detail::check_dependency(*this);
        auto& e = live(i);
        if (e.purging || purging_)
            throw std::logic_error("dereference during purge");
        if (e.object)
            return *e.object;
        if (e.loading)
            throw std::logic_error("recursive resource dereference during construction");
        // A payload is published only after its loader returns successfully.
        // Nested completed loads are independent residents, not a transaction.
        struct CLoadingFlag {
            bool& flag;
            explicit CLoadingFlag(bool& f) : flag(f) {
                flag = true;
            }
            ~CLoadingFlag() {
                flag = false;
            }
        } flag(e.loading);
        catalog_detail::CLoadingScope scope(this);
        auto next = e.load();
        if (!next)
            throw std::runtime_error("resource loader returned null");
        if constexpr (std::derived_from<T, CObject>)
            validate_payload_dependencies(*next);
        e.object = std::move(next);
        update_candidate(i);
        return *e.object;
    }
    Entry& slot(std::int32_t i) const {
        if (i < 0 || static_cast<std::size_t>(i) >= entries_.size())
            throw std::out_of_range("invalid resource index");
        return *entries_[static_cast<std::size_t>(i)];
    }
    Entry& live(std::int32_t i) const {
        auto& e = slot(i);
        if (e.count == deleted_refcount)
            throw std::out_of_range("deleted resource index");
        return e;
    }
    bool before(std::int32_t a, std::int32_t b) const {
        auto& x = slot(a).name;
        auto& y = slot(b).name;
        if (comparator_(x, y))
            return true;
        if (comparator_(y, x))
            return false;
        return a < b;
    }
    void check_mutation() const {
        catalog_detail::check_mutation();
        if (purging_)
            throw std::logic_error("resource catalog mutation during purge");
    }
    struct CPurgeScope {
        bool& flag;
        explicit CPurgeScope(bool& f) : flag(f) {
            if (f)
                throw std::logic_error("recursive purge");
            f = true;
        }
        ~CPurgeScope() {
            flag = false;
        }
    };
    void destroy_group(const memory::Vector<std::int32_t>& doomed) {
        memory::Vector<std::unique_ptr<T>> objects;
        objects.reserve(doomed.size());
        for (auto i : doomed) {
            auto& e = live(i);
            unlink_candidate(i);
            e.purging = true;
            objects.push_back(std::move(e.object));
        }
        // Detach the whole group before calling any destructors. Destructors
        // may release retained indices, but must not dereference purged peers.
        objects.clear();
        for (auto i : doomed)
            live(i).purging = false;
    }

public:
    explicit BasicResourceList(Name n, Edges edges = {}, Order order = {})
        : CResourceList(std::move(n)), comparator_(std::move(order)), edges_(std::move(edges)) {
        if constexpr (same_list_policy<Tag> != SameList::PROHIBITED && !Permanent) {
            if (!edges_) {
                if constexpr (std::derived_from<T, CObject>)
                    edges_ = [this](const T& obj, const Visit& visit) {
                        visit_owned_resource_references(
                            obj, [&](const CListBase& list, std::int32_t index) {
                                if (&list == this)
                                    visit(index);
                            });
                    };
                else
                    throw std::invalid_argument("same-list dependencies require an edge visitor");
            }
        }
    }
    ~BasicResourceList() override {
        // The application must destroy external index values before their catalog,
        // and catalogs in dependent-first order. Keep all entries alive while
        // destructors release references, including same-list cycles.
        for (auto& e : entries_)
            e->purging = true;
        for (auto& e : entries_)
            e->object.reset();
    }
    std::type_index tag_type() const noexcept override {
        return typeid(Tag);
    }
    bool permits(std::type_index t) const noexcept override {
        return t == typeid(Tag) ? same_list_policy<Tag> != SameList::PROHIBITED
                                : catalog_detail::permits_tag(t, typename Tag::dependencies{});
    }
    void seal() {
        check_mutation();
        sealed_ = true;
    }
    bool sealed() const noexcept {
        return sealed_;
    }
    std::size_t purge_candidate_count() const noexcept
        requires(track_candidates)
    {
        return candidates_;
    }
    std::size_t resident_count() const noexcept
        requires(!Permanent && !track_candidates)
    {
        return candidates_;
    }
    std::size_t size() const noexcept override {
        return names_.order().size();
    }
    std::size_t extent() const noexcept override {
        return entries_.size();
    }
    bool valid_id(std::int32_t i) const noexcept override {
        return i >= 0 && static_cast<std::size_t>(i) < entries_.size() &&
               entries_[i]->count != deleted_refcount;
    }
    bool deleted(std::int32_t i) const {
        return slot(i).count == deleted_refcount;
    }
    const Name& item_name(std::int32_t i) const override {
        return live(i).name;
    }
    std::int32_t find_id(std::string_view s, bool human = false) const override {
        auto id = names_.find(s, human);
        if (!valid_id(id))
            throw std::out_of_range("unknown resource name");
        return id;
    }
    std::int32_t find_canonical_id(std::string_view name) const {
        return find_id(name, true);
    }
    const std::vector<std::int32_t>& ordered_ids() const noexcept override {
        return names_.order();
    }
    const CType& element_type() const noexcept override {
        return *element_;
    }
    const void* item_address(std::int32_t i) const override {
        auto& e = live(i);
        if (e.loading)
            throw std::logic_error("resource not published");
        return &e.object;
    }
    std::uint32_t count(std::int32_t i) const override {
        return slot(i).count;
    }
    bool resident(std::int32_t i) const override {
        auto& e = slot(i);
        return bool(e.object);
    }
    // Single-name registration does not apply Name's camel-case transformation.
    std::int32_t append_named(std::string_view name, Loader load) {
        return append(Name{name, name}, std::move(load));
    }
    /// Register a lazy loader, or restore a tombstone with the same canonical name.
    /// A failed registration leaves live names and reserved slots unchanged.
    std::int32_t append(Name n, Loader load) {
        n.validate();
        check_mutation();
        if (sealed_ && !Dynamic)
            throw std::logic_error("sealed static resource list");
        if (!load)
            throw std::invalid_argument("empty loader");
        auto previous = names_.canonical_slot(n.human);
        if (names_.contains_alias(n.programmatic) || (previous && valid_id(*previous)))
            throw std::invalid_argument("duplicate resource name");
        if (!previous && entries_.size() >= static_cast<std::size_t>(INT32_MAX))
            throw std::overflow_error("resource index exhausted");
        const auto id = previous.value_or(static_cast<std::int32_t>(entries_.size()));
        auto replacement = memory::make_unique<Entry>(Entry{std::move(n), 0, {}, std::move(load)});
        using Publication = catalog_detail::CNameDirectory::Publication;
        // Stage the slot for the ordering policy. A reinstated tombstone is
        // retained in replacement until the directory transaction completes.
        if (previous)
            entries_[id].swap(replacement);
        else
            entries_.push_back(std::move(replacement));
        try {
            names_.publish(slot(id).name, id,
                           previous ? Publication::reinstate : Publication::new_identity,
                           [this](auto a, auto b) { return before(a, b); });
        } catch (...) {
            if (previous)
                entries_[id].swap(replacement);
            else
                entries_.pop_back();
            throw;
        }
        return id;
    }
    void erase(std::int32_t i)
        requires Dynamic
    {
        check_mutation();
        auto& e = live(i);
        if (e.count || e.loading)
            throw std::logic_error("resource still referenced or loading");
        if (e.object) {
            if constexpr (Permanent)
                throw std::logic_error("permanent resource cannot be removed");
            else {
                catalog_detail::CPurgingScope guard;
                destroy_group({i});
            }
        }
        names_.retire(e.name, i);
        e.load = {};
        e.count = deleted_refcount;
    }
    void retain(std::int32_t i) override {
        catalog_detail::check_dependency(*this);
        auto& e = live(i);
        if (e.purging || purging_)
            throw std::logic_error("retain during purge");
        e.count = catalog_detail::increment_count(e.count);
        update_candidate(i);
    }
    void release(std::int32_t i) override {
        auto& e = live(i);
        e.count = catalog_detail::decrement_count(e.count);
        update_candidate(i);
    }
    T& get(std::int32_t i) {
        return load_resource(i);
    }
    [[nodiscard]] CResourceBorrow<BasicResourceList> borrow(std::int32_t i) {
        return CResourceBorrow<BasicResourceList>(*this, i);
    }
    void preload(std::int32_t i) override {
        (void)get(i);
    }
    // Inspect reflected owned references without loading or altering the payload.
    // Useful after native edits made outside the loader's dependency scope.
    void validate_dependencies(std::int32_t i) const
        requires std::derived_from<T, CObject>
    {
        auto& e = live(i);
        if (e.object)
            validate_payload_dependencies(*e.object);
    }
    /// Reclaim unreferenced residents, or unreachable resident cycles, without deleting IDs.
    std::size_t purge() override {
        if constexpr (Permanent)
            return 0;
        catalog_detail::CPurgingScope guard;
        CPurgeScope scope(purging_);
        memory::Vector<std::int32_t> doomed;
        if constexpr (same_list_policy<Tag> == SameList::PROHIBITED) {
            doomed.reserve(candidates_);
            for (auto i = candidate_head_; i >= 0; i = slot(i).next)
                doomed.push_back(i);
        } else {
            memory::Vector<std::int32_t> residents;
            residents.reserve(candidates_);
            for (auto i = candidate_head_; i >= 0; i = slot(i).next)
                residents.push_back(i);
            doomed = catalog_detail::unreachable_residents(
                *this, residents,
                [this](auto i, const auto& visit) { edges_(*live(i).object, visit); });
        }
        destroy_group(doomed);
        return doomed.size();
    }
};
template <class T, class Tag, class Order = CAsciibetical, bool Permanent = false>
using StaticResourceList = BasicResourceList<T, Tag, false, Order, Permanent>;
template <class T, class Tag, class Order = CAsciibetical, bool Permanent = false>
using DynamicResourceList = BasicResourceList<T, Tag, true, Order, Permanent>;
} // namespace lo6rs::resources
