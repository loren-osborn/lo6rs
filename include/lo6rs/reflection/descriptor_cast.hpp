/** @file
 * @brief Checked identification of explicitly registered descriptor classes.
 */
#pragma once
#include <lo6rs/reflection/class_info.hpp>

namespace lo6rs {
/// Native descriptor classes that participate in the generated identity hook.
template <class D>
concept SelfReflectableDescriptor = std::derived_from<D, CType> && requires {
    typename D::Lo6rsDescriptorSelf;
} && std::same_as<D, typename D::Lo6rsDescriptorSelf>;

/// Checked downcast for descriptors with an explicitly registered concrete
/// identity. Unregistered descriptors never authorize a downcast merely
/// because they share the generic CType metaclass.
template <SelfReflectableDescriptor D> const D* descriptor_cast(const CType* type_ptr) {
    if (!type_ptr || !detail::g_pDescriptorClass<D>)
        return nullptr;
    return type_ptr->GetClassInfo().isA(D::GetStaticClassInfo()) ? object_cast<D>(type_ptr)
                                                                 : nullptr;
}
} // namespace lo6rs
