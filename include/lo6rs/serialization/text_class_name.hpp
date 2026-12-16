/** @file
 * @brief Optional, exact class identification for definite-type Text values.
 */
#pragma once
#include <lo6rs/formats/text_names.hpp>
#include <lo6rs/serialization/field_selection.hpp>

namespace lo6rs::serialization {
/// Enclosing-context policy, not part of the class body layout. An explicit
/// alias denotes only the expected class in this definite-type context; it
/// is not automatically a globally registered factory name. Readers accept
/// the canonical programmatic name, the configured alias, or omission.
struct CTextKnownClassName {
    std::string m_alias;
    bool m_bEmit = false;

    CResult<std::monostate> readImpl(std::istream& in, const CClassInfo& expected,
                                     const CContext& c, CCallStackDebugContext& ctx) const {
        if (c.hasRepresentationServices())
            LO6RS_FAIL(ctx, CError("class name envelope requires native Text grammar"));
        auto name = detail::read_text_name<false>(in, c.limits().m_maxString, ctx);
        if (name.encounteredError())
            return CResult<std::monostate>::propagateFailure(name);
        if (name.value() && std::string_view(*name.value()) != expected.name().m_programmatic &&
            (m_alias.empty() || *name.value() != m_alias))
            LO6RS_FAIL(ctx, CError("embedded Text class name mismatch"));
        return std::monostate{};
    }
    CResult<std::monostate> writeImpl(std::ostream& out, const CClassInfo& expected,
                                      const CContext& c, CCallStackDebugContext& ctx) const {
        if (c.hasRepresentationServices())
            LO6RS_FAIL(ctx, CError("class name envelope requires native Text grammar"));
        if (m_bEmit)
            return detail::write_text_name_impl(
                out,
                m_alias.empty() ? std::string_view(expected.name().m_programmatic)
                                : std::string_view(m_alias),
                c.limits().m_maxString, ctx);
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void read(std::istream& in, const CClassInfo& expected, const CContext& c) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(readImpl(in, expected, c, ctx));
    }
    /// @exceptionsonly
    void write(std::ostream& out, const CClassInfo& expected, const CContext& c) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(writeImpl(out, expected, c, ctx));
    }
#endif
};
} // namespace lo6rs::serialization
