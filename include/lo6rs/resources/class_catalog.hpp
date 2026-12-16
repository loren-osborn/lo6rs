/** @file
 * @brief Permanent native class descriptor catalog.
 */
#pragma once
#include <lo6rs/resources/detail/operations.hpp>
#include <lo6rs/reflection/unknown_object.hpp>
#include <lo6rs/reflection/native_type.hpp>
#include <climits>

namespace lo6rs::resources {
// The descriptors are owned by their native singleton accessors, not by the
// catalog; the catalog shares their program-lifetime identity and never purges.
struct CClassListTag {
    using Dependencies = CDependencies<>;
    static constexpr auto SAME_LIST = SameList::CYCLIC;
};
class CClassResourceList final : public CResourceList {
    using Hash = memory::UnorderedMap<memory::String, std::int32_t, CStringHash, std::equal_to<>>;
    mutable Hash m_programmatic, m_human;
    mutable std::vector<std::int32_t> m_ordered;
    memory::Vector<std::uint32_t> m_counts;
    TypedType<CClassReference> m_pElement = value_type<CClassReference>();
    CResult<std::monostate> refreshImpl(CCallStackDebugContext& ctx) const {
        if (m_ordered.size() == size())
            return std::monostate{};
        if (size() > static_cast<std::size_t>(INT32_MAX))
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::RESOURCE_RETENTION_OVERFLOW, "class registry too large"));
        Hash p, h;
        std::vector<std::int32_t> order;
        order.reserve(size());
        for (std::size_t i = 0; i < size(); ++i) {
            auto id = static_cast<std::int32_t>(i);
            const auto& n = class_registry()[i]->name();
            p.emplace(n.m_programmatic, id);
            h.emplace(n.m_human, id);
            order.push_back(id);
        }
        m_programmatic.swap(p);
        m_human.swap(h);
        m_ordered.swap(order);
        return std::monostate{};
    }
    void refresh() const {
        CCallStackDebugContext ctx;
        (void)catalog_detail::legacy_retention_result(refreshImpl(ctx));
    }
    void check(std::int32_t i) const {
        if (!validId(i))
            throw std::out_of_range("invalid class index");
    }

public:
    using TagType = CClassListTag;
    using PayloadType = const CClassInfo;
    static constexpr bool RESULT_NATIVE_NAMES_AND_RETENTION = true;
    CClassResourceList() : CResourceList({"lo6rs.classes", "Classes"}) {}
    ilcpl::CTypeId tagType() const noexcept override {
        return ilcpl::type_id<TagType>();
    }
    bool permits(ilcpl::CTypeId t) const noexcept override {
        return t == ilcpl::type_id<TagType>();
    }
    std::size_t size() const noexcept override {
        return class_registry().size();
    }
    std::size_t extent() const noexcept override {
        return size();
    }
    bool validId(std::int32_t i) const noexcept override {
        return i >= 0 && static_cast<std::size_t>(i) < size();
    }
    CResult<const CName*> itemNameImpl(std::int32_t i, CCallStackDebugContext& ctx) const override {
        if (!validId(i))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid class index"));
        return &class_registry()[i]->name();
    }
    const CName& itemName(std::int32_t i) const override {
        CCallStackDebugContext ctx;
        return *catalog_detail::legacy_retention_result(itemNameImpl(i, ctx));
    }
    const void* itemAddress(std::int32_t i) const override {
        check(i);
        return &lo6rs::detail::registry_entries()[i];
    }
    const CType& elementType() const noexcept override {
        return *m_pElement;
    }
    CResult<std::int32_t> findIdImpl(std::string_view key, bool human_bool,
                                     CCallStackDebugContext& ctx) const override {
        const auto refreshed = refreshImpl(ctx);
        if (refreshed.encounteredError())
            return CResult<std::int32_t>::propagateFailure(refreshed);
        auto& h = human_bool ? m_human : m_programmatic;
        auto i = h.find(key);
        if (i == h.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "unknown class name"));
        return i->second;
    }
    std::int32_t findId(std::string_view key, bool human_bool = false) const override {
        CCallStackDebugContext ctx;
        return catalog_detail::legacy_retention_result(findIdImpl(key, human_bool, ctx));
    }
    const std::vector<std::int32_t>& orderedIds() const override {
        refresh();
        return m_ordered;
    }
    std::uint32_t count(std::int32_t i) const override {
        check(i);
        return static_cast<std::size_t>(i) < m_counts.size() ? m_counts[i] : 0;
    }
    bool resident(std::int32_t i) const override {
        check(i);
        return true;
    }
    bool supportsResultRetention() const noexcept override {
        return true;
    }
    CResult<std::monostate> retainImpl(std::int32_t i, CCallStackDebugContext& ctx) override {
        const auto dependency = catalog_detail::check_dependency_impl(*this, ctx);
        if (dependency.encounteredError())
            return dependency;
        if (!validId(i))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid class index"));
        const auto next = catalog_detail::increment_count_impl(count(i), ctx);
        if (next.encounteredError())
            return CResult<std::monostate>::propagateFailure(next);
        if (m_counts.size() < size())
            m_counts.resize(size());
        m_counts[i] = next.value();
        return std::monostate{};
    }
    CResult<std::monostate> releaseImpl(std::int32_t i, CCallStackDebugContext& ctx) override {
        if (!validId(i))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid class index"));
        const auto next = catalog_detail::decrement_count_impl(count(i), ctx);
        if (next.encounteredError())
            return CResult<std::monostate>::propagateFailure(next);
        m_counts[i] = next.value();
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
    const CClassInfo& get(std::int32_t i) const {
        catalog_detail::check_dependency(*this);
        check(i);
        return *class_registry()[i];
    }
    void preload(std::int32_t i) override {
        (void)get(i);
    }
    std::size_t purge() override {
        return 0;
    }
};
} // namespace lo6rs::resources
