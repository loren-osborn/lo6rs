/** @file
 * @brief Context-local observed property alternatives and frozen compatibility checks.
 */
#pragma once
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/fallback_value.hpp>
#include <lo6rs/reflection/scalar_types.hpp>

namespace lo6rs::serialization::detail {
// Keep exact integer limits (including uint64_t on MSVC). A floating-point
// conversion of a native integer is not a sufficient proof of its range.
template <class T> TypePtr observed_scalar(const CFallbackValue& value) {
    if constexpr (FullySerializable<T>) {
        if (value.type().nativeType() == ilcpl::type_id<std::remove_cvref_t<T>>()) {
            auto number = memory::any_cast<T>(value.boxed());
            if constexpr (std::integral<T>)
                return integer_type<T>(number, number, number);
            else
                return float_type<T>(number, number, number);
        }
    }
    return {};
}
inline TypePtr observed_type(const CFallbackValue& value) {
    if (value.type().kind() == TypeKind::INTEGER || value.type().kind() == TypeKind::FLOATING) {
        if (auto type_ptr = observed_scalar<std::int8_t>(value))
            return type_ptr;
        if (auto type_ptr = observed_scalar<std::uint8_t>(value))
            return type_ptr;
        if (auto type_ptr = observed_scalar<std::int16_t>(value))
            return type_ptr;
        if (auto type_ptr = observed_scalar<std::uint16_t>(value))
            return type_ptr;
        if (auto type_ptr = observed_scalar<std::int32_t>(value))
            return type_ptr;
        if (auto type_ptr = observed_scalar<std::uint32_t>(value))
            return type_ptr;
        if (auto type_ptr = observed_scalar<std::int64_t>(value))
            return type_ptr;
        if (auto type_ptr = observed_scalar<std::uint64_t>(value))
            return type_ptr;
        if (auto type_ptr = observed_scalar<float>(value))
            return type_ptr;
        if (auto type_ptr = observed_scalar<double>(value))
            return type_ptr;
    }
    return value.descriptor();
}
template <class T> TypePtr merge_observed_scalar(const CType& a, const CType& b) {
    if constexpr (FullySerializable<T>) {
        auto merge = [&]<class Descriptor>() -> TypePtr {
            const auto* left_ptr = object_cast<const Descriptor>(&a);
            const auto* right_ptr = object_cast<const Descriptor>(&b);
            if (!left_ptr || !right_ptr)
                return {};
            const auto min = std::min(left_ptr->minimum(), right_ptr->minimum());
            const auto max = std::max(left_ptr->maximum(), right_ptr->maximum());
            if constexpr (std::integral<T>)
                return integer_type<T>(min, max);
            else
                return float_type<T>(min, max);
        };
        if constexpr (std::integral<T>)
            return merge.template operator()<CIntegerType<T>>();
        else
            return merge.template operator()<CFloatType<T>>();
    } else
        return {};
}
inline TypePtr merge_observed(const TypePtr& a_ptr, const TypePtr& b_ptr) {
    if (a_ptr->equals(*b_ptr))
        return a_ptr;
    if (auto type_ptr = merge_observed_scalar<std::int8_t>(*a_ptr, *b_ptr))
        return type_ptr;
    if (auto type_ptr = merge_observed_scalar<std::uint8_t>(*a_ptr, *b_ptr))
        return type_ptr;
    if (auto type_ptr = merge_observed_scalar<std::int16_t>(*a_ptr, *b_ptr))
        return type_ptr;
    if (auto type_ptr = merge_observed_scalar<std::uint16_t>(*a_ptr, *b_ptr))
        return type_ptr;
    if (auto type_ptr = merge_observed_scalar<std::int32_t>(*a_ptr, *b_ptr))
        return type_ptr;
    if (auto type_ptr = merge_observed_scalar<std::uint32_t>(*a_ptr, *b_ptr))
        return type_ptr;
    if (auto type_ptr = merge_observed_scalar<std::int64_t>(*a_ptr, *b_ptr))
        return type_ptr;
    if (auto type_ptr = merge_observed_scalar<std::uint64_t>(*a_ptr, *b_ptr))
        return type_ptr;
    if (auto type_ptr = merge_observed_scalar<float>(*a_ptr, *b_ptr))
        return type_ptr;
    if (auto type_ptr = merge_observed_scalar<double>(*a_ptr, *b_ptr))
        return type_ptr;
    return {};
}
template <class T> bool contains_observed_scalar(const CType& range, const CType& value) {
    if constexpr (FullySerializable<T>) {
        auto contains = [&]<class Descriptor>() {
            const auto* range_ptr = object_cast<const Descriptor>(&range);
            const auto* value_ptr = object_cast<const Descriptor>(&value);
            return range_ptr && value_ptr && range_ptr->minimum() <= value_ptr->minimum() &&
                   range_ptr->maximum() >= value_ptr->maximum();
        };
        if constexpr (std::integral<T>)
            return contains.template operator()<CIntegerType<T>>();
        else
            return contains.template operator()<CFloatType<T>>();
    } else
        return false;
}
inline bool contains_observed(const CType& range, const CType& value) {
    return range.equals(value) || contains_observed_scalar<std::int8_t>(range, value) ||
           contains_observed_scalar<std::uint8_t>(range, value) ||
           contains_observed_scalar<std::int16_t>(range, value) ||
           contains_observed_scalar<std::uint16_t>(range, value) ||
           contains_observed_scalar<std::int32_t>(range, value) ||
           contains_observed_scalar<std::uint32_t>(range, value) ||
           contains_observed_scalar<std::int64_t>(range, value) ||
           contains_observed_scalar<std::uint64_t>(range, value) ||
           contains_observed_scalar<float>(range, value) ||
           contains_observed_scalar<double>(range, value);
}
inline void add_observed_type(memory::Vector<TypePtr>& types, TypePtr type_ptr) {
    for (auto& prior_ptr : types)
        if (auto merged_ptr = merge_observed(prior_ptr, type_ptr)) {
            prior_ptr = std::move(merged_ptr);
            return;
        }
    types.push_back(std::move(type_ptr));
}
inline void observe_field(CUnknownProperty& description, const CGenericProperty& property) {
    if (property.m_pOverrideNative) {
        if (description.m_pOverriddenNative &&
            description.m_pOverriddenNative != property.m_pOverrideNative)
            throw CLegacyException("inconsistent contextual property override");
        description.m_pOverriddenNative = property.m_pOverrideNative;
    }
    if (property.m_pPromoted)
        add_observed_type(description.m_alternateTypes, observed_type(*property.m_pPromoted));
    else
        description.m_bOpaqueObserved = true;
}
inline CUnknownPropertySet object_observation(const CObject& object) {
    const auto& data = *object.genericData();
    CUnknownPropertySet result;
    result.m_className = data.m_unknownClassName
                             ? std::string_view(*data.m_unknownClassName)
                             : std::string_view(object.GetClassInfo().name().m_programmatic);
    result.m_format = data.m_format;
    result.m_nativeClass = data.m_unknownClassName ? data.m_unknownBase
                                                  : CClassReference(&object.GetClassInfo());
    result.m_bUnresolvedClass = data.m_unknownClassName.has_value();
    for (const auto& field : data.m_properties) {
        CUnknownProperty description{field.m_key, 1, {}, {}};
        observe_field(description, field);
        result.m_properties.push_back(std::move(description));
    }
    return result;
}
} // namespace lo6rs::serialization::detail

