/** @file
 * @brief Native object identity, lifetime, and retained dynamic/opaque state.
 */
#pragma once
#include <lo6rs/reflection/dynamic_properties.hpp>
#include <lo6rs/formats/opaque.hpp>

namespace lo6rs {
/** Native object base. Copy construction establishes a distinct identity;
 * assignment preserves the destination identity and shared ownership block.
 */
class CObject : public std::enable_shared_from_this<CObject>, public memory::Allocated {
    friend class CObjectView;
    friend class serialization::detail::CUnknownPopulationBuilder;
    mutable std::shared_ptr<int> life_;
    std::unique_ptr<serialization::CGenericData> generic_;
    std::unique_ptr<CDynamicPropertyBag> dynamic_;
    std::weak_ptr<int> lifetime() const {
        if (!life_)
            life_ = memory::make_shared<int>(0);
        return life_;
    }

public:
    CObject() = default;
    CObject(const CObject& other)
        : std::enable_shared_from_this<CObject>(),
          generic_(other.generic_ ? std::make_unique<serialization::CGenericData>(*other.generic_)
                                  : nullptr),
          dynamic_(other.copy_dynamic_data()) {}
    CObject(CObject&& other) noexcept
        : generic_(std::move(other.generic_)), dynamic_(std::move(other.dynamic_)) {}
    CObject& operator=(const CObject& other) {
        if (this != &other) {
            auto next_generic = other.generic_
                                    ? std::make_unique<serialization::CGenericData>(*other.generic_)
                                    : nullptr;
            auto next_dynamic = other.copy_dynamic_data();
            generic_ = std::move(next_generic);
            dynamic_ = std::move(next_dynamic);
        }
        return *this;
    }
    CObject& operator=(CObject&& other) noexcept {
        if (this != &other) {
            generic_ = std::move(other.generic_);
            dynamic_ = std::move(other.dynamic_);
        }
        return *this;
    }
    std::span<const CDynamicProperty> dynamic_properties() const noexcept {
        return dynamic_ ? std::span<const CDynamicProperty>(dynamic_->entries())
                        : std::span<const CDynamicProperty>{};
    }
    const CDynamicProperty& dynamic_property(std::string_view key) const {
        if (!dynamic_)
            throw std::out_of_range("unknown dynamic property");
        return dynamic_->at(key);
    }
    CDynamicPropertyBag dynamic_snapshot() const {
        return dynamic_ ? *dynamic_ : CDynamicPropertyBag{};
    }
    std::unique_ptr<CDynamicPropertyBag> copy_dynamic_data() const {
        return dynamic_ ? std::make_unique<CDynamicPropertyBag>(*dynamic_) : nullptr;
    }
    // Trusted transaction rollback, analogous to replace_generic_data.
    void replace_dynamic_data(std::unique_ptr<CDynamicPropertyBag> data) noexcept {
        dynamic_ = std::move(data);
    }
    void set_dynamic_properties(CDynamicPropertyBag next);
    void add_dynamic_property(std::string_view key, std::string_view tag,
                              const memory::any& value) {
        auto next = dynamic_snapshot();
        next.add(key, tag, value);
        set_dynamic_properties(std::move(next));
    }
    void set_dynamic_property(std::string_view key, const memory::any& value) {
        auto next = dynamic_snapshot();
        next.set(key, value);
        set_dynamic_properties(std::move(next));
    }
    void erase_dynamic_property(std::string_view key) {
        auto next = dynamic_snapshot();
        next.erase(key);
        set_dynamic_properties(std::move(next));
    }
    void rename_dynamic_property(std::string_view key, std::string_view replacement) {
        auto next = dynamic_snapshot();
        next.rename(key, replacement);
        set_dynamic_properties(std::move(next));
    }
    const serialization::CGenericData* generic_data() const noexcept {
        return generic_.get();
    }
    const memory::Vector<serialization::CGenericProperty>& generic_properties() const noexcept {
        static const memory::Vector<serialization::CGenericProperty> empty;
        return generic_ ? generic_->properties : empty;
    }
    void replace_generic_data(std::unique_ptr<serialization::CGenericData> data) noexcept {
        generic_ = std::move(data);
    }
    void edit_generic_property(std::string_view key, serialization::CGenericValue value) {
        if (generic_ && generic_->stream_provenance)
            throw serialization::Error(
                "opaque dictionary-backed fields cannot be edited as raw bytes");
        if (generic_)
            for (auto& p : generic_->properties)
                if (p.key == key) {
                    p.value = std::move(value);
                    p.promoted.reset();
                    return;
                }
        throw std::out_of_range("unknown generic property");
    }
    // Restore a complete field snapshot (including a promoted interpretation).
    // As with replace_generic_data, the caller supplies trusted consistent data.
    void replace_generic_property(serialization::CGenericProperty value) {
        if (generic_)
            for (auto& p : generic_->properties)
                if (p.key == value.key) {
                    p = std::move(value);
                    return;
                }
        throw std::out_of_range("unknown generic property");
    }
    virtual bool handle_unknown_property(std::string_view, const serialization::CGenericValue&) {
        return false;
    }
    virtual ~CObject() {
        life_.reset();
    }
    virtual const CClassInfo& class_info() const = 0;
    static const CClassInfo& static_class_info();
    static std::unique_ptr<CObject> lo6rs_make_unknown();
};
} // namespace lo6rs
