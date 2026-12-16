/** @file
 * @brief Translate reflected semantic types into stable Binary schema descriptions.
 */
#pragma once
#include <lo6rs/binary/configuration.hpp>
#include <lo6rs/serialization/binary_inline_dispatch.hpp>
#include <lo6rs/detail/class_names.hpp>
#include <lo6rs/lists.hpp>
#include <lo6rs/cstring.hpp>
#include <lo6rs/byte_buffer.hpp>
#include <lo6rs/bitfield.hpp>
#include <lo6rs/localization.hpp>

namespace lo6rs::serialization::binary_detail {
inline std::string class_name(const CClassInfo& cls, const CContext& c) {
    return std::string(detail::graph_class_name(cls, c).m_programmatic);
}
inline CBinaryTypeLayout describe(const CType& t, const CBinaryConfiguration& f, const CContext& c,
                                  std::size_t depth) {
    if (!depth)
        throw CLegacyException("binary type description depth exceeded");
    if (f.m_describeType)
        if (auto custom = f.m_describeType(t))
            return std::move(*custom);
    if (auto declared = t.binaryTypeLayout())
        return std::move(*declared);
    auto nested = [&](const CType* type_ptr) {
        if (!type_ptr)
            throw CLegacyException("incomplete binary type descriptor");
        return describe(*type_ptr, f, c, depth - 1);
    };
    auto child = [&](std::string tag, const CType* type_ptr) {
        return CBinaryTypeLayout{std::move(tag), {}, {nested(type_ptr)}};
    };
    auto n = t.nativeType();
    switch (t.kind()) {
    case TypeKind::ARRAY: {
        auto extent = t.fixedExtent();
        if (!extent)
            throw CLegacyException("array requires an explicit binary extent");
        return {"array", {std::to_string(*extent)}, {nested(t.elementType())}};
    }
    case TypeKind::SEQUENCE:
        return child("sequence", t.elementType());
    case TypeKind::OPTIONAL:
        return child("optional", t.elementType());
    case TypeKind::VARIANT: {
        CBinaryTypeLayout result{"variant", {}, {}};
        for (std::size_t i = 0; i < t.alternativeCount(); ++i)
            result.m_children.push_back(nested(t.alternativeType(i)));
        return result;
    }
    case TypeKind::ASSOCIATIVE:
        return {"map", {}, {nested(t.keyType()), nested(t.mappedType())}};
    case TypeKind::ENUMERATION: {
        CBinaryTypeLayout result{"named-enum", {}, {}};
        for (auto& name : t.choices())
            result.m_settings.emplace_back(name.m_programmatic);
        std::sort(result.m_settings.begin(), result.m_settings.end());
        return result;
    }
    case TypeKind::BITFIELD: {
        CBinaryTypeLayout result{"bitfield", {std::to_string(t.size() * 8)}, {}};
        for (auto& m : t.bitfieldMembers()) {
            result.m_children.push_back({"member",
                                         {std::string(m.m_name.m_programmatic),
                                          std::to_string(m.m_offset), std::to_string(m.m_width)},
                                         {nested(m.m_pType.get())}});
        }
        return result;
    }
    case TypeKind::POINTER: {
        if (auto class_ptr = t.referencedClass()) {
            std::string kind;
            switch (t.objectReferenceKind()) {
            case ObjectReferenceKind::BORROWED:
                kind = "borrowed";
                break;
            case ObjectReferenceKind::SHARED:
                kind = "shared";
                break;
            case ObjectReferenceKind::WEAK:
                kind = "weak";
                break;
            default:
                throw CLegacyException("unclassified object reference type");
            }
            return {"object-reference",
                    {class_name(*class_ptr, c), kind, t.nullable() ? "nullable" : "nonnull",
                     t.pointeeConst() ? "const" : "mutable"},
                    {}};
        }
        // A native pointer has no standard persistent representation.
        throw CLegacyException("native pointer requires a consumer binary type description");
    }
    case TypeKind::OBJECT:
        if (auto class_ptr = t.referencedClass()) {
            if (detail::context_execution(c).m_pBinaryInlineBodies &&
                detail::context_execution(c).m_pBinaryInlineBodies->usesSchemaDescriptions()) {
                if (!detail::context_execution(c).m_pBinaryDocument)
                    throw CLegacyException(
                        "dictionary embedded schema requires a document session");
                const auto& description =
                    detail::context_execution(c).m_pBinaryDocument->inlineClassDescription(
                        *class_ptr, c);
                if (description)
                    return {"bounded-record",
                            {class_name(*class_ptr, c), "uint32-le-byte-count"},
                            {*description}};
            }
            return {"object", {class_name(*class_ptr, c)}, {}};
        }
        break;
    case TypeKind::LIST_ITEM:
        if (auto list_ptr = t.targetList(c))
            return {"resource-name",
                    {std::string(list_ptr->name().m_programmatic),
                     t.nullable() ? "nullable" : "nonnull"},
                    {}};
        break;
    case TypeKind::BLOB:
        if (n == ilcpl::type_id<CByteBuffer>())
            return {"bytes", {}, {}};
        break;
    default:
        break;
    }
    if (n == ilcpl::type_id<localization::CLocalizedString>())
        return {"localized-string", {}, {}};
    if (n == ilcpl::type_id<std::string>() || n == ilcpl::type_id<memory::String>() ||
        n == ilcpl::type_id<std::pmr::string>())
        return {"string", {}, {}};
    if (n == ilcpl::type_id<CString>())
        return {"cstring", {t.nullable() ? "nullable" : "nonnull"}, {}};
    if (n == ilcpl::type_id<bool>())
        return {"bool", {}, {}};
    if (n == ilcpl::type_id<float>())
        return {"float", {"ieee754", "32"}, {}};
    if (n == ilcpl::type_id<double>())
        return {"float", {"ieee754", "64"}, {}};
    // Identify physical signedness and width without writing native RTTI names.
    auto integer = [&]<class T>() -> std::optional<CBinaryTypeLayout> {
        if (n != ilcpl::type_id<std::remove_cvref_t<T>>())
            return std::nullopt;
        return CBinaryTypeLayout{
            "integer",
            {std::is_signed_v<T> ? "signed" : "unsigned", std::to_string(sizeof(T) * 8)},
            {}};
    };
    for (auto v :
         {integer.template operator()<char>(), integer.template operator()<signed char>(),
          integer.template operator()<unsigned char>(), integer.template operator()<short>(),
          integer.template operator()<unsigned short>(), integer.template operator()<int>(),
          integer.template operator()<unsigned int>(), integer.template operator()<long>(),
          integer.template operator()<unsigned long>(), integer.template operator()<long long>(),
          integer.template operator()<unsigned long long>()})
        if (v)
            return std::move(*v);
    throw CLegacyException(
        "no stable binary description for property type; configure describe_type");
}

} // namespace lo6rs::serialization::binary_detail
