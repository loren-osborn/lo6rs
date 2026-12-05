/** @file
 * @brief Native and runtime property descriptors, address and setter contracts.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <lo6rs/reflection/object.hpp>

namespace lo6rs {
enum class PropertyPresentation { NORMAL, NON_EDITABLE, HIDDEN };
namespace detail {
// Only authoritative runtime bridges implement this storage contract. A slot
// is identified by its published property descriptor, not its name or offset.
class CRuntimePropertyAccess {
    friend class ::lo6rs::CProperty;
    virtual void* runtime_address(const CProperty&) = 0;
    virtual const void* runtime_address(const CProperty&) const = 0;

protected:
    virtual ~CRuntimePropertyAccess() = default;
};
} // namespace detail
/** Reflected member or authoritative runtime slot.
 * Address access borrows live native storage; assign/restore respect a managed
 * setter when supplied, rather than bypassing retention or application checks.
 */
class CProperty {
    friend class CClassInfo;
    MetadataValues metadata_;
    Name name_;
    TypePtr type_;
    PropertyPresentation presentation_;
    std::function<void*(CObject&)> mutable_;
    std::function<const void*(const CObject&)> const_;
    std::function<void(CObject&, const memory::any&)> setter_;
    bool runtime_ = false;
    CProperty(Name name, TypePtr type, PropertyPresentation presentation)
        : name_(std::move(name)), type_(std::move(type)), presentation_(presentation),
          runtime_(true) {
        name_.validate();
        if (!detail::valid_owned_value_layout(type_))
            throw std::invalid_argument("unsupported runtime property type");
        if (presentation_ != PropertyPresentation::NORMAL &&
            presentation_ != PropertyPresentation::NON_EDITABLE &&
            presentation_ != PropertyPresentation::HIDDEN)
            throw std::invalid_argument("invalid property presentation");
        type_->validate_boxed(type_->default_value());
    }

public:
    template <class C, class T>
        requires std::derived_from<C, CObject> && (!std::is_const_v<T>)
    CProperty(Name name, T C::* member, TypedType<T> type,
              PropertyPresentation presentation = PropertyPresentation::NORMAL)
        : name_(std::move(name)), type_(std::move(type)), presentation_(presentation),
          mutable_([member](CObject& obj) -> void* {
              return std::addressof(dynamic_cast<C&>(obj).*member);
          }),
          const_([member](const CObject& obj) -> const void* {
              return std::addressof(dynamic_cast<const C&>(obj).*member);
          }) {
        name_.validate();
        if (!type_)
            throw std::invalid_argument("null type descriptor");
        if (presentation_ != PropertyPresentation::NORMAL &&
            presentation_ != PropertyPresentation::NON_EDITABLE &&
            presentation_ != PropertyPresentation::HIDDEN)
            throw std::invalid_argument("invalid property presentation");
    }
    template <class C, class T, class Setter>
    CProperty(Name name, T C::* member, TypedType<T> type, Setter setter,
              PropertyPresentation presentation = PropertyPresentation::NORMAL)
        : CProperty(std::move(name), member, std::move(type), presentation) {
        setter_ = [setter = std::move(setter)](CObject& obj, const memory::any& value) {
            std::invoke(setter, dynamic_cast<C&>(obj), memory::any_cast<const T&>(value));
        };
    }
    void assign(CObject& obj, const memory::any& value) const {
        if (setter_)
            setter_(obj, value);
        else
            type_->assign_value(address(obj), value);
    }
    void restore(CObject& obj, const memory::any& value) const {
        if (setter_)
            setter_(obj, value);
        else
            type_->restore_value(address(obj), value);
    }
    const MetadataValues& metadata_values() const noexcept {
        return metadata_;
    }
    const CMetadataValue* find_metadata(std::string_view key) const noexcept {
        return find_metadata_value(metadata_, key);
    }
    const CMetadataValue& metadata(std::string_view key) const {
        return require_metadata_value(metadata_, key);
    }
    PropertyPresentation presentation() const noexcept {
        return presentation_;
    }
    const Name& name() const noexcept {
        return name_;
    }
    const CType& type() const noexcept {
        return *type_;
    }
    bool is_runtime() const noexcept {
        return runtime_;
    }
    TypePtr type_descriptor() const noexcept {
        return type_;
    }
    void* address(CObject& obj) const {
        if (!runtime_)
            return mutable_(obj);
        auto* storage = dynamic_cast<detail::CRuntimePropertyAccess*>(&obj);
        if (!storage)
            throw std::invalid_argument("object has no runtime property storage");
        return storage->runtime_address(*this);
    }
    const void* address(const CObject& obj) const {
        if (!runtime_)
            return const_(obj);
        auto* storage = dynamic_cast<const detail::CRuntimePropertyAccess*>(&obj);
        if (!storage)
            throw std::invalid_argument("object has no runtime property storage");
        return storage->runtime_address(*this);
    }
    // Relative to the complete live object, including inherited properties.
    std::size_t offset(const CObject& obj) const {
        if (runtime_)
            throw std::logic_error("runtime property has no native member offset");
        return reinterpret_cast<std::uintptr_t>(address(obj)) -
               reinterpret_cast<std::uintptr_t>(dynamic_cast<const void*>(&obj));
    }
    void reset(CObject& obj) const {
        assign(obj, type_->default_value());
    }
    template <class T> const T& get(const CObject& obj) const {
        if (type_->native_type() != typeid(T))
            throw std::invalid_argument("property native type mismatch");
        return *static_cast<const T*>(address(obj));
    }
    template <class T> void set(CObject& obj, const T& value) const {
        if (type_->native_type() != typeid(T))
            throw std::invalid_argument("property native type mismatch");
        if constexpr (std::is_same_v<T, std::decay_t<T>> && !std::is_same_v<T, memory::any>) {
            if (!setter_ && type_->supports_direct_native_assignment()) {
                auto* destination = address(obj);
                if (destination != std::addressof(value)) {
                    type_->assign_native_value(destination, std::addressof(value));
                    return;
                }
            }
        }
        assign(obj, memory::any(value));
    }
};
} // namespace lo6rs
