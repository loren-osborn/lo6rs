#pragma once
#include <lo6rs/configured_binary.hpp>
#include <variant>

namespace lo6rs::serialization {
// Existing structural grammars remain selectable while their individual
// framing operations are being extracted. The value layer is shared with
// configured Binary, not a replacement traversal.
enum class StreamGrammar { text, wire };
struct StreamConfiguration {
    StreamGrammar grammar;
    StreamValueConfiguration values;
    std::shared_ptr<const StreamCollectionCodec> collections;
    std::shared_ptr<const StreamGraphEnvelopeCodec> graph_envelope;
    std::optional<TextSyntax> text_syntax;
    static StreamConfiguration native(StreamGrammar grammar) {
        switch (grammar) {
        case StreamGrammar::text:
            return {grammar, StreamValueConfiguration::text(), text_collection(), {}, TextSyntax{}};
        case StreamGrammar::wire:
            return {grammar,
                    StreamValueConfiguration::wire(),
                    counted_collection(varuint_index()),
                    table_graph_envelope(),
                    {}};
        }
        throw Error("invalid stream grammar");
    }
};
class CompiledStreamFormat {
    StreamConfiguration configuration_;
    CompiledStreamValues values_;
    const Format* grammar_;
    bool opaque_compatible_{};
    static const Format& select(StreamGrammar grammar) {
        switch (grammar) {
        case StreamGrammar::text:
            return format<Text>();
        case StreamGrammar::wire:
            return format<Wire>();
        }
        throw Error("invalid stream grammar");
    }
    Context bind(const Context& c, const StreamValueSession& session) const {
        if (c.binary_document || c.stream_values || c.stream_collections ||
            c.stream_graph_envelope || c.stream_text_syntax)
            throw Error("nested configured stream session");
        // Opaque byte preservation is not qualified for changed value encodings.
        // Never silently reinterpret existing opaque values under a new plan.
        if (!opaque_compatible_ && (c.unknown_fields == UnknownFieldPolicy::preserve ||
                                    c.unknown_fields == UnknownFieldPolicy::delegate ||
                                    c.unknown_classes == UnknownClassPolicy::preserve))
            throw Error("configured stream opaque recovery is not supported yet");
        Context child = c;
        child.stream_values = &session;
        child.stream_collections = configuration_.collections.get();
        child.stream_graph_envelope = configuration_.graph_envelope.get();
        child.stream_text_syntax =
            configuration_.text_syntax ? &*configuration_.text_syntax : nullptr;
        return child;
    }

public:
    explicit CompiledStreamFormat(StreamConfiguration configuration)
        : configuration_(std::move(configuration)),
          values_(configuration_.values,
                  configuration_.grammar == StreamGrammar::text ? StreamDocumentKind::text
                                                                : StreamDocumentKind::binary,
                  StreamPoolAvailability::absent),
          grammar_(&select(configuration_.grammar)) {
        detail::check_format(*grammar_);
        if (configuration_.text_syntax) {
            if (configuration_.grammar != StreamGrammar::text)
                throw Error("text syntax requires the Text grammar");
            configuration_.text_syntax->validate();
            if (!configuration_.collections)
                configuration_.collections = text_collection();
        }
        if (configuration_.graph_envelope) {
            if (grammar_->inline_graph)
                throw Error("graph envelope conflicts with inline discovery grammar");
            require_stream_representation(configuration_.graph_envelope->representation(),
                                          StreamDocumentKind::binary);
        }
        if (configuration_.collections) {
            if (configuration_.grammar == StreamGrammar::text &&
                configuration_.collections != text_collection() &&
                configuration_.collections != text_collection(TextCollectionLayout::compact))
                throw Error("collection framing is not compatible with the text discovery grammar");
            const auto kind = configuration_.grammar == StreamGrammar::text
                                  ? StreamDocumentKind::text
                                  : StreamDocumentKind::binary;
            require_stream_representation(configuration_.collections->representation(), kind);
            require_stream_boundary(configuration_.collections->boundary_contract(),
                                    StreamBoundaryContext::consecutive_values);
        }
        for (std::size_t i = 0; i < 5; ++i)
            if (!values_.dependencies(static_cast<StreamStringRole>(i)).empty())
                throw Error("legacy stream grammar has no custom section services");
        // Structural roles are still owned by the existing grammar. Do not
        // advertise overrides that would only affect some of their occurrences.
        for (std::size_t i = 1; i < configuration_.values.roles.size(); ++i)
            if (configuration_.values.roles[i])
                throw Error("structural string roles require the composed Binary grammar");
        // Only a proven native encoding may share opaque Text provenance.
        opaque_compatible_ =
            configuration_.grammar == StreamGrammar::text &&
            (!configuration_.text_syntax || configuration_.text_syntax->native_grammar()) &&
            configuration_.values.strings == quoted_string() &&
            configuration_.values.integers == decimal_integer() &&
            (!configuration_.values.roles[0] || configuration_.values.roles[0] == quoted_string());
    }
    const StreamConfiguration& configuration() const noexcept {
        return configuration_;
    }
    void write_graph(std::ostream& out, const CObject& root, const Context& c = {}) const {
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        serialization::write_graph(out, root, *grammar_, bind(c, session));
    }
    void write_graph(std::ostream& out, const ObjectGraph& root, const Context& c = {}) const {
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        serialization::write_graph(out, root, *grammar_, bind(c, session));
    }
    ObjectGraph read_graph_strict(std::istream& in, const Context& c = {}) const {
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        return serialization::read_graph_strict(in, *grammar_, bind(c, session));
    }
    template <class... Bases>
    ObjectGraph read_graph_permissive(std::istream& in, const Context& c = {}) const {
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        return serialization::read_graph(
            in, *grammar_, bind(detail::permissive_read_options<Bases...>(c), session));
    }
    void write_tree(std::ostream& out, const CObject& root, const Context& c = {}) const {
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        serialization::write_tree(out, root, *grammar_, bind(c, session));
    }
    std::shared_ptr<CObject>
    read_tree_strict(std::istream& in, const Context& c = {},
                     const CClassInfo& expected = CObject::static_class_info()) const {
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        return serialization::read_tree_strict(in, *grammar_, bind(c, session), expected);
    }
    template <class... Bases>
    std::shared_ptr<CObject>
    read_tree_permissive(std::istream& in, const Context& c = {},
                         const CClassInfo& expected = CObject::static_class_info()) const {
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        return serialization::read_tree(
            in, *grammar_, bind(detail::permissive_read_options<Bases...>(c), session), expected);
    }
    std::string encode_tree_section(std::span<const CObject* const> roots,
                                    const Context& c = {}) const {
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        return serialization::encode_tree_section(roots, *grammar_, bind(c, session));
    }
    memory::Vector<std::shared_ptr<CObject>>
    read_tree_section_strict(std::istream& in, std::size_t size, const Context& c = {},
                             const CClassInfo& expected = CObject::static_class_info()) const {
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        return serialization::read_tree_section(
            in, size, *grammar_, bind(detail::strict_read_options(c), session), expected);
    }
    template <class... Bases>
    memory::Vector<std::shared_ptr<CObject>>
    read_tree_section_permissive(std::istream& in, std::size_t size, const Context& c = {},
                                 const CClassInfo& expected = CObject::static_class_info()) const {
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        return serialization::read_tree_section(
            in, size, *grammar_, bind(detail::permissive_read_options<Bases...>(c), session),
            expected);
    }

