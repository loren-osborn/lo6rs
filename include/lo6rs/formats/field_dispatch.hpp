/** @file
 * @brief Result-native erased object-field framing and preserved-layout dispatch.
 */
#pragma once
#include <lo6rs/formats/descriptor.hpp>
#include <lo6rs/formats/text_fields.hpp>
#include <lo6rs/formats/binary.hpp>

namespace lo6rs::serialization {
struct CText;
struct CLegacyText;
namespace detail {
// Binary/Wire fields have no physical delimiters. This does not validate
// stream payloads or publish values; those are the consumer's responsibility.
struct CPackedFieldGrammar {
    static CResult<std::monostate> write(std::ostream&, const CContext&, CCallStackDebugContext&) {
        return std::monostate{};
    }
    static CResult<std::monostate> read(std::istream&, const CContext&, CCallStackDebugContext&) {
        return std::monostate{};
    }
    static CResult<std::monostate> fieldWrite(std::ostream&, std::string_view, const CContext&,
                                              CCallStackDebugContext&) {
        return std::monostate{};
    }
    static CResult<std::monostate> fieldRead(std::istream&, std::string_view, const CContext&,
                                             CCallStackDebugContext&) {
        return std::monostate{};
    }
};
template <class F>
concept NativeFieldFormat = std::same_as<F, CText> || std::same_as<F, CLegacyText> ||
                            std::same_as<F, CBinary> || std::same_as<F, CWire>;
template <class F>
    requires NativeFieldFormat<F>
const CFieldResultCodec& native_field_result_codec() {
    if constexpr (std::same_as<F, CText> || std::same_as<F, CLegacyText>) {
        using G = CNativeTextFields<std::same_as<F, CLegacyText>>;
        static const CNamedFieldResultLayoutCodec layout{
            &G::readSpace,   &G::layoutBegin,
            &G::layoutField, &G::layoutFieldEnd,
            &G::layoutEnd,   std::same_as<F, CText> ? &G::layoutNewField : nullptr};
        static const CFieldResultCodec codec{&G::beginWrite,    &G::endWrite,     &G::fieldWrite,
                                             &G::fieldEndWrite, &G::beginRead,    &G::endRead,
                                             &G::fieldRead,     &G::fieldEndRead, &G::nextHeader,
                                             &G::writeHeader,   &layout,          &G::nextField};
        return codec;
    } else {
        using G = CPackedFieldGrammar;
        static const CFieldResultCodec codec{&G::write, &G::write, &G::fieldWrite, &G::write,
                                             &G::read,  &G::read,  &G::fieldRead,  &G::read};
        return codec;
    }
}
// Required framing callbacks must be installed together, and remain valid
// for the descriptor lifetime. No implicit fallback to legacy grammar.
inline CResult<std::monostate> object_begin_write_impl(std::ostream& out, const CFormat& f,
                                                       const CContext& c,
                                                       CCallStackDebugContext& ctx) {
    if (!f.m_pResultFields)
        LO6RS_FAIL(ctx, CError("format has no result-native field grammar"));
    return f.m_pResultFields->m_pBeginWrite(out, c, ctx);
}
inline CResult<std::monostate> object_end_write_impl(std::ostream& out, const CFormat& f,
                                                     const CContext& c,
                                                     CCallStackDebugContext& ctx) {
    if (!f.m_pResultFields)
        LO6RS_FAIL(ctx, CError("format has no result-native field grammar"));
    return f.m_pResultFields->m_pEndWrite(out, c, ctx);
}
inline CResult<std::monostate> object_field_write_impl(std::ostream& out, const CFormat& f,
                                                       std::string_view name, const CContext& c,
                                                       CCallStackDebugContext& ctx) {
    if (!f.m_pResultFields)
        LO6RS_FAIL(ctx, CError("format has no result-native field grammar"));
    return f.m_pResultFields->m_pFieldWrite(out, name, c, ctx);
}
inline CResult<std::monostate> object_field_end_write_impl(std::ostream& out, const CFormat& f,
                                                           const CContext& c,
                                                           CCallStackDebugContext& ctx) {
    if (!f.m_pResultFields)
        LO6RS_FAIL(ctx, CError("format has no result-native field grammar"));
    return f.m_pResultFields->m_pFieldEndWrite(out, c, ctx);
}
inline CResult<std::monostate> object_begin_read_impl(std::istream& in, const CFormat& f,
                                                      const CContext& c,
                                                      CCallStackDebugContext& ctx) {
    if (!f.m_pResultFields)
        LO6RS_FAIL(ctx, CError("format has no result-native field grammar"));
    return f.m_pResultFields->m_pBeginRead(in, c, ctx);
}
inline CResult<std::monostate> object_end_read_impl(std::istream& in, const CFormat& f,
                                                    const CContext& c,
                                                    CCallStackDebugContext& ctx) {
    if (!f.m_pResultFields)
        LO6RS_FAIL(ctx, CError("format has no result-native field grammar"));
    return f.m_pResultFields->m_pEndRead(in, c, ctx);
}
inline CResult<std::monostate> object_field_read_impl(std::istream& in, const CFormat& f,
                                                      std::string_view name, const CContext& c,
                                                      CCallStackDebugContext& ctx) {
    if (!f.m_pResultFields)
        LO6RS_FAIL(ctx, CError("format has no result-native field grammar"));
    return f.m_pResultFields->m_pFieldRead(in, name, c, ctx);
}
inline CResult<std::monostate> object_field_end_read_impl(std::istream& in, const CFormat& f,
                                                          const CContext& c,
                                                          CCallStackDebugContext& ctx) {
    if (!f.m_pResultFields)
        LO6RS_FAIL(ctx, CError("format has no result-native field grammar"));
    return f.m_pResultFields->m_pFieldEndRead(in, c, ctx);
}
inline CResult<std::optional<CFieldHeader>> object_next_header_impl(std::istream& in,
                                                                    const CFormat& f,
                                                                    const CContext& c,
                                                                    CCallStackDebugContext& ctx) {
    if (!f.m_pResultFields || !f.m_pResultFields->m_pNextHeader)
        LO6RS_FAIL(ctx, CError("format has no result-native named field grammar"));
    return f.m_pResultFields->m_pNextHeader(in, c, ctx);
}
inline CResult<std::optional<std::string>> object_next_field_impl(std::istream& in,
                                                                  const CFormat& f,
                                                                  const CContext& c,
                                                                  CCallStackDebugContext& ctx) {
    using Result = CResult<std::optional<std::string>>;
    if (f.m_pResultFields && f.m_pResultFields->m_pNextField)
        return f.m_pResultFields->m_pNextField(in, c, ctx);
    auto header = object_next_header_impl(in, f, c, ctx);
    if (header.encounteredError())
        return Result::propagateFailure(header);
    if (!header.value())
        return std::optional<std::string>{};
    return std::optional<std::string>{header.value()->m_key};
}
inline CResult<std::monostate> object_preserved_header_impl(std::ostream& out, const CFormat& f,
                                                            std::string_view name,
                                                            std::string_view spelling,
                                                            const CContext& c,
                                                            CCallStackDebugContext& ctx) {
    if (!f.m_pResultFields || !f.m_pResultFields->m_pPreservedHeader)
        LO6RS_FAIL(ctx, CError("format has no result-native preserved field grammar"));
    return f.m_pResultFields->m_pPreservedHeader(out, name, spelling, c, ctx);
}
} // namespace detail
} // namespace lo6rs::serialization
