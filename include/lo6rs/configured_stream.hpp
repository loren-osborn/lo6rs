/** @file
 * @brief Composed Text/Wire profiles and common compiled document facade.
 */
#pragma once
#include <lo6rs/configured_binary.hpp>
#include <variant>

namespace lo6rs::serialization {
// Existing structural grammars remain selectable while their individual
// framing operations are being extracted. The value layer is shared with
// configured Binary, not a replacement traversal.
enum class StreamGrammar { TEXT, WIRE };
/// Select an existing native grammar and compatible physical representation components.
struct CStreamConfiguration {
    StreamGrammar grammar;
    CStreamValueConfiguration values;
    std::shared_ptr<const CStreamCollectionCodec> collections;
    std::shared_ptr<const CStreamGraphEnvelopeCodec> graph_envelope;
    std::optional<CTextSyntax> text_syntax;
    static CStreamConfiguration native(StreamGrammar grammar) {
        switch (grammar) {
        case StreamGrammar::TEXT:
            return {grammar, CStreamValueConfiguration::text(), text_collection(), {}, CTextSyntax{}};
        case StreamGrammar::WIRE:
            return {grammar,
                    CStreamValueConfiguration::wire(),
                    counted_collection(varuint_index()),
                    table_graph_envelope(),
                    {}};
        }
        throw Error("invalid stream grammar");
    }
};
/// Reusable validated stream profile; every operation owns its synchronous value session.
class CCompiledStreamFormat {
    CStreamConfiguration configuration_;
    CCompiledStreamValues values_;
    const Format* grammar_;
    bool opaque_compatible_{};
    static const Format& select(StreamGrammar grammar) {
        switch (grammar) {
        case StreamGrammar::TEXT:
            return format<Text>();
        case StreamGrammar::WIRE:
            return format<Wire>();
        }
        throw Error("invalid stream grammar");
    }
    // Each call owns the value services and its own copy of caller options.
    // The bound Context must never outlive the session it refers to.
    struct Operation {
        StreamValueSession session;
        Context context;

