/** @file
 * @brief Shared construction of native and recovered document objects.
 */
#pragma once
#include <lo6rs/reflection/unknown_object.hpp>
#include <lo6rs/formats/descriptor.hpp>
#include <lo6rs/serialization/field_selection.hpp>

namespace lo6rs::serialization::detail {
// The representation controls parameter framing and scheduling. Both kinds
// of document require the same exact class and native factory contract.
using ParameterFactory = std::unique_ptr<CObject> (*)(std::istream&, const CClassInfo&,
                                                      const CContext&);
inline std::unique_ptr<CObject> construct_document_object(std::istream& in, const CClassInfo& cls,
                                                          ParameterFactory factory_ptr,
                                                          const CContext& c) {
    if (cls.inspectionOnly())
        throw CLegacyException("live metadata definitions cannot be reconstructed");
    auto object_ptr = factory_ptr ? factory_ptr(in, cls, c) : cls.create();
    if (!in || (factory_ptr && (!object_ptr || &object_ptr->GetClassInfo() != &cls)))
        throw CLegacyException("invalid document construction result or parameters");
    if (factory_ptr)
        cls.validateFactoryResult(*object_ptr);
    return object_ptr;
}

/// Create a compatible placeholder and attach the original serialized class evidence.
/// The caller must first authorize the missing class and choose its native base.
inline std::shared_ptr<CObject> construct_unknown_object(std::string_view name,
                                                         const CClassInfo& base, const CFormat& f,
                                                         const CContext& c) {
    if (has_selected_profile(base, c))
        throw CLegacyException("selected class profile cannot reconstruct an unknown class");
    auto object_ptr = ::lo6rs::detail::make_unknown(base);
    if (!object_ptr || !object_ptr->GetClassInfo().isA(base) ||
        has_selected_profile(object_ptr->GetClassInfo(), c))
        throw CLegacyException("rejected unknown placeholder: " + std::string(name));
    auto data_ptr = std::make_unique<CGenericData>();
    data_ptr->m_format = f.m_id;
    data_ptr->m_unknownClassName = name;
    data_ptr->m_pUnknownBase = &base;
    object_ptr->replaceGenericData(std::move(data_ptr));
    return memory::share(std::move(object_ptr));
}
} // namespace lo6rs::serialization::detail
