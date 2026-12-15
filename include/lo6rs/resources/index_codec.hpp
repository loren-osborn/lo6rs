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
    static constexpr bool CUSTOM_WRITE =
        requires(std::ostream& out, const CListBase& list, std::string_view name,
                 const CContext& c) { F::resourceNameWrite(out, list, name, c); };
    static constexpr bool CUSTOM_READ =
        requires(std::istream& in, const CListBase& list, const CContext& c) {
            { F::resourceNameRead(in, list, c) } -> std::convertible_to<std::string>;
        };
    static_assert(CUSTOM_WRITE == CUSTOM_READ, "resource name mapping requires paired hooks");
    static bool useHumanName(const CContext& c) {
        if constexpr (requires { A().findCanonicalId(std::string_view{}); })
            return !c.policy().m_bLegacyResourceNameDomain || F::HUMAN_READABLE;
        else
            return !CUSTOM_WRITE && F::HUMAN_READABLE; // class descriptors keep dual names
    }
    using Catalog = typename Ref::CatalogType;
    static void write(std::ostream& s, const Ref& r, const CContext& c) {
        auto catalog_ptr = c.catalog<Catalog>();
        if (c.knowledge().m_pAssetContext && r &&
            &r.catalog() != (catalog_ptr ? catalog_ptr.get() : &A()))
            throw CLegacyException("resource belongs to a different asset catalog");
        std::string n;
        if (r) {
            auto& name = r.name();
            n = useHumanName(c) ? name.m_human : name.m_programmatic;
        } else if constexpr (!N)
            throw CLegacyException("empty nonnullable resource reference");
        if constexpr (CUSTOM_WRITE) {
            if (n.size() > c.limits().m_maxString)
                throw CLegacyException("resource name limit exceeded");
            F::resourceNameWrite(s, catalog_ptr ? *catalog_ptr : r.catalog(), n, c);
            if (!s)
                throw CLegacyException("resource reference write failed");
        } else if constexpr (std::same_as<F, CBinary>) {
            if (detail::context_execution(c).m_pBinaryDocument)
                detail::context_execution(c).m_pBinaryDocument->writeResourceName(
                    s, (catalog_ptr ? *catalog_ptr : r.catalog()).name().m_programmatic, n, c);
            else
                CCodec<std::string, F>::write(s, n, c);
        } else
            CCodec<std::string, F>::write(s, n, c);
    }
    static Ref read(std::istream& s, const CContext& c) {
        auto catalog_ptr = c.catalog<Catalog>();
        std::string n;
        if constexpr (CUSTOM_READ) {
            n = F::resourceNameRead(s, catalog_ptr ? *catalog_ptr : A(), c);
            if (!s || n.size() > c.limits().m_maxString)
                throw CLegacyException("resource reference read failed or name limit exceeded");
        } else if constexpr (std::same_as<F, CBinary>) {
            n = detail::context_execution(c).m_pBinaryDocument
                    ? detail::context_execution(c).m_pBinaryDocument->readResourceName(
                          s, (catalog_ptr ? *catalog_ptr : A()).name().m_programmatic, c)
                    : CCodec<std::string, F>::read(s, c);
        } else
            n = CCodec<std::string, F>::read(s, c);
        if (n.empty()) {
            if constexpr (!N)
                throw CLegacyException("empty nonnullable resource reference");
            else
                return Ref(resources::NULL_RESOURCE_INDEX, std::move(catalog_ptr));
        }
        auto index = (catalog_ptr ? *catalog_ptr : A()).findId(n, useHumanName(c));
        return Ref(index, std::move(catalog_ptr));
    }
};
} // namespace lo6rs::serialization
