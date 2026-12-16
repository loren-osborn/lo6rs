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
/// Describe the native shape recursively with explicit depth and completeness
/// failures. Consumer-provided descriptor callbacks retain their contracts.
inline CResult<CBinaryTypeLayout> describeImpl(const CType& t, const CBinaryConfiguration& f,
                                               const CContext& c, std::size_t depth,
                                               CCallStackDebugContext& ctx) {
    using Result = CResult<CBinaryTypeLayout>;
    if (!depth)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "binary type description depth exceeded"));
    if (f.m_describeType)
        if (auto custom = f.m_describeType(t))
            return std::move(*custom);
    if (auto declared = t.binaryTypeLayout())
        return std::move(*declared);
    auto nested = [&](const CType* type_ptr) -> Result {
        if (!type_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                   "incomplete binary type descriptor"));
        return describeImpl(*type_ptr, f, c, depth - 1, ctx);
    };
    auto child = [&](std::string tag, const CType* type_ptr) -> Result {
        auto description = nested(type_ptr);
        if (description.encounteredError())
            return description;
        return CBinaryTypeLayout{
            std::move(tag), {}, {::lo6rs::detail::take_fresh_success(std::move(description))}};
    };
    auto n = t.nativeType();
    switch (t.kind()) {
    case TypeKind::ARRAY: {
        auto extent = t.fixedExtent();
        if (!extent)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                   "array requires an explicit binary extent"));
        auto element = nested(t.elementType());
        if (element.encounteredError())
            return element;
        return CBinaryTypeLayout{"array",
                                 {std::to_string(*extent)},
                                 {::lo6rs::detail::take_fresh_success(std::move(element))}};
    }
    case TypeKind::SEQUENCE:
        return child("sequence", t.elementType());
    case TypeKind::OPTIONAL:
        return child("optional", t.elementType());
    case TypeKind::VARIANT: {
        CBinaryTypeLayout result{"variant", {}, {}};
        for (std::size_t i = 0; i < t.alternativeCount(); ++i) {
            auto alternative = nested(t.alternativeType(i));
            if (alternative.encounteredError())
                return alternative;
            result.m_children.push_back(
                ::lo6rs::detail::take_fresh_success(std::move(alternative)));
        }
        return result;
    }
    case TypeKind::ASSOCIATIVE: {
        auto key = nested(t.keyType());
        if (key.encounteredError())
            return key;
        auto value = nested(t.mappedType());
        if (value.encounteredError())
            return value;
        return CBinaryTypeLayout{"map",
                                 {},
                                 {::lo6rs::detail::take_fresh_success(std::move(key)),
                                  ::lo6rs::detail::take_fresh_success(std::move(value))}};
    }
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
            auto member = nested(m.m_pType.get());
            if (member.encounteredError())
                return member;
            result.m_children.push_back({"member",
                                         {std::string(m.m_name.m_programmatic),
                                          std::to_string(m.m_offset), std::to_string(m.m_width)},
                                         {::lo6rs::detail::take_fresh_success(std::move(member))}});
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
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                       "unclassified object reference type"));
            }
            auto name = detail::graph_class_name_impl(*class_ptr, c, ctx);
            if (name.encounteredError())
                return Result::propagateFailure(name);
            return CBinaryTypeLayout{"object-reference",
                                     {std::string(name.value()->m_programmatic), kind,
                                      t.nullable() ? "nullable" : "nonnull",
                                      t.pointeeConst() ? "const" : "mutable"},
                                     {}};
        }
        // A native pointer has no standard persistent representation.
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "native pointer requires a consumer binary type description"));
    }
    case TypeKind::OBJECT:
        if (auto class_ptr = t.referencedClass()) {
            auto name = detail::graph_class_name_impl(*class_ptr, c, ctx);
            if (name.encounteredError())
                return Result::propagateFailure(name);
            if (detail::context_execution(c).m_pBinaryInlineBodies &&
                detail::context_execution(c).m_pBinaryInlineBodies->usesSchemaDescriptions()) {
                if (!detail::context_execution(c).m_pBinaryDocument)
                    LO6RS_FAIL(ctx,
                               CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                      "dictionary embedded schema requires a document session"));
                const auto description =
                    detail::context_execution(c).m_pBinaryDocument->inlineClassDescriptionImpl(
                        *class_ptr, c, ctx);
                if (description.encounteredError())
                    return Result::propagateFailure(description);
                if (*description.value())
                    return CBinaryTypeLayout{
                        "bounded-record",
                        {std::string(name.value()->m_programmatic), "uint32-le-byte-count"},
                        {**description.value()}};
            }
            return CBinaryTypeLayout{"object", {std::string(name.value()->m_programmatic)}, {}};
        }
        break;
    case TypeKind::LIST_ITEM:
        if (auto list_ptr = t.targetList(c))
            return CBinaryTypeLayout{"resource-name",
                                     {std::string(list_ptr->name().m_programmatic),
                                      t.nullable() ? "nullable" : "nonnull"},
                                     {}};
        break;
    case TypeKind::BLOB:
        if (n == ilcpl::type_id<CByteBuffer>())
            return CBinaryTypeLayout{"bytes", {}, {}};
        break;
    default:
        break;
    }
    if (n == ilcpl::type_id<localization::CLocalizedString>())
        return CBinaryTypeLayout{"localized-string", {}, {}};
    if (n == ilcpl::type_id<std::string>() || n == ilcpl::type_id<memory::String>() ||
        n == ilcpl::type_id<std::pmr::string>())
        return CBinaryTypeLayout{"string", {}, {}};
    if (n == ilcpl::type_id<CString>())
        return CBinaryTypeLayout{"cstring", {t.nullable() ? "nullable" : "nonnull"}, {}};
    if (n == ilcpl::type_id<bool>())
        return CBinaryTypeLayout{"bool", {}, {}};
    if (n == ilcpl::type_id<float>())
        return CBinaryTypeLayout{"float", {"ieee754", "32"}, {}};
    if (n == ilcpl::type_id<double>())
        return CBinaryTypeLayout{"float", {"ieee754", "64"}, {}};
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
    LO6RS_FAIL(ctx,
               CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                      "no stable binary description for property type; configure describe_type"));
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline CBinaryTypeLayout describe(const CType& t, const CBinaryConfiguration& f, const CContext& c,
                                  std::size_t depth) {
    CCallStackDebugContext ctx;
    return detail::legacy_result_value(describeImpl(t, f, c, depth, ctx));
}
#endif

} // namespace lo6rs::serialization::binary_detail
