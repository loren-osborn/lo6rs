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
                                                          ParameterFactory pFactory,
                                                          const CContext& c) {
    auto pObject = pFactory ? pFactory(in, cls, c) : cls.create();
    if (!in || (pFactory && (!pObject || &pObject->classInfo() != &cls)))
        throw CError("invalid document construction result or parameters");
    if (pFactory)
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
    auto pData = std::make_unique<CGenericData>();
    pData->m_format = f.m_id;
    pData->m_unknownClassName = name;
    pData->m_pUnknownBase = &base;
    pObject->replaceGenericData(std::move(pData));
    return memory::share(std::move(pObject));
}
} // namespace lo6rs::serialization::detail
