/** @file
 * @brief Named resource reference encoding and custom format hooks.
 */
#pragma once
#include <lo6rs/resources/index.hpp>
#include <lo6rs/formats/value_codecs.hpp>
#include <lo6rs/formats/binary.hpp>

namespace lo6rs::serialization {
template <auto A, bool N, class O, class F> struct CCodec<resources::CResourceIndex<A, N, O>, F> {
    using Ref = resources::CResourceIndex<A, N, O>;
    static constexpr bool custom_write =
        requires(std::ostream& out, const CListBase& list, std::string_view name,
                 const CContext& c) { F::resource_name_write(out, list, name, c); };
    static constexpr bool custom_read =
        requires(std::istream& in, const CListBase& list, const CContext& c) {
            { F::resource_name_read(in, list, c) } -> std::convertible_to<std::string>;
        };
    static_assert(custom_write == custom_read, "resource name mapping requires paired hooks");
    static bool useHumanName(const CContext& c) {
        if constexpr (requires { A().findCanonicalId(std::string_view{}); })
            return !c.m_legacyResourceNameDomain || F::human_readable;
        else
            return !custom_write && F::human_readable; // class descriptors keep dual names
    }
    static void write(std::ostream& s, const Ref& r, const CContext& c) {
        std::string n;
        if (r) {
            auto& name = r.name();
            n = useHumanName(c) ? name.m_human : name.m_programmatic;
        } else if constexpr (!N)
            throw CError("empty nonnullable resource reference");
        if constexpr (custom_write) {
            if (n.size() > c.m_maxString)
                throw CError("resource name limit exceeded");
            F::resource_name_write(s, A(), n, c);
            if (!s)
                throw CError("resource reference write failed");
        } else if constexpr (std::same_as<F, CBinary>) {
            if (c.m_pBinaryDocument)
                c.m_pBinaryDocument->write_string(s, n, c, BinaryStringRole::RESOURCE_NAME);
            else
                CCodec<std::string, F>::write(s, n, c);
        } else
            CCodec<std::string, F>::write(s, n, c);
    }
    static Ref read(std::istream& s, const CContext& c) {
        std::string n;
        if constexpr (custom_read) {
            n = F::resource_name_read(s, A(), c);
            if (!s || n.size() > c.m_maxString)
                throw CError("resource reference read failed or name limit exceeded");
        } else if constexpr (std::same_as<F, CBinary>) {
            n = c.m_pBinaryDocument
                    ? c.m_pBinaryDocument->read_string(s, c, BinaryStringRole::RESOURCE_NAME)
                    : CCodec<std::string, F>::read(s, c);
        } else
            n = CCodec<std::string, F>::read(s, c);
        if (n.empty()) {
            if constexpr (!N)
                throw CError("empty nonnullable resource reference");
            else
                return Ref(resources::null_resource_index);
        }
        return Ref(A().findId(n, useHumanName(c)));
    }
};
} // namespace lo6rs::serialization
