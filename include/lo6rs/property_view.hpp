/** @file
 * @brief Checked instance-level reflection of native, dynamic and promoted values.
 */
#pragma once
#include <lo6rs/serialization.hpp>
#include <lo6rs/unknown_definitions.hpp>

namespace lo6rs {
/// Instance-scoped reflection. A promoted field is not a native member and
/// cannot supply a mutable address or an authoritative semantic default.
/// The underlying object is borrowed; views detect expiry and changed definitions.
class CReflectedPropertyView {
    CObjectView object_;
    const CClassInfo* m_pCls;
    const CProperty* native_;
    Name m_name;
    TypePtr m_pInferredType;
    bool dynamic_ = false;
    memory::String m_dynamicTag;
    std::shared_ptr<const CUnknownPropertySet> m_pPopulation;

    const CObject& object() const {
        auto& o = object_.read();
        if (&o.class_info() != m_pCls)
            throw std::runtime_error("reflected property class changed");
        return o;
    }
    const serialization::CGenericProperty& inferred_field() const {
        auto& o = object();
        auto data = o.genericData();
        if (data && data->unknown_definitions == m_pPopulation)
            for (auto& field : data->properties)
                if (field.key == m_name.programmatic && field.promoted &&
                    field.promoted->descriptor() == m_pInferredType)
                    return field;
        throw std::out_of_range("promoted property no longer available");
    }
    const CDynamicProperty& dynamic_entry() const {
        auto& p = object().dynamicProperty(m_name.programmatic);
        if (p.tag != m_dynamicTag || p.value.descriptor() != m_pInferredType)
            throw std::out_of_range("dynamic property definition changed");
        return p;
    }
    CReflectedPropertyView(CObjectView o, const CDynamicProperty& p)
        : object_(o), m_pCls(&o.read().class_info()), native_(nullptr), m_name(p.key, p.key),
          m_pInferredType(p.value.descriptor()), dynamic_(true), m_dynamicTag(p.tag) {}
    CReflectedPropertyView(CObjectView o, const CProperty& p)
        : object_(o), m_pCls(&o.read().class_info()), native_(&p), m_name(p.name()) {}
    CReflectedPropertyView(CObjectView o, const serialization::CGenericProperty& p)
        : object_(o), m_pCls(&o.read().class_info()), native_(nullptr), m_name(p.key, p.key),
          m_pInferredType(p.promoted->descriptor()),
          m_pPopulation(o.read().genericData()->unknown_definitions) {}
    friend std::vector<CReflectedPropertyView> reflected_properties(CObjectView);
    friend CReflectedPropertyView reflected_property(CObjectView, std::string_view);

public:
    const Name& name() const noexcept {
        return m_name;
    }
    bool inferred() const noexcept {
        return native_ == nullptr && !dynamic_;
    }
    bool dynamic() const noexcept {
        return dynamic_;
    }
    const CProperty* native_property() const noexcept {
        return native_;
    }
    const CUnknownProperty* inferred_definition() const noexcept {
        return m_pPopulation ? m_pPopulation->find(m_name.programmatic) : nullptr;
    }
    const CType& type() const {
        (void)object();
        if (native_)
            return native_->type();
        return dynamic_ ? dynamic_entry().value.type() : inferred_field().promoted->type();
    }
    TypePtr type_descriptor() const {
        (void)type();
        return native_ ? native_->type_descriptor() : m_pInferredType;
    }
    PropertyPresentation presentation() const noexcept {
        return native_ ? native_->presentation() : PropertyPresentation::NORMAL;
    }
    bool read_only() const noexcept {
        return object_.read_only();
    }
    // Borrowed until mutation or destruction; prefer boxed() for retained values.
    const void* address() const {
        return native_    ? native_->address(object())
               : dynamic_ ? dynamic_entry().value.address()
                          : inferred_field().promoted->address();
    }
    memory::any boxed() const {
        return type().copyValue(address());
    }
    void assign(const memory::any& value, const serialization::Context& context = {}) const {
        auto& o = object_.get();
        if (native_) {
            (void)object();
            native_->assign(o, value);
        } else if (dynamic_) {
            (void)dynamic_entry();
            o.setDynamicProperty(m_name.programmatic, value);
        } else {
            auto& field = inferred_field();
            auto& format = serialization::generic_format(o.genericData()->format);
            serialization::require_opaque_context(*o.genericData(), format, context);
            auto next = serialization::edited_promoted_property(field, format, value, context);
            o.replaceGenericProperty(std::move(next));
        }
    }
};

// Only present, promoted values enter typed reflection. Opaque values and
// absent fields remain accessible through the recovery APIs, not as defaults.
inline std::vector<CReflectedPropertyView> reflected_properties(CObjectView view) {
    auto& o = view.read();
    auto native = o.class_info().properties();
    std::vector<CReflectedPropertyView> result;
    for (auto p : native)
        result.push_back(CReflectedPropertyView(view, *p));
    for (auto& entry : o.dynamicProperties())
        result.push_back(CReflectedPropertyView(view, entry));
    for (auto& field : o.genericProperties())
        if (field.promoted && std::none_of(native.begin(), native.end(), [&](auto p) {
                return p->name().programmatic == field.key || p->name().human == field.key;
            }))
            result.push_back(CReflectedPropertyView(view, field));
    return result;
}
inline CReflectedPropertyView reflected_property(CObjectView view, std::string_view name) {
    auto& o = view.read();
    auto native = o.class_info().properties();
    for (auto p : native)
        if (p->name().programmatic == name)
            return CReflectedPropertyView(view, *p);
    for (auto& entry : o.dynamicProperties())
        if (entry.key == name)
            return CReflectedPropertyView(view, entry);
    for (auto& field : o.genericProperties())
        if (field.key == name && field.promoted &&
            std::none_of(native.begin(), native.end(),
                         [&](auto p) { return p->name().human == name; }))
            return CReflectedPropertyView(view, field);
    throw std::out_of_range("unknown property: " + std::string(name));
}
} // namespace lo6rs