    std::string encode_object(const CObject& object, const Context& c = {}) const {
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        auto options = bind(c, session);
        std::stringbuf buffer;
        auto remaining = options.max_graph_bytes;
        detail::LimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        serialization::write_object(out, object, *grammar_, options);
        if (!out)
            throw Error("object write failed or byte budget exceeded");
        return std::move(buffer).str();
    }

private:
    void read_object_bounded(std::istream& in, std::size_t size, CObject& object,
                             const Context& c) const {
        if (size > c.max_graph_bytes)
            throw Error("object byte limit exceeded");
        StreamValueSession session(values_, {},
                                   opaque_compatible_ ? StreamOpaquePolicy::preserve_compatible
                                                      : StreamOpaquePolicy::reject);
        auto options = bind(c, session);
        detail::LimitedInput limited(in.rdbuf(), size);
        std::istream bounded(&limited);
        detail::read_object_checked(bounded, object, *grammar_, options, [&] {
            if (limited.remaining())
                throw Error("direct object extent mismatch");
        });
    }

public:
    void read_object_strict(std::istream& in, std::size_t size, CObject& object,
                            const Context& c = {}) const {
        if (object.class_info().recovery_only() ||
            (object.generic_data() && object.generic_data()->unknown_class_name))
            throw Error("strict reconstruction requires an authoritative object class");
        read_object_bounded(in, size, object, detail::strict_read_options(c));
    }
    template <class... Bases>
    void read_object_permissive(std::istream& in, std::size_t size, CObject& object,
                                const Context& c = {}) const {
        read_object_bounded(in, size, object, detail::permissive_read_options<Bases...>(c));
    }
};
// One public document-level configuration and execution interface. Profiles
// retain their own physical grammar and compatibility identity.
struct DocumentConfiguration {
    std::variant<StreamConfiguration, BinaryConfiguration> profile;
    static DocumentConfiguration text() {
        return {StreamConfiguration::native(StreamGrammar::text)};
    }
    static DocumentConfiguration binary() {
        return {BinaryConfiguration::dictionary()};
    }
    static DocumentConfiguration wire() {
        return {StreamConfiguration::native(StreamGrammar::wire)};
    }
    static DocumentConfiguration packed() {
        return {BinaryConfiguration::packed()};
    }
};
class CompiledDocumentFormat {
    using Plan = std::variant<CompiledStreamFormat, CompiledBinaryFormat>;
    Plan plan_;
    static Plan compile(DocumentConfiguration c) {
        return std::visit(
            [](auto&& profile) -> Plan {
                using P = std::remove_cvref_t<decltype(profile)>;
                if constexpr (std::same_as<P, StreamConfiguration>)
                    return Plan(std::in_place_type<CompiledStreamFormat>, std::move(profile));
                else
                    return Plan(std::in_place_type<CompiledBinaryFormat>, std::move(profile));
            },
            std::move(c.profile));
    }

public:
    explicit CompiledDocumentFormat(DocumentConfiguration c) : plan_(compile(std::move(c))) {}
    DocumentConfiguration configuration() const {
        return std::visit(
            [](const auto& p) -> DocumentConfiguration { return {p.configuration()}; }, plan_);
    }
    void write_graph(std::ostream& out, const CObject& root, const Context& c = {}) const {
        std::visit([&](const auto& p) { p.write_graph(out, root, c); }, plan_);
    }
    void write_graph(std::ostream& out, const ObjectGraph& graph, const Context& c = {}) const {
        std::visit([&](const auto& p) { p.write_graph(out, graph, c); }, plan_);
    }
    ObjectGraph read_graph_strict(std::istream& in, const Context& c = {}) const {
        return std::visit([&](const auto& p) { return p.read_graph_strict(in, c); }, plan_);
    }
    void write_tree(std::ostream& out, const CObject& root, const Context& c = {}) const {
        std::visit([&](const auto& p) { p.write_tree(out, root, c); }, plan_);
    }
    std::shared_ptr<CObject>
    read_tree_strict(std::istream& in, const Context& c = {},
                     const CClassInfo& expected = CObject::static_class_info()) const {
        return std::visit([&](const auto& p) { return p.read_tree_strict(in, c, expected); },
                          plan_);
    }
    template <class... Bases>
    ObjectGraph read_graph_permissive(std::istream& in, const Context& c = {}) const {
        if (auto p = std::get_if<CompiledStreamFormat>(&plan_))
            return p->template read_graph_permissive<Bases...>(in, c);
        return std::get<CompiledBinaryFormat>(plan_).read_graph(
            in, detail::permissive_read_options<Bases...>(c));
    }
    template <class... Bases>
    std::shared_ptr<CObject>
    read_tree_permissive(std::istream& in, const Context& c = {},
                         const CClassInfo& expected = CObject::static_class_info()) const {
        if (auto p = std::get_if<CompiledStreamFormat>(&plan_))
            return p->template read_tree_permissive<Bases...>(in, c, expected);
        return std::get<CompiledBinaryFormat>(plan_).read_tree(
            in, detail::permissive_read_options<Bases...>(c), expected);
    }
    std::string encode_tree_section(std::span<const CObject* const> roots,
                                    const Context& c = {}) const {
        return std::visit([&](const auto& p) { return p.encode_tree_section(roots, c); }, plan_);
    }
    memory::Vector<std::shared_ptr<CObject>>
    read_tree_section_strict(std::istream& in, std::size_t size, const Context& c = {},
                             const CClassInfo& expected = CObject::static_class_info()) const {
        return std::visit(
            [&](const auto& p) { return p.read_tree_section_strict(in, size, c, expected); },
            plan_);
    }
    template <class... Bases>
    memory::Vector<std::shared_ptr<CObject>>
    read_tree_section_permissive(std::istream& in, std::size_t size, const Context& c = {},
                                 const CClassInfo& expected = CObject::static_class_info()) const {
        if (auto p = std::get_if<CompiledStreamFormat>(&plan_))
            return p->template read_tree_section_permissive<Bases...>(in, size, c, expected);
        return std::get<CompiledBinaryFormat>(plan_).read_tree_section(
            in, size, detail::permissive_read_options<Bases...>(c), expected);
    }

