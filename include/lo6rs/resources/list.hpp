/** @file
 * @brief Type-erased retaining resource catalog contract.
 */
#pragma once
#include <lo6rs/lists/base.hpp>
#include <lo6rs/resources/policies.hpp>
#include <ilcpl/type_identity.hpp>

namespace lo6rs::resources {
/// Retaining list contract. Identity, reference count, and payload residency are distinct.
class CResourceList : public CListBase {
public:
    explicit CResourceList(CName n, ListRegistration registration = ListRegistration::GLOBAL)
        : CListBase(std::move(n), registration) {}
    virtual ~CResourceList() = default;
    std::optional<CRetentionInfo> retentionInfo(std::int32_t index) const final {
        return CRetentionInfo{count(index), resident(index)};
    }
    CResourceList(const CResourceList&) = delete;
    CResourceList& operator=(const CResourceList&) = delete;
    virtual ilcpl::CTypeId tagType() const noexcept = 0;
    virtual bool permits(ilcpl::CTypeId) const noexcept = 0;
    std::size_t size() const noexcept override = 0;
    virtual std::size_t extent() const noexcept = 0;
    bool validId(std::int32_t) const noexcept override = 0;
    const CName& itemName(std::int32_t) const override = 0;
    std::int32_t findId(std::string_view, bool human_bool = false) const override = 0;
    virtual const std::vector<std::int32_t>& orderedIds() const = 0;
    std::vector<std::int32_t> ids() const override {
        return orderedIds();
    }
    auto begin() const {
        return orderedIds().begin();
    }
    auto end() const {
        return orderedIds().end();
    }
    virtual std::uint32_t count(std::int32_t) const = 0;
    virtual bool resident(std::int32_t) const = 0;
    virtual bool supportsResultRetention() const noexcept {
        return false;
    }
    virtual CResult<std::monostate> retainImpl(std::int32_t, CCallStackDebugContext& ctx) {
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "resource retention not migrated"));
    }
    virtual CResult<std::monostate> releaseImpl(std::int32_t, CCallStackDebugContext& ctx) {
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "resource release not migrated"));
    }
    virtual void retain(std::int32_t) = 0;
    virtual void release(std::int32_t) = 0;
    virtual void preload(std::int32_t) = 0;
    virtual std::size_t purge() = 0;
};
} // namespace lo6rs::resources
