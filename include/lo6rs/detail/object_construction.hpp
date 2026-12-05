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
                                                          ParameterFactory factory,
                                                          const CContext& c) {
    auto object = factory ? factory(in, cls, c) : cls.create();
    if (!in || (factory && (!object || &object->classInfo() != &cls)))
        throw CError("invalid document construction result or parameters");
    if (factory)
        cls.validateFactoryResult(*object);
    return object;
}

/// Create a compatible placeholder and attach the original serialized class evidence.
/// The caller must first authorize the missing class and choose its native base.
inline std::shared_ptr<CObject> construct_unknown_object(std::string_view name,
                                                         const CClassInfo& base, const CFormat& f) {
    auto object = ::lo6rs::detail::make_unknown(base);
    if (!object || !object->classInfo().isA(base))
        throw CError("rejected unknown placeholder: " + std::string(name));
    auto data = std::make_unique<CGenericData>();
    data->format = f.id;
    data->unknown_class_name = name;
    data->unknown_base = &base;
    object->replaceGenericData(std::move(data));
    return memory::share(std::move(object));
}
} // namespace lo6rs::serialization::detail
