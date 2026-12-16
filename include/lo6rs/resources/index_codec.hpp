/** @file
 * @brief Named resource reference encoding and custom format hooks.
 */
#pragma once
#include <lo6rs/resources/index.hpp>
#include <lo6rs/resources/detail/operations.hpp>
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
    static constexpr bool NATIVE_CATALOG = [] {
        if constexpr (requires { Catalog::RESULT_NATIVE_NAMES_AND_RETENTION; })
            return Catalog::RESULT_NATIVE_NAMES_AND_RETENTION;
        return false;
    }();
    static bool supportsCheckedCodec(const CContext& c) noexcept {
        if constexpr (!NATIVE_CATALOG || !native_scalar_format<F> || CUSTOM_WRITE)
            return false;
        if constexpr (std::same_as<F, CBinary>) {
            const auto* document_ptr = detail::context_execution(c).m_pBinaryDocument;
            return !document_ptr || document_ptr->supportsResultResourceNames();
        }
        return true;
    }
    // Explicit checked entry points: do not advertise raw collection result
    // dispatch until the owning collection's retention/copy contract migrates.
    static CResult<std::monostate> writeChecked(std::ostream& s, const Ref& r, const CContext& c,
                                                CCallStackDebugContext& ctx) {
        if (!supportsCheckedCodec(c))
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "resource codec not migrated"));
        auto catalog_ptr = c.catalog<Catalog>();
        if (c.knowledge().m_pAssetContext && r &&
            &r.catalog() != (catalog_ptr ? catalog_ptr.get() : &A()))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                   "resource belongs to a different asset catalog"));
        std::string name;
        if (r) {
            const auto named = r.catalog().itemNameImpl(r.index(), ctx);
            if (named.encounteredError())
                return CResult<std::monostate>::propagateFailure(named);
            name = useHumanName(c) ? named.value()->m_human : named.value()->m_programmatic;
        } else if constexpr (!N)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                   "empty nonnullable resource reference"));
        if constexpr (std::same_as<F, CBinary>)
            if (auto* document_ptr = detail::context_execution(c).m_pBinaryDocument)
                return document_ptr->writeResourceNameImpl(
                    s, (catalog_ptr ? *catalog_ptr : r.catalog()).name().m_programmatic, name, c,
                    ctx);
        return detail::write_native_string_result(s, name, ilcpl::type_id<F>(), c, ctx);
    }
    static CResult<Ref> readChecked(std::istream& s, const CContext& c,
                                    CCallStackDebugContext& ctx) {
        if (!supportsCheckedCodec(c))
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "resource codec not migrated"));
        auto catalog_ptr = c.catalog<Catalog>();
        auto decoded = [&] {
            if constexpr (std::same_as<F, CBinary>)
                if (auto* document_ptr = detail::context_execution(c).m_pBinaryDocument)
                    return document_ptr->readResourceNameImpl(
                        s, (catalog_ptr ? *catalog_ptr : A()).name().m_programmatic, c, ctx);
            return detail::read_native_string_result(s, std::string{}, ilcpl::type_id<F>(), c, ctx);
        }();
        if (decoded.encounteredError())
            return CResult<Ref>::propagateFailure(decoded);
        if (decoded.value().empty()) {
            if constexpr (!N)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                       "empty nonnullable resource reference"));
            else
                return Ref::createImpl(resources::NULL_RESOURCE_INDEX, std::move(catalog_ptr), ctx);
        }
        const auto index =
            (catalog_ptr ? *catalog_ptr : A()).findIdImpl(decoded.value(), useHumanName(c), ctx);
        if (index.encounteredError())
            return CResult<Ref>::propagateFailure(index);
        return Ref::createImpl(index.value(), std::move(catalog_ptr), ctx);
    }
    static void write(std::ostream& s, const Ref& r, const CContext& c) {
        if (supportsCheckedCodec(c)) {
            CCallStackDebugContext ctx;
            (void)resources::catalog_detail::legacy_retention_result(writeChecked(s, r, c, ctx));
            return;
        }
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
        if (supportsCheckedCodec(c)) {
            CCallStackDebugContext ctx;
            return resources::catalog_detail::legacy_retention_result(readChecked(s, c, ctx));
        }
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
