/** @file
 * @brief Shared construction of native and recovered document objects.
 */
#pragma once
#include <lo6rs/reflection/unknown_object.hpp>
#include <lo6rs/formats/descriptor.hpp>

namespace lo6rs::serialization::detail {
// The representation controls parameter framing and scheduling. Both kinds
// of document require the same exact class and native factory contract.
using ParameterFactory = std::unique_ptr<CObject> (*)(std::istream&, const CClassInfo&,
                                                      const CContext&);
inline std::unique_ptr<CObject> construct_document_object(std::istream& in, const CClassInfo& cls,
                                                          ParameterFactory factory_ptr,
                                                          const CContext& c) {
    auto pObject = factory_ptr ? factory_ptr(in, cls, c) : cls.create();
    if (!in || (factory_ptr && (!pObject || &pObject->classInfo() != &cls)))
        throw CError("invalid document construction result or parameters");
    if (factory_ptr)
        cls.validateFactoryResult(*pObject);
    return pObject;
}

/// Create a compatible placeholder and attach the original serialized class evidence.
/// The caller must first authorize the missing class and choose its native base.
inline std::shared_ptr<CObject> construct_unknown_object(std::string_view name,
                                                         const CClassInfo& base, const CFormat& f) {
    auto pObject = ::lo6rs::detail::make_unknown(base);
    if (!pObject || !pObject->classInfo().isA(base))
        throw CError("rejected unknown placeholder: " + std::string(name));
    auto data_ptr = std::make_unique<CGenericData>();
    data_ptr->m_format = f.m_id;
    data_ptr->m_unknownClassName = name;
    data_ptr->m_pUnknownBase = &base;
    pObject->replaceGenericData(std::move(data_ptr));
    return memory::share(std::move(pObject));
}
} // namespace lo6rs::serialization::detail