    std::string encode_object(const CObject& object, const Context& c = {}) const {
        return std::visit([&](const auto& p) { return p.encode_object(object, c); }, plan_);
    }
    void read_object_strict(std::istream& in, std::size_t size, CObject& object,
                            const Context& c = {}) const {
        std::visit([&](const auto& p) { p.read_object_strict(in, size, object, c); }, plan_);
    }
    template <class... Bases>
    void read_object_permissive(std::istream& in, std::size_t size, CObject& object,
                                const Context& c = {}) const {
        if (auto p = std::get_if<CompiledStreamFormat>(&plan_))
            return p->template read_object_permissive<Bases...>(in, size, object, c);
        std::get<CompiledBinaryFormat>(plan_).read_object(
            in, size, object, detail::permissive_read_options<Bases...>(c));
    }
};
inline const CompiledDocumentFormat& default_stream_text() {
    static const CompiledDocumentFormat p(DocumentConfiguration::text());
    return p;
}
inline const CompiledDocumentFormat& default_stream_binary() {
    static const CompiledDocumentFormat p(DocumentConfiguration::binary());
    return p;
}
inline const CompiledDocumentFormat& default_stream_wire() {
    static const CompiledDocumentFormat p(DocumentConfiguration::wire());
    return p;
}
} // namespace lo6rs::serialization
