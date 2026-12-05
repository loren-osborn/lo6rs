/** @file
 * @brief Type-erased retaining resource catalog contract.
 */
#pragma once
#include <lo6rs/lists/base.hpp>
#include <lo6rs/resources/policies.hpp>
#include <typeindex>

namespace lo6rs::resources {
/// Retaining list contract. Identity, reference count, and payload residency are distinct.
class CResourceList : public CListBase {
public:
    explicit CResourceList(CName n) : CListBase(std::move(n)) {}
    virtual ~CResourceList() = default;
    CResourceList(const CResourceList&) = delete;
    CResourceList& operator=(const CResourceList&) = delete;
    virtual std::type_index tag_type() const noexcept = 0;
    virtual bool permits(std::type_index) const noexcept = 0;
    std::size_t size() const noexcept override = 0;
    virtual std::size_t extent() const noexcept = 0;
    bool valid_id(std::int32_t) const noexcept override = 0;
    const CName& item_name(std::int32_t) const override = 0;
    std::int32_t find_id(std::string_view, bool human = false) const override = 0;
    virtual const std::vector<std::int32_t>& ordered_ids() const = 0;
    std::vector<std::int32_t> ids() const override {
        return ordered_ids();
    }
    auto begin() const {
        return ordered_ids().begin();
    }
    auto end() const {
        return ordered_ids().end();
    }
    virtual std::uint32_t count(std::int32_t) const = 0;
    virtual bool resident(std::int32_t) const = 0;
    virtual void retain(std::int32_t) = 0;
    virtual void release(std::int32_t) = 0;
    virtual void preload(std::int32_t) = 0;
    virtual std::size_t purge() = 0;
};
} // namespace lo6rs::resources