namespace lo6rs::serialization {
inline void CContext::validateObservation(const CUnknownPropertySet& observation) const {
    if (!knowledge().m_pAssetContext || !knowledge().m_pAssetContext->frozen())
        return;
    auto same_class = [&](const auto& known_ptr) {
        return known_ptr->m_className == observation.m_className &&
               known_ptr->m_format == observation.m_format &&
               known_ptr->m_nativeClass == observation.m_nativeClass &&
               known_ptr->m_bUnresolvedClass == observation.m_bUnresolvedClass;
    };
    const auto& known = m_assetReadState.m_pState ? m_assetReadState.m_pState->m_observations
                                                  : knowledge().m_pAssetContext->observations();
    if (std::none_of(known.begin(), known.end(), same_class))
        throw CLegacyException("frozen compatibility context does not recognize recovered class");
    for (const auto& property : observation.m_properties) {
        bool known_field_bool = false, opaque_bool = false;
        memory::Vector<TypePtr> alternatives;
        for (const auto& prior_ptr : known) {
            if (!same_class(prior_ptr))
                continue;
            auto prior_property_ptr = prior_ptr->find(property.m_name);
            if (!prior_property_ptr ||
                prior_property_ptr->m_pOverriddenNative != property.m_pOverriddenNative)
                continue;
            known_field_bool = true;
            opaque_bool |= prior_property_ptr->m_bOpaqueObserved;
            for (const auto& type_ptr : prior_property_ptr->m_alternateTypes)
                detail::add_observed_type(alternatives, type_ptr);
        }
        if (!known_field_bool || (property.m_bOpaqueObserved && !opaque_bool))
            throw CLegacyException("frozen compatibility context does not recognize recovered field");
        for (const auto& type_ptr : property.m_alternateTypes)
            if (std::none_of(alternatives.begin(), alternatives.end(), [&](const auto& prior_ptr) {
                    return detail::contains_observed(*prior_ptr, *type_ptr);
                }))
                throw CLegacyException("frozen compatibility context does not recognize alternate field type "
                             "or range");
    }
}
inline void
CContext::retainObservation(std::shared_ptr<const CUnknownPropertySet> observation_ptr) const {
    if (!knowledge().m_pAssetContext)
        return;
    requireAssetRead();
    if (knowledge().m_pAssetContext->frozen()) {
        validateObservation(*observation_ptr);
        return;
    }
    if (m_assetReadState.m_pState->m_mode != CompatibilityMode::PERMISSIVE)
        throw CLegacyException("compatibility context does not allow discovery");
    // Bound both retained populations and their field records. Existing
    // per-document byte/collection limits still apply independently.
    const auto remaining = knowledge().m_pAssetContext->m_maxObservations -
                           m_assetReadState.m_pState->m_observationCost;
    if (!remaining || observation_ptr->m_properties.size() >= remaining)
        throw CLegacyException("asset context observation limit exceeded");
    const auto cost = observation_ptr->m_properties.size() + 1;
    m_assetReadState.m_pState->m_observations.push_back(std::move(observation_ptr));
    m_assetReadState.m_pState->m_observationCost += cost;
}
} // namespace lo6rs::serialization
