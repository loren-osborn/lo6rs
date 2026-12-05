/** @file
 * @brief Opaque field parsing, independent value evidence and typed edit staging.
 */
#pragma once
#include <lo6rs/runtime_value.hpp>
#include <lo6rs/formats/registry.hpp>

namespace lo6rs::serialization {
// Common opaque-field operations for editors and scripting. The originating
// codec, not a guessed native type, determines the representation.
inline const CFormat& generic_format(std::string_view id) {
    for (auto pF : formats())
        if (pF->id == id && pF->read_generic && pF->write_generic)
            return *pF;
    throw CError("generic fields unavailable for format");
}
// Stateful independent formats must explicitly identify the physical context
// on which opaque data depends. A constant key is valid if the format proves
// its opaque bytes are independent of its state.
inline std::optional<memory::String> opaque_context_key(const CFormat& f, const CContext& c) {
    if (!f.opaque_context_key) {
        if (c.format_state.has_value())
            throw CError("stateful format has no opaque context identity");
        return std::nullopt;
    }
    auto key = f.opaque_context_key(c);
    if (key.size() > c.max_string || key.size() > c.max_graph_bytes)
        throw CError("opaque context identity limit exceeded");
    return memory::String(key);
}
inline void require_opaque_context(const CGenericData& data, const CFormat& f, const CContext& c) {
    if (data.format != f.id || data.opaque_context != opaque_context_key(f, c))
        throw CError("opaque data requires its originating format and physical context");
}
inline CGenericValue parse_generic_value(std::string_view value, const CFormat& f,
                                        const CContext& c = {}) {
    detail::check_format(f);
    if (!f.read_generic || !f.write_generic)
        throw CError("generic fields unavailable for format");
    if (value.size() > c.max_string)
        throw CError("opaque value byte limit exceeded");
    std::ostringstream framed;
    framed << value;
    f.field_end_write(framed);
    std::istringstream in(framed.str());
    auto next = f.read_generic(in, c);
    f.field_end_read(in);
    in >> std::ws;
    if (in.peek() != EOF)
        throw CError("trailing generic value input");
    return next;
}
namespace detail {
// Value-only probing must not expose graph identities or invoke class loaders.
inline CContext value_probe_context(const CContext& c) {
    CContext probe;
    probe.max_string = c.max_string;
    probe.max_collection = c.max_collection;
    probe.max_depth = c.max_depth;
    probe.max_graph_bytes = c.max_graph_bytes;
    probe.max_blob_bytes = c.max_blob_bytes;
    probe.object_identity = c.object_identity;
    probe.format_state = c.format_state;
    return probe;
}
inline memory::any decode_generic_candidate(const CType& type, const CGenericValue& sample,
                                            const CFormat& f, const CContext& probe) {
    if (!f.complete_generic_value)
        throw CError("format cannot decode opaque values independently");
    std::istringstream in(sample.render());
    auto value = type.readDefault(in, f, probe);
    type.validateBoxed(value);
    if (!f.complete_generic_value(in))
        throw CError("incomplete candidate decoding");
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
                throw CError("encoded evidence byte limit exceeded");
            m_bytes.push_back(traits_type::to_char_type(ch));
        }
        return traits_type::not_eof(ch);
    }
    std::streamsize xsputn(const char* pP, std::streamsize n) override {
        if (n < 0 || static_cast<std::size_t>(n) > m_limit - m_bytes.size())
            throw CError("encoded evidence byte limit exceeded");
        m_bytes.append(pP, static_cast<std::size_t>(n));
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
    CEvidenceOutput buffer(std::min(probe.max_string, probe.max_graph_bytes));
    std::ostream out(&buffer);
    out.exceptions(std::ios::badbit); // propagate allocation failures and bound errors
    if (spelling == EvidenceSpelling::EXACT_NUMERIC &&
        (f.type == typeid(CText) || f.type == typeid(CLegacyText)))
        out.iword(exact_numeric_evidence_slot()) = 1;
    value.type().write(out, value.address(), f, probe);
    if (!out)
        throw CError("value evidence write failed");
    return std::move(buffer).take();
}
inline bool candidate_matches(const CRuntimeValue& value, const CGenericValue& sample,
                              const CFormat& f, const CContext& probe) {
    auto witness = encode_value_evidence(value, f, probe, EvidenceSpelling::EXACT_NUMERIC);
    auto original = sample.render();
    return f.candidate_value_equivalent &&
           f.candidate_value_equivalent(value, original, witness, probe);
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
    if (!field.promoted || !f.complete_generic_value || !f.read_generic || !f.write_generic)
        throw std::invalid_argument("property has no promoted value for this format");
    auto probe = detail::value_probe_context(c);
    auto pType = field.promoted->descriptor();
    CRuntimeValue requested(pType, value);
    auto encoded =
        detail::encode_value_evidence(requested, f, probe, detail::EvidenceSpelling::ORDINARY);
    auto captured = parse_generic_value(encoded, f, probe);
    auto decoded = detail::decode_generic_candidate(*pType, captured, f, probe);
    auto next = field;
    next.promoted = memory::make_shared<CRuntimeValue>(pType, decoded);
    next.value = std::move(captured);
    return next;
}
} // namespace lo6rs::serialization
