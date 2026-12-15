/** @file
 * @brief Opaque field parsing, independent value evidence and typed edit staging.
 */
#pragma once
#include <lo6rs/formats/numbers.hpp>
#include <lo6rs/formats/generic_dispatch.hpp>
#include <lo6rs/fallback_value.hpp>
#include <lo6rs/formats/registry.hpp>

namespace lo6rs::serialization {
// Common opaque-field operations for editors and scripting. The originating
// codec, not a guessed native type, determines the representation.
inline const CFormat& generic_format(std::string_view id) {
    for (auto f_ptr : formats())
        if (f_ptr->m_id == id && f_ptr->m_pReadGeneric && f_ptr->m_pWriteGeneric)
            return *f_ptr;
    throw CLegacyException("generic fields unavailable for format");
}
// Stateful independent formats must explicitly identify the physical context
// on which opaque data depends. A constant key is valid if the format proves
// its opaque bytes are independent of its state.
inline std::optional<memory::String> opaque_context_key(const CFormat& f, const CContext& c) {
    if (!f.m_pOpaqueContextKey) {
        if (c.formatState().has_value())
            throw CLegacyException("stateful format has no opaque context identity");
        return std::nullopt;
    }
    auto key = f.m_pOpaqueContextKey(c);
    if (key.size() > c.limits().m_maxString || key.size() > c.limits().m_maxGraphBytes)
        throw CLegacyException("opaque context identity limit exceeded");
    return memory::String(key);
}
inline void require_opaque_context(const CGenericData& data, const CFormat& f, const CContext& c) {
    if (data.m_format != f.m_id || data.m_opaqueContext != opaque_context_key(f, c))
        throw CLegacyException("opaque data requires its originating format and physical context");
}
inline CGenericValue parse_generic_value(std::string_view value, const CFormat& f,
                                         const CContext& c = {}) {
    detail::check_format(f);
    if (f.m_pResultGeneric && f.m_pResultFields) {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(detail::parse_generic_value_impl(value, f, c, ctx));
    }
    if (!f.m_pReadGeneric || !f.m_pWriteGeneric)
        throw CLegacyException("generic fields unavailable for format");
    if (value.size() > c.limits().m_maxString)
        throw CLegacyException("opaque value byte limit exceeded");
    std::ostringstream framed;
    framed << value;
    f.m_pFieldEndWrite(framed);
    std::istringstream in(framed.str());
    auto next = f.m_pReadGeneric(in, c);
    f.m_pFieldEndRead(in);
    in >> std::ws;
    if (in.peek() != EOF)
        throw CLegacyException("trailing generic value input");
    return next;
}
namespace detail {
// Value-only probing must not expose graph identities or invoke class loaders.
inline CContext value_probe_context(const CContext& c) {
    CContext probe;
    probe.limits().m_maxString = c.limits().m_maxString;
    probe.limits().m_maxCollection = c.limits().m_maxCollection;
    probe.limits().m_maxDepth = c.limits().m_maxDepth;
    probe.limits().m_maxGraphBytes = c.limits().m_maxGraphBytes;
    probe.limits().m_maxBlobBytes = c.limits().m_maxBlobBytes;
    probe.identityEncoding() = c.identityEncoding();
    probe.formatState() = c.formatState();
    return probe;
}
inline memory::any decode_generic_candidate(const CType& type, const CGenericValue& sample,
                                            const CFormat& f, const CContext& probe) {
    if (!f.m_pCompleteGenericValue)
        throw CLegacyException("format cannot decode opaque values independently");
    std::istringstream in(sample.render());
    auto value = type.readDefault(in, f, probe);
    type.validateBoxed(value);
    if (!f.m_pCompleteGenericValue(in))
        throw CLegacyException("incomplete candidate decoding");
    return value;
}
/// Bound newly encoded evidence independently of retained opaque input.
/// Both inference witnesses and typed edits use the linked allocation provider.
class CEvidenceOutput final : public std::streambuf {
    memory::String m_bytes;
    std::size_t m_limit;

protected:
    int_type overflow(int_type ch) override {
        if (!traits_type::eq_int_type(ch, traits_type::eof())) {
            if (m_bytes.size() == m_limit)
                throw CLegacyException("encoded evidence byte limit exceeded");
            m_bytes.push_back(traits_type::to_char_type(ch));
        }
        return traits_type::not_eof(ch);
    }
    std::streamsize xsputn(const char* data_ptr, std::streamsize n) override {
        if (n < 0 || static_cast<std::size_t>(n) > m_limit - m_bytes.size())
            throw CLegacyException("encoded evidence byte limit exceeded");
        m_bytes.append(data_ptr, static_cast<std::size_t>(n));
        return n;
    }

public:
    explicit CEvidenceOutput(std::size_t limit) : m_limit(limit) {}
    memory::String take() && {
        return std::move(m_bytes);
    }
};
enum class EvidenceSpelling { ORDINARY, EXACT_NUMERIC };
/// Produce a complete value representation or throw, never a partial proof.
inline memory::String encode_value_evidence(const CRuntimeValue& value, const CFormat& f,
                                            const CContext& probe, EvidenceSpelling spelling) {
    CEvidenceOutput buffer(std::min(probe.limits().m_maxString, probe.limits().m_maxGraphBytes));
    std::ostream out(&buffer);
    out.exceptions(std::ios::badbit); // propagate allocation failures and bound errors
    if (spelling == EvidenceSpelling::EXACT_NUMERIC &&
        (f.m_type == ilcpl::type_id<CText>() || f.m_type == ilcpl::type_id<CLegacyText>()))
        out.iword(exact_numeric_evidence_slot()) = 1;
    value.type().write(out, value.address(), f, probe);
    if (!out)
        throw CLegacyException("value evidence write failed");
    return std::move(buffer).take();
}
inline bool candidate_matches(const CRuntimeValue& value, const CGenericValue& sample,
                              const CFormat& f, const CContext& probe) {
    auto witness = encode_value_evidence(value, f, probe, EvidenceSpelling::EXACT_NUMERIC);
    auto original = sample.render();
    return f.m_pCandidateValueEquivalent &&
           f.m_pCandidateValueEquivalent(value, original, witness, probe);
}
} // namespace detail
/** Stage a typed edit through the originating codec without changing the input.
 * The encoded value (excluding field framing) must fit both byte budgets.
 * Decode the actual emitted representation so lossy codecs cannot leave stale
 * typed state. Neither the typed value nor opaque bytes are published on failure.
 */
inline CGenericProperty edited_promoted_property(const CGenericProperty& field, const CFormat& f,
                                                 const memory::any& value, const CContext& c = {}) {
    detail::check_format(f);
    if (!field.m_pPromoted || !f.m_pCompleteGenericValue || !f.m_pReadGeneric || !f.m_pWriteGeneric)
        throw std::invalid_argument("property has no promoted value for this format");
    auto probe = detail::value_probe_context(c);
    auto type_ptr = field.m_pPromoted->descriptor();
    CRuntimeValue requested(type_ptr, value);
    auto encoded =
        detail::encode_value_evidence(requested, f, probe, detail::EvidenceSpelling::ORDINARY);
    auto captured = parse_generic_value(encoded, f, probe);
    auto decoded = detail::decode_generic_candidate(*type_ptr, captured, f, probe);
    auto next = field;
    next.m_pPromoted = memory::make_shared<CFallbackValue>(type_ptr, decoded);
    next.m_value = std::move(captured);
    return next;
}
/// Stage an edit to a recovered field, including typed Binary fields whose
/// physical dictionary is owned by their document, not by the editor.
inline CGenericProperty edited_promoted_property(const CGenericProperty& field,
                                                 const CGenericData& data, const memory::any& value,
                                                 const CContext& c = {}) {
    if (!field.m_bTypedBinary) {
        const auto& format = generic_format(data.m_format);
        require_opaque_context(data, format, c);
        return edited_promoted_property(field, format, value, c);
    }
    if (!field.m_pPromoted || !data.m_pStreamProvenance ||
        field.m_value.m_kind != CGenericValue::Kind::FRAGMENT || !field.m_value.m_children.empty())
        throw CLegacyException("typed binary edit requires retained document provenance");
    auto type_ptr = field.m_pPromoted->descriptor();
    CRuntimeValue requested(type_ptr, value);
    // Independently encode the scalar to enforce the editor's byte limits.
    // The document writer will re-encode it using the original layout and
    // current dictionary. Never treat these independent bytes as dictionary IDs.
    const auto& binary = format<CBinary>();
    detail::check_format(binary);
    auto probe = detail::value_probe_context(c);
    probe.formatState().reset();
    auto encoded =
        detail::encode_value_evidence(requested, binary, probe, detail::EvidenceSpelling::ORDINARY);
    std::istringstream in{std::string(encoded)};
    auto decoded = type_ptr->readDefault(in, binary, probe);
    if (in.fail() || in.rdbuf()->sgetc() != EOF)
        throw CLegacyException("incomplete typed binary edit");
    auto next = field;
    next.m_pPromoted = memory::make_shared<CFallbackValue>(type_ptr, decoded);
    // The original raw payload is evidence only; after an edit there is no
    // authoritative raw payload until the enclosing document is emitted.
    next.m_value.m_spelling.clear();
    return next;
}
} // namespace lo6rs::serialization
