/** @file
 * @brief Checked instance-level reflection of native, dynamic and promoted values.
 */
#pragma once
#include <lo6rs/serialization.hpp>
#include <lo6rs/unknown_definitions.hpp>

namespace lo6rs {
namespace detail {
// Replacing a compound value can reconstruct omitted native fields from
// defaults. Until contextual merge/undo is qualified, permit navigation but
// refuse wholesale replacement of values containing a selected class shim.
inline bool contextual_replacement_restricted(const CType& type,
                                              const serialization::CContext& context,
                                              std::vector<const CType*>& visited) {
    if (type.objectReferenceKind() != ObjectReferenceKind::NONE ||
        type.kind() == TypeKind::POINTER || type.kind() == TypeKind::REFERENCE ||
        type.kind() == TypeKind::LIST_ITEM)
        return false;
    if (std::find(visited.begin(), visited.end(), &type) != visited.end())
        return false;
    visited.push_back(&type);
    if (const auto* cls_ptr = type.referencedClass()) {
        if (serialization::detail::has_selected_profile(*cls_ptr, context))
            return true;
        for (const auto* property_ptr : cls_ptr->properties())
            if (contextual_replacement_restricted(property_ptr->type(), context, visited) ||
                contextual_replacement_restricted(property_ptr->interactionType(), context,
                                                  visited))
                return true;
    }
    for (const auto* child_ptr : {type.elementType(), type.keyType(), type.mappedType()})
        if (child_ptr && contextual_replacement_restricted(*child_ptr, context, visited))
            return true;
    for (std::size_t i = 0; i < type.alternativeCount(); ++i)
        if (const auto* child_ptr = type.alternativeType(i);
            child_ptr && contextual_replacement_restricted(*child_ptr, context, visited))
            return true;
    return false;
}
inline bool contextual_replacement_restricted(const CProperty& property,
                                              const serialization::CContext& context) {
    if (context.knowledge().m_profiles.empty() && !context.knowledge().m_pAssetContext)
        return false;
    std::vector<const CType*> visited;
    return contextual_replacement_restricted(property.type(), context, visited) ||
           contextual_replacement_restricted(property.interactionType(), context, visited);
}
} // namespace detail
/// Instance-scoped reflection. A promoted field is not a native member and
/// cannot supply a mutable address or an authoritative semantic default.
/// The underlying object is borrowed; views detect expiry and changed definitions.
class CReflectedPropertyView {
    CObjectView m_object;
    std::shared_ptr<const CClassInfo> m_pContextOwner;
    const CClassInfo* m_pCls;
    const CProperty* m_pNative;
    CName m_name;
    TypePtr m_pInferredType;
    bool m_bDynamic = false;
    const CProperty* m_pOverrideNative = nullptr;
    memory::String m_wireName;
    memory::String m_dynamicTag;
    std::shared_ptr<const CUnknownPropertySet> m_pPopulation;
    std::shared_ptr<const CRuntimeValue> m_pProjection;
    bool m_bContextual = false;
    bool m_bReplacementRestricted = false;

    void restrictContextualReplacement(const serialization::CContext& context) {
        m_bReplacementRestricted =
            m_pNative && detail::contextual_replacement_restricted(*m_pNative, context);
    }

