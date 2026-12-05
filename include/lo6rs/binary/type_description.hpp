/** @file
 * @brief Translate reflected semantic types into stable Binary schema descriptions.
 */
#pragma once
#include <lo6rs/binary/configuration.hpp>
#include <lo6rs/detail/class_names.hpp>
#include <lo6rs/lists.hpp>
#include <lo6rs/cstring.hpp>
#include <lo6rs/image.hpp>
#include <lo6rs/bitfield.hpp>

namespace lo6rs::serialization::binary_detail {
inline std::string class_name(const CClassInfo& cls, const Context& c) {
    return std::string(detail::graph_class_name(cls, c).programmatic);
}
inline CBinaryTypeLayout describe(const CType& t, const CBinaryConfiguration& f, const Context& c,
                                 std::size_t depth) {
    if (!depth)
        throw Error("binary type description depth exceeded");
    if (f.describe_type)
        if (auto custom = f.describe_type(t))
            return std::move(*custom);
    auto nested = [&](const CType* p) {
        if (!p)
            throw Error("incomplete binary type descriptor");
        return describe(*p, f, c, depth - 1);
    };
    auto child = [&](std::string tag, const CType* p) {
        return CBinaryTypeLayout{std::move(tag), {}, {nested(p)}};
    };
    auto n = t.native_type();
    switch (t.kind()) {
    case TypeKind::ARRAY: {
        auto extent = t.fixed_extent();
        if (!extent)
            throw Error("array requires an explicit binary extent");
        return {"array", {std::to_string(*extent)}, {nested(t.element_type())}};
    }
    case TypeKind::SEQUENCE:
        return child("sequence", t.element_type());
    case TypeKind::OPTIONAL:
        return child("optional", t.element_type());
    case TypeKind::ASSOCIATIVE:
        return {"map", {}, {nested(t.key_type()), nested(t.mapped_type())}};
    case TypeKind::ENUMERATION: {
        CBinaryTypeLayout result{"named-enum", {}, {}};
        for (auto& name : t.choices())
            result.settings.emplace_back(name.programmatic);
        std::sort(result.settings.begin(), result.settings.end());
        return result;
    }
    case TypeKind::BITFIELD: {
        CBinaryTypeLayout result{"bitfield", {std::to_string(t.size() * 8)}, {}};
        for (auto& m : t.bitfield_members()) {
            result.children.push_back({"member",
                                       {std::string(m.name.programmatic), std::to_string(m.offset),
                                        std::to_string(m.width)},
                                       {nested(m.type.get())}});
        }
        return result;
    }
    case TypeKind::POINTER: {
        if (auto cls = t.referenced_class()) {
            std::string kind;
            switch (t.object_reference_kind()) {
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
                throw Error("unclassified object reference type");
            }
            return {"object-reference",
                    {class_name(*cls, c), kind, t.nullable() ? "nullable" : "nonnull",
                     t.pointee_const() ? "const" : "mutable"},
                    {}};
        }
        // A native pointer has no standard persistent representation.
        throw Error("native pointer requires a consumer binary type description");
    }
    case TypeKind::OBJECT:
        if (auto cls = t.referenced_class())
            return {"object", {class_name(*cls, c)}, {}};
        break;
    case TypeKind::LIST_ITEM:
        if (auto list = t.target_list())
            return {"resource-name",
                    {std::string(list->name().programmatic), t.nullable() ? "nullable" : "nonnull"},
                    {}};
        break;
    case TypeKind::BLOB:
        if (n == typeid(CByteBuffer))
            return {"bytes", {}, {}};
        break;
    case TypeKind::IMAGE:
        if (n == typeid(Image))
            return {"image-v1", {}, {}};
        break;
    default:
        break;
    }
    if (n == typeid(std::string) || n == typeid(memory::String) || n == typeid(std::pmr::string))
        return {"string", {}, {}};
    if (n == typeid(CString))
        return {"cstring", {t.nullable() ? "nullable" : "nonnull"}, {}};
    if (n == typeid(bool))
        return {"bool", {}, {}};
    if (n == typeid(float))
        return {"float", {"ieee754", "32"}, {}};
    if (n == typeid(double))
        return {"float", {"ieee754", "64"}, {}};
    // Identify physical signedness and width without writing native RTTI names.
    auto integer = [&]<class T>() -> std::optional<CBinaryTypeLayout> {
        if (n != typeid(T))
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
    throw Error("no stable binary description for property type; configure describe_type");
}

} // namespace lo6rs::serialization::binary_detail
