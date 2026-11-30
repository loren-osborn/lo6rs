/** @file
 * @brief Opaque field parsing, independent value evidence and typed edit staging.
 */
#pragma once
#include <lo6rs/runtime_value.hpp>
#include <lo6rs/formats/registry.hpp>

namespace lo6rs::serialization {
// Common opaque-field operations for editors and scripting. The originating
// codec, not a guessed native type, determines the representation.
inline const Format& generic_format(std::string_view id) {
    for (auto f : formats())
        if (f->id == id && f->read_generic && f->write_generic)
            return *f;
    throw Error("generic fields unavailable for format");
}
// Stateful independent formats must explicitly identify the physical context
// on which opaque data depends. A constant key is valid if the format proves
// its opaque bytes are independent of its state.
inline std::optional<memory::String> opaque_context_key(const Format& f, const Context& c) {
    if (!f.opaque_context_key) {
        if (c.format_state.has_value())
            throw Error("stateful format has no opaque context identity");
        return std::nullopt;
    }
    auto key = f.opaque_context_key(c);
    if (key.size() > c.max_string || key.size() > c.max_graph_bytes)
        throw Error("opaque context identity limit exceeded");
    return memory::String(key);
}
inline void require_opaque_context(const GenericData& data, const Format& f, const Context& c) {
    if (data.format != f.id || data.opaque_context != opaque_context_key(f, c))
        throw Error("opaque data requires its originating format and physical context");
}
inline GenericValue parse_generic_value(std::string_view value, const Format& f,
                                        const Context& c = {}) {
    detail::check_format(f);
    if (!f.read_generic || !f.write_generic)
        throw Error("generic fields unavailable for format");
    if (value.size() > c.max_string)
        throw Error("opaque value byte limit exceeded");
    std::ostringstream framed;
    framed << value;
    f.field_end_write(framed);
    std::istringstream in(framed.str());
    auto next = f.read_generic(in, c);
    f.field_end_read(in);
    in >> std::ws;
    if (in.peek() != EOF)
        throw Error("trailing generic value input");
    return next;
}
namespace detail {
// Value-only probing must not expose graph identities or invoke class loaders.
inline Context value_probe_context(const Context& c) {
    Context probe;
    probe.max_string = c.max_string;
    probe.max_collection = c.max_collection;
    probe.max_depth = c.max_depth;
    probe.max_graph_bytes = c.max_graph_bytes;
    probe.max_blob_bytes = c.max_blob_bytes;
    probe.object_identity = c.object_identity;
    probe.format_state = c.format_state;
    return probe;
}
inline std::any decode_generic_candidate(const CType& type, const GenericValue& sample,
                                         const Format& f, const Context& probe) {
    if (!f.complete_generic_value)
        throw Error("format cannot decode opaque values independently");
    std::istringstream in(sample.render());
    auto value = type.read_default(in, f, probe);
    type.validate_boxed(value);
    if (!f.complete_generic_value(in))
        throw Error("incomplete candidate decoding");
    return value;
}
/// Bound newly encoded evidence independently of retained opaque input.
/// Both inference witnesses and typed edits use the linked allocation provider.
class EvidenceOutput final : public std::streambuf {
    memory::String bytes_;
    std::size_t limit_;

protected:
    int_type overflow(int_type ch) override {
        if (!traits_type::eq_int_type(ch, traits_type::eof())) {
            if (bytes_.size() == limit_)
                throw Error("encoded evidence byte limit exceeded");
            bytes_.push_back(traits_type::to_char_type(ch));
        }
        return traits_type::not_eof(ch);
    }
    std::streamsize xsputn(const char* p, std::streamsize n) override {
        if (n < 0 || static_cast<std::size_t>(n) > limit_ - bytes_.size())
            throw Error("encoded evidence byte limit exceeded");
        bytes_.append(p, static_cast<std::size_t>(n));
        return n;
    }

public:
    explicit EvidenceOutput(std::size_t limit) : limit_(limit) {}
    memory::String take() && {
        return std::move(bytes_);
    }
};
enum class EvidenceSpelling { ordinary, exact_numeric };
/// Produce a complete value representation or throw, never a partial proof.
inline memory::String encode_value_evidence(const RuntimeValue& value, const Format& f,
                                             const Context& probe, EvidenceSpelling spelling) {
    EvidenceOutput buffer(std::min(probe.max_string, probe.max_graph_bytes));
    std::ostream out(&buffer);
    out.exceptions(std::ios::badbit); // propagate allocation failures and bound errors
    if (spelling == EvidenceSpelling::exact_numeric &&
        (f.type == typeid(Text) || f.type == typeid(LegacyText)))
        out.iword(exact_numeric_evidence_slot()) = 1;
    value.type().write(out, value.address(), f, probe);
    if (!out)
        throw Error("value evidence write failed");
    return std::move(buffer).take();
}
inline bool candidate_matches(const RuntimeValue& value, const GenericValue& sample,
                              const Format& f, const Context& probe) {
    auto witness = encode_value_evidence(value, f, probe, EvidenceSpelling::exact_numeric);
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
inline GenericProperty edited_promoted_property(const GenericProperty& field, const Format& f,
                                                const std::any& value, const Context& c = {}) {
    detail::check_format(f);
    if (!field.promoted || !f.complete_generic_value || !f.read_generic || !f.write_generic)
        throw std::invalid_argument("property has no promoted value for this format");
    auto probe = detail::value_probe_context(c);
    auto type = field.promoted->descriptor();
    RuntimeValue requested(type, value);
    auto encoded = detail::encode_value_evidence(requested, f, probe,
                                                 detail::EvidenceSpelling::ordinary);
    auto captured = parse_generic_value(encoded, f, probe);
    auto decoded = detail::decode_generic_candidate(*type, captured, f, probe);
    auto next = field;
    next.promoted = memory::make_shared<RuntimeValue>(type, decoded);
    next.value = std::move(captured);
    return next;
}
} // namespace lo6rs::serialization
