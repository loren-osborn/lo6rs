#pragma once
#include <lo6rs/reflection/enumeration.hpp>
#include <lo6rs/static_enum_labels.hpp>

namespace lo6rs {
// Reuse the ordinary semantic enum descriptor rather than introduce a second
// serialization/editor representation. The descriptor owns its label strings.
template <class E, std::size_t N>
TypedType<E> enum_type(const CStaticEnumLabels<E, N>& labels,
                       std::type_identity_t<std::optional<E>> initial = {}) {
    std::vector<std::pair<E, CName>> values;
    values.reserve(N);
    for (auto& e : labels)
        values.emplace_back(e.m_value,
                            CName{std::string(e.m_programmatic), std::string(e.m_human)});
    return enum_type<E>(std::move(values), initial);
}
} // namespace lo6rs