    const CObject& object() const {
        auto& o = m_object.read();
        if (&o.GetClassInfo() != m_pCls)
            throw std::runtime_error("reflected property class changed");
        if (m_pNative &&
            std::any_of(o.genericProperties().begin(), o.genericProperties().end(),
                        [&](const auto& field) { return field.m_pOverrideNative == m_pNative; }))
            throw std::runtime_error("native property now has a contextual override");
        return o;
    }
    const serialization::CGenericProperty& inferredField() const {
        auto& o = object();
        auto data_ptr = o.genericData();
        if (data_ptr && data_ptr->m_pUnknownDefinitions == m_pPopulation)
            for (auto& field : data_ptr->m_properties)
                if (field.m_key == m_wireName && field.m_pOverrideNative == m_pOverrideNative &&
                    field.m_pPromoted && field.m_pPromoted->descriptor() == m_pInferredType)
                    return field;
        throw std::out_of_range("promoted property no longer available");
    }
    const CDynamicProperty& dynamicEntry() const {
        auto& p = object().dynamicProperty(m_name.m_programmatic);
        if (p.m_tag != m_dynamicTag || p.m_value.descriptor() != m_pInferredType)
            throw std::out_of_range("dynamic property definition changed");
        return p;
    }
    CReflectedPropertyView(CObjectView o, const CDynamicProperty& p)
        : m_object(o), m_pContextOwner(o.read().GetClassInfo().contextOwner()),
          m_pCls(&o.read().GetClassInfo()), m_pNative(nullptr), m_name(p.m_key, p.m_key),
          m_pInferredType(p.m_value.descriptor()), m_bDynamic(true), m_dynamicTag(p.m_tag) {}
    CReflectedPropertyView(CObjectView o, const CProperty& p)
        : m_object(o), m_pContextOwner(o.read().GetClassInfo().contextOwner()),
          m_pCls(&o.read().GetClassInfo()), m_pNative(&p), m_name(p.name()) {}
    CReflectedPropertyView(CObjectView o, const serialization::CGenericProperty& p)
        : m_object(o), m_pContextOwner(o.read().GetClassInfo().contextOwner()),
          m_pCls(&o.read().GetClassInfo()), m_pNative(nullptr),
          m_name(p.m_pOverrideNative ? p.m_pOverrideNative->name() : CName{p.m_key, p.m_key}),
          m_pInferredType(p.m_pPromoted->descriptor()), m_pOverrideNative(p.m_pOverrideNative),
          m_wireName(p.m_key), m_pPopulation(o.read().genericData()->m_pUnknownDefinitions) {}
    CReflectedPropertyView(CObjectView o, const CProperty& p, CName name)
        : CReflectedPropertyView(o, p) {
        m_name = std::move(name);
        m_bContextual = true;
    }
    CReflectedPropertyView(CObjectView o, CName name, TypePtr type_ptr, const memory::any& value)
        : m_object(o), m_pContextOwner(o.read().GetClassInfo().contextOwner()),
          m_pCls(&o.read().GetClassInfo()), m_pNative(nullptr), m_name(std::move(name)),
          m_pInferredType(type_ptr),
          m_pProjection(memory::make_shared<CRuntimeValue>(std::move(type_ptr), value)),
          m_bContextual(true) {}
    friend std::vector<CReflectedPropertyView> reflected_properties(CObjectView);
    friend std::vector<CReflectedPropertyView> reflected_properties(CObjectView,
                                                                    const serialization::CContext&);
    friend CReflectedPropertyView reflected_property(CObjectView, std::string_view);
    friend CReflectedPropertyView reflected_property(CObjectView, std::string_view,
                                                     const serialization::CContext&);

public:
    const CName& name() const noexcept {
        return m_name;
    }
    bool overridden() const noexcept {
        return m_pOverrideNative != nullptr;
    }
    std::string_view wireName() const noexcept {
        return m_pNative || m_bDynamic || m_pProjection ? std::string_view(m_name.m_human)
                                                        : std::string_view(m_wireName);
    }
    bool inferred() const noexcept {
        return m_pNative == nullptr && !m_bDynamic && !m_pProjection;
    }
    bool projected() const noexcept {
        return bool(m_pProjection);
    }
    bool contextual() const noexcept {
        return m_bContextual;
    }
    bool dynamic() const noexcept {
        return m_bDynamic;
    }
    const CProperty* nativeProperty() const noexcept {
        return m_pNative;
    }
    /// The original reflected declaration, including for a storage override.
    /// Unlike nativeProperty(), this does not authorize native value access.
    /// A truly dynamic or unknown field has no original declaration.
    const CProperty* declaredProperty() const noexcept {
        return m_pOverrideNative ? m_pOverrideNative : m_pNative;
    }
    const CUnknownProperty* inferredDefinition() const noexcept {
        return m_pPopulation ? m_pPopulation->find(m_wireName) : nullptr;
    }
    const CType& type() const {
        (void)object();
        if (m_pNative)
            return m_pNative->type();
        if (m_pProjection)
            return m_pProjection->type();
        return m_bDynamic ? dynamicEntry().m_value.type() : inferredField().m_pPromoted->type();
    }
    TypePtr typeDescriptor() const {
        (void)type();
        return m_pNative ? m_pNative->typeDescriptor() : m_pInferredType;
    }
    /// Value representation used by editor and rich-script adapters only.
    const CType& interactionType() const {
        (void)object();
        return m_pNative ? m_pNative->interactionType() : type();
    }
    TypePtr interactionTypeDescriptor() const {
        (void)interactionType();
        return m_pNative ? m_pNative->interactionTypeDescriptor() : typeDescriptor();
    }
    PropertyPresentation presentation() const noexcept {
        if (m_bReplacementRestricted && m_pNative->presentation() != PropertyPresentation::HIDDEN)
            return PropertyPresentation::NON_EDITABLE;
        return m_pProjection       ? PropertyPresentation::NON_EDITABLE
               : m_pNative         ? m_pNative->presentation()
               : m_pOverrideNative ? m_pOverrideNative->presentation()
                                   : PropertyPresentation::NORMAL;
    }
    bool readOnly() const noexcept {
        return m_object.readOnly() || m_pProjection || m_bReplacementRestricted ||
               (m_pNative && m_pNative->readOnly());
    }
    // Borrowed until mutation or destruction; prefer boxed() for retained values.
    const void* address() const {
        if (m_pProjection) {
            (void)object();
            return m_pProjection->address();
        }
        return m_pNative    ? m_pNative->address(object())
               : m_bDynamic ? dynamicEntry().m_value.address()
                            : inferredField().m_pPromoted->address();
    }
    memory::any boxed() const {
        if (inferred())
            return inferredField().m_pPromoted->boxed();
        return type().copyValue(address());
    }
    void assignInteraction(const memory::any& value,
                           const serialization::CContext& context = {}) const {
        if (m_bReplacementRestricted)
            throw std::invalid_argument("contextual compound replacement is not supported");
        if (m_pNative) {
            (void)object();
            m_pNative->assignInteraction(m_object.get(), value);
        } else
            assign(value, context);
    }
    void assign(const memory::any& value, const serialization::CContext& context = {}) const {
        if (m_pProjection)
            throw std::invalid_argument("projected compatibility field is inspection-only");
        if (m_bReplacementRestricted)
            throw std::invalid_argument("contextual compound replacement is not supported");
        auto& o = m_object.get();
        if (m_pNative) {
            (void)object();
            m_pNative->assign(o, value);
        } else if (m_bDynamic) {
            (void)dynamicEntry();
            o.setDynamicProperty(m_name.m_programmatic, value);
        } else {
            auto& field = inferredField();
            auto next =
                serialization::edited_promoted_property(field, *o.genericData(), value, context);
            ::lo6rs::detail::legacy_replace_generic_property(o, std::move(next));
        }
    }
};

// Only present, promoted values enter typed reflection. Opaque values and
// absent fields remain accessible through the recovery APIs, not as defaults.
inline std::vector<CReflectedPropertyView> reflected_properties(CObjectView view) {
    auto& o = view.read();
    auto native = o.GetClassInfo().properties();
    std::vector<CReflectedPropertyView> result;
    for (auto property_ptr : native) {
        auto override = std::find_if(
            o.genericProperties().begin(), o.genericProperties().end(),
            [&](const auto& field) { return field.m_pOverrideNative == property_ptr; });
        if (override != o.genericProperties().end()) {
            if (override->m_pPromoted)
                result.push_back(CReflectedPropertyView(view, *override));
        } else
            result.push_back(CReflectedPropertyView(view, *property_ptr));
    }
    for (auto& entry : o.dynamicProperties())
        result.push_back(CReflectedPropertyView(view, entry));
    for (auto& field : o.genericProperties())
        if (field.m_pPromoted && !field.m_pOverrideNative &&
            std::none_of(native.begin(), native.end(), [&](auto p) {
                return p->name().m_programmatic == field.m_key || p->name().m_human == field.m_key;
            }))
            result.push_back(CReflectedPropertyView(view, field));
    return result;
}
inline CReflectedPropertyView reflected_property(CObjectView view, std::string_view name) {
    auto& o = view.read();
    auto native = o.GetClassInfo().properties();
    for (auto property_ptr : native)
        if (property_ptr->name().m_programmatic == name) {
            for (const auto& field : o.genericProperties())
                if (field.m_pOverrideNative == property_ptr) {
                    if (!field.m_pPromoted)
                        throw std::out_of_range("property override has no typed value");
                    return CReflectedPropertyView(view, field);
                }
            return CReflectedPropertyView(view, *property_ptr);
        }
    for (auto& entry : o.dynamicProperties())
        if (entry.m_key == name)
            return CReflectedPropertyView(view, entry);
    for (auto& field : o.genericProperties())
        if (field.m_key == name && field.m_pPromoted &&
            std::none_of(native.begin(), native.end(),
                         [&](auto p) { return p->name().m_human == name; }))
            return CReflectedPropertyView(view, field);
    throw std::out_of_range("unknown property: " + std::string(name));
}
/// Resolve the same effective fields used by persistence. Ordinary native
/// reflection is intentionally unaffected. Adapter projections are read-only
/// snapshots until a transactional mapped-edit contract is available.
inline std::vector<CReflectedPropertyView>
reflected_properties(CObjectView view, const serialization::CContext& context) {
    const auto& object = view.read();
    const auto& cls = object.GetClassInfo();
    if (!context.classVisible(cls))
        throw serialization::CLegacyException("class is not visible in the reflection context");
    if (!serialization::detail::has_selected_profile(cls, context)) {
        auto result = reflected_properties(view);
        for (auto& property : result)
            property.restrictContextualReplacement(context);
        return result;
    }
    const auto fields = serialization::detail::fields(cls, context);
    serialization::detail::CTranslationSources translated;
    std::vector<CReflectedPropertyView> result;
    result.reserve(fields.size());
    for (const auto& field : fields) {
        if (field.m_pAdapter) {
            if (!field.m_pAdapter->m_inspect)
                throw serialization::CLegacyException("compatibility field lacks an inspection projection");
            if (field.m_pTranslationProfile)
                translated.prepareWrite(*field.m_pTranslationProfile, object);
            const auto& source = field.m_pTranslationProfile
                                     ? translated.source(*field.m_pTranslationProfile)
                                     : object;
            result.push_back(CReflectedPropertyView(view, CName{field.m_name, field.m_name},
                                                    field.m_pAdapter->m_pType,
                                                    field.m_pAdapter->m_inspect(source)));
        } else if (field.m_pProfile) {
            result.push_back(CReflectedPropertyView(view, *field.m_pProperty,
                                                    CName{field.m_name, field.m_name}));
        } else
            result.push_back(CReflectedPropertyView(view, *field.m_pProperty));
        result.back().restrictContextualReplacement(context);
        // Native inherited identifiers and contextual names share one lookup
        // domain. Ambiguity is an invalid editor description, not a fallback.
        for (std::size_t i = 0; i + 1 < result.size(); ++i)
            if (result[i].name().m_programmatic == result.back().name().m_programmatic)
                throw serialization::CLegacyException("conflicting contextual editor property names");
    }
    return result;
}
inline CReflectedPropertyView reflected_property(CObjectView view, std::string_view name,
                                                 const serialization::CContext& context) {
    if (!serialization::detail::has_selected_profile(view.read().GetClassInfo(), context)) {
        if (!context.classVisible(view.read().GetClassInfo()))
            throw serialization::CLegacyException("class is not visible in the reflection context");
        auto result = reflected_property(view, name);
        result.restrictContextualReplacement(context);
        return result;
    }
    for (auto& property : reflected_properties(view, context))
        if (property.name().m_programmatic == name)
            return std::move(property);
    throw std::out_of_range("unknown contextual property: " + std::string(name));
}
} // namespace lo6rs