        static Context bind(const CCompiledStreamFormat& format, const Context& options,
                            const StreamValueSession& session) {
            if (options.has_representation_services())
                throw Error("nested configured stream session");
            // Never reinterpret opaque values under unqualified encodings.
            if (!format.opaque_compatible_ && options.requests_unknown_recovery())
                throw Error("configured stream opaque recovery is not supported yet");
            Context context = options;
            context.stream_values = &session;
            context.stream_collections = format.configuration_.collections.get();
            context.stream_graph_envelope = format.configuration_.graph_envelope.get();
            context.stream_text_syntax =
                format.configuration_.text_syntax ? &*format.configuration_.text_syntax : nullptr;
            return context;
        }
        Operation(const CCompiledStreamFormat& format, const Context& options)
            : session(format.values_, {},
                      format.opaque_compatible_ ? StreamOpaquePolicy::PRESERVE_COMPATIBLE
                                                : StreamOpaquePolicy::REJECT),
              context(bind(format, options, session)) {}
        Operation(const Operation&) = delete;
        Operation& operator=(const Operation&) = delete;
    };

public:
    explicit CCompiledStreamFormat(CStreamConfiguration configuration)
        : configuration_(std::move(configuration)),
          values_(configuration_.values,
                  configuration_.grammar == StreamGrammar::TEXT ? StreamDocumentKind::TEXT
                                                                : StreamDocumentKind::BINARY,
                  StreamPoolAvailability::ABSENT),
          grammar_(&select(configuration_.grammar)) {
        detail::check_format(*grammar_);
        if (configuration_.text_syntax) {
            if (configuration_.grammar != StreamGrammar::TEXT)
                throw Error("text syntax requires the Text grammar");
            configuration_.text_syntax->validate();
            if (!configuration_.collections)
                configuration_.collections = text_collection();
        }
        if (configuration_.graph_envelope) {
            if (grammar_->inline_graph)
                throw Error("graph envelope conflicts with inline discovery grammar");
            require_stream_representation(configuration_.graph_envelope->representation(),
                                          StreamDocumentKind::BINARY);
        }
        if (configuration_.collections) {
            if (configuration_.grammar == StreamGrammar::TEXT &&
                configuration_.collections != text_collection() &&
                configuration_.collections != text_collection(TextCollectionLayout::COMPACT))
                throw Error("collection framing is not compatible with the text discovery grammar");
            const auto kind = configuration_.grammar == StreamGrammar::TEXT
                                  ? StreamDocumentKind::TEXT
                                  : StreamDocumentKind::BINARY;
            require_stream_representation(configuration_.collections->representation(), kind);
            require_stream_boundary(configuration_.collections->boundary_contract(),
                                    StreamBoundaryContext::CONSECUTIVE_VALUES);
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
            configuration_.grammar == StreamGrammar::TEXT &&
            (!configuration_.text_syntax || configuration_.text_syntax->native_grammar()) &&
            configuration_.values.strings == quoted_string() &&
            configuration_.values.integers == decimal_integer() &&
            (!configuration_.values.roles[0] || configuration_.values.roles[0] == quoted_string());
    }
    const CStreamConfiguration& configuration() const noexcept {
        return configuration_;
    }
    void write_graph(std::ostream& out, const CObject& root, const Context& c = {}) const {
        Operation operation(*this, c);
        serialization::write_graph(out, root, *grammar_, operation.context);
    }
    void write_graph(std::ostream& out, const CObjectGraph& root, const Context& c = {}) const {
        Operation operation(*this, c);
        serialization::write_graph(out, root, *grammar_, operation.context);
    }
    CObjectGraph read_graph_strict(std::istream& in, const Context& c = {}) const {
        Operation operation(*this, c);
        return serialization::read_graph_strict(in, *grammar_, operation.context);
    }
    template <class... Bases>
    CObjectGraph read_graph_permissive(std::istream& in, const Context& c = {}) const {
        Operation operation(*this, detail::permissive_read_options<Bases...>(c));
        return serialization::read_graph(in, *grammar_, operation.context);
    }
    void write_tree(std::ostream& out, const CObject& root, const Context& c = {}) const {
        Operation operation(*this, c);
        serialization::write_tree(out, root, *grammar_, operation.context);
    }
    std::shared_ptr<CObject>
    read_tree_strict(std::istream& in, const Context& c = {},
                     const CClassInfo& expected = CObject::static_class_info()) const {
        Operation operation(*this, c);
        return serialization::read_tree_strict(in, *grammar_, operation.context, expected);
    }
    template <class... Bases>
    std::shared_ptr<CObject>
    read_tree_permissive(std::istream& in, const Context& c = {},
                         const CClassInfo& expected = CObject::static_class_info()) const {
        Operation operation(*this, detail::permissive_read_options<Bases...>(c));
        return serialization::read_tree(in, *grammar_, operation.context, expected);
    }
    std::string encode_tree_section(std::span<const CObject* const> roots,
                                    const Context& c = {}) const {
        Operation operation(*this, c);
        return serialization::encode_tree_section(roots, *grammar_, operation.context);
    }
    memory::Vector<std::shared_ptr<CObject>>
    read_tree_section_strict(std::istream& in, std::size_t size, const Context& c = {},
                             const CClassInfo& expected = CObject::static_class_info()) const {
        Operation operation(*this, detail::strict_read_options(c));
        return serialization::read_tree_section(in, size, *grammar_, operation.context, expected);
    }
    template <class... Bases>
    memory::Vector<std::shared_ptr<CObject>>
    read_tree_section_permissive(std::istream& in, std::size_t size, const Context& c = {},
                                 const CClassInfo& expected = CObject::static_class_info()) const {
        Operation operation(*this, detail::permissive_read_options<Bases...>(c));
        return serialization::read_tree_section(in, size, *grammar_, operation.context, expected);
    }

    std::string encode_object(const CObject& object, const Context& c = {}) const {
        Operation operation(*this, c);
        const auto& options = operation.context;
        std::stringbuf buffer;
        auto remaining = options.max_graph_bytes;
        detail::CLimitedOutput bounded(&buffer, remaining);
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
        Operation operation(*this, c);
        const auto& options = operation.context;
        detail::CLimitedInput limited(in.rdbuf(), size);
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
/// One public document-level configuration and execution interface. Profiles
/// retain their own physical grammar and compatibility identity.
struct CDocumentConfiguration {
    std::variant<CStreamConfiguration, CBinaryConfiguration> profile;
    static CDocumentConfiguration text() {
        return {CStreamConfiguration::native(StreamGrammar::TEXT)};
    }
    static CDocumentConfiguration binary() {
        return {CBinaryConfiguration::dictionary()};
    }
    static CDocumentConfiguration wire() {
        return {CStreamConfiguration::native(StreamGrammar::WIRE)};
    }
    static CDocumentConfiguration packed() {
        return {CBinaryConfiguration::packed()};
    }
};
/// Dispatch a common document API to its selected compiled physical profile.
/// Does not change the native configured format inventory or infer a grammar from input.
class CCompiledDocumentFormat {
    using Plan = std::variant<CCompiledStreamFormat, CCompiledBinaryFormat>;
    Plan plan_;
    static Plan compile(CDocumentConfiguration c) {
        return std::visit(
            [](auto&& profile) -> Plan {
                using P = std::remove_cvref_t<decltype(profile)>;
                if constexpr (std::same_as<P, CStreamConfiguration>)
                    return Plan(std::in_place_type<CCompiledStreamFormat>, std::move(profile));
                else
                    return Plan(std::in_place_type<CCompiledBinaryFormat>, std::move(profile));
            },
            std::move(c.profile));
    }

public:
    explicit CCompiledDocumentFormat(CDocumentConfiguration c) : plan_(compile(std::move(c))) {}
    CDocumentConfiguration configuration() const {
        return std::visit(
            [](const auto& p) -> CDocumentConfiguration { return {p.configuration()}; }, plan_);
    }
    void write_graph(std::ostream& out, const CObject& root, const Context& c = {}) const {
        std::visit([&](const auto& p) { p.write_graph(out, root, c); }, plan_);
    }
    void write_graph(std::ostream& out, const CObjectGraph& graph, const Context& c = {}) const {
        std::visit([&](const auto& p) { p.write_graph(out, graph, c); }, plan_);
    }
    CObjectGraph read_graph_strict(std::istream& in, const Context& c = {}) const {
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
    CObjectGraph read_graph_permissive(std::istream& in, const Context& c = {}) const {
        if (auto p = std::get_if<CCompiledStreamFormat>(&plan_))
            return p->template read_graph_permissive<Bases...>(in, c);
        return std::get<CCompiledBinaryFormat>(plan_).read_graph(
            in, detail::permissive_read_options<Bases...>(c));
    }
    template <class... Bases>
    std::shared_ptr<CObject>
    read_tree_permissive(std::istream& in, const Context& c = {},
                         const CClassInfo& expected = CObject::static_class_info()) const {
        if (auto p = std::get_if<CCompiledStreamFormat>(&plan_))
            return p->template read_tree_permissive<Bases...>(in, c, expected);
        return std::get<CCompiledBinaryFormat>(plan_).read_tree(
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
        if (auto p = std::get_if<CCompiledStreamFormat>(&plan_))
            return p->template read_tree_section_permissive<Bases...>(in, size, c, expected);
        return std::get<CCompiledBinaryFormat>(plan_).read_tree_section(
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
        if (auto p = std::get_if<CCompiledStreamFormat>(&plan_))
            return p->template read_object_permissive<Bases...>(in, size, object, c);
        std::get<CCompiledBinaryFormat>(plan_).read_object(
            in, size, object, detail::permissive_read_options<Bases...>(c));
    }
};
inline const CCompiledDocumentFormat& default_stream_text() {
    static const CCompiledDocumentFormat p(CDocumentConfiguration::text());
    return p;
}
inline const CCompiledDocumentFormat& default_stream_binary() {
    static const CCompiledDocumentFormat p(CDocumentConfiguration::binary());
    return p;
}
inline const CCompiledDocumentFormat& default_stream_wire() {
    static const CCompiledDocumentFormat p(CDocumentConfiguration::wire());
    return p;
}
} // namespace lo6rs::serialization
