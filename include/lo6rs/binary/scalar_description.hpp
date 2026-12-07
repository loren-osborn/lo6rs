/** @file
 * @brief Reconstruct safe primitive descriptors from a proven Binary source layout.
 */
#pragma once
#include <lo6rs/binary/type_description.hpp>
#include <lo6rs/reflection/scalar_types.hpp>

namespace lo6rs::serialization::binary_detail {
// Only standard, reference-independent primitive layouts are admitted. Do not
// infer an integer width, signedness or string encoding from payload length.
inline TypePtr scalar_descriptor(const CBinaryTypeLayout& layout) {
    if (!layout.m_children.empty())
        return {};
    auto candidate = [&]<class T>() -> TypePtr {
        if constexpr (FullySerializable<T>) {
            if constexpr (std::same_as<T, bool>)
                return boolean_type();
            else if constexpr (std::same_as<T, std::string>)
                return string_type();
            else if constexpr (std::integral<T>)
                return integer_type<T>();
            else
                return float_type<T>();
        } else
            return {};
    };
    if (layout.m_tag == "bool" && layout.m_settings.empty())
        return candidate.template operator()<bool>();
    if (layout.m_tag == "string" && layout.m_settings.empty())
        return candidate.template operator()<std::string>();
    if (layout.m_tag == "float" && layout.m_settings.size() == 2 &&
        layout.m_settings[0] == "ieee754") {
        if (layout.m_settings[1] == "32")
            return candidate.template operator()<float>();
        if (layout.m_settings[1] == "64")
            return candidate.template operator()<double>();
    }
    if (layout.m_tag == "integer" && layout.m_settings.size() == 2) {
        const auto& sign = layout.m_settings[0];
        const auto& width = layout.m_settings[1];
        if (sign == "signed") {
            if (width == "8")
                return candidate.template operator()<std::int8_t>();
            if (width == "16")
                return candidate.template operator()<std::int16_t>();
            if (width == "32")
                return candidate.template operator()<std::int32_t>();
            if (width == "64")
                return candidate.template operator()<std::int64_t>();
        }
        if (sign == "unsigned") {
            if (width == "8")
                return candidate.template operator()<std::uint8_t>();
            if (width == "16")
                return candidate.template operator()<std::uint16_t>();
            if (width == "32")
                return candidate.template operator()<std::uint32_t>();
            if (width == "64")
                return candidate.template operator()<std::uint64_t>();
        }
    }
    return {};
}
} // namespace lo6rs::serialization::binary_detail
