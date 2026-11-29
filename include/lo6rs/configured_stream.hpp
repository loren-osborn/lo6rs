#pragma once
#include <lo6rs/configured_binary.hpp>

namespace lo6rs::serialization {
// Existing structural grammars remain selectable while their individual
// framing operations are being extracted. The value layer is shared with
// configured Binary, not a replacement traversal.
enum class StreamGrammar { text, wire };
struct StreamConfiguration {
    StreamGrammar grammar;
    StreamValueConfiguration values;
    std::shared_ptr<const StreamCollectionCodec> collections;
    static StreamConfiguration native(StreamGrammar grammar) {
        switch (grammar) {
        case StreamGrammar::text: return {grammar, StreamValueConfiguration::text(), {}};
        case StreamGrammar::wire: return {grammar, StreamValueConfiguration::wire(), counted_collection(varuint_index())};
        }
        throw Error("invalid stream grammar");
    }
};
class CompiledStreamFormat {
    StreamConfiguration configuration_;
    CompiledStreamValues values_;
    const Format* grammar_;
    static const Format& select(StreamGrammar grammar) {
        switch (grammar) {
        case StreamGrammar::text: return format<Text>();
        case StreamGrammar::wire: return format<Wire>();
        }
        throw Error("invalid stream grammar");
    }
    Context bind(const Context& c, const StreamValueSession& session) const {
        if (c.binary_document || c.stream_values || c.stream_collections) throw Error("nested configured stream session");
        // Opaque byte preservation is not qualified for changed value encodings.
        // Never silently reinterpret existing opaque values under a new plan.
        if (c.unknown_fields == UnknownFieldPolicy::preserve || c.unknown_fields == UnknownFieldPolicy::delegate ||
            c.unknown_classes == UnknownClassPolicy::preserve)
            throw Error("configured stream opaque recovery is not supported yet");
        Context child = c; child.stream_values = &session; child.stream_collections = configuration_.collections.get(); return child;
    }
public:
    explicit CompiledStreamFormat(StreamConfiguration configuration)
        : configuration_(std::move(configuration)), values_(configuration_.values,
            configuration_.grammar == StreamGrammar::text ? StreamDocumentKind::text : StreamDocumentKind::binary, StreamPoolAvailability::absent),
          grammar_(&select(configuration_.grammar)) {
        detail::check_format(*grammar_);
        if (configuration_.collections) {
            if (configuration_.grammar == StreamGrammar::text)
                throw Error("custom collection framing requires migrating the text discovery grammar");
            require_stream_representation(configuration_.collections->representation(), StreamDocumentKind::binary);
            require_stream_boundary(configuration_.collections->boundary_contract(), StreamBoundaryContext::consecutive_values);
        }
        for (std::size_t i = 0; i < 5; ++i)
            if (!values_.dependencies(static_cast<StreamStringRole>(i)).empty())
                throw Error("legacy stream grammar has no custom section services");
        // Structural roles are still owned by the existing grammar. Do not
        // advertise overrides that would only affect some of their occurrences.
        for (std::size_t i = 1; i < configuration_.values.roles.size(); ++i)
            if (configuration_.values.roles[i]) throw Error("structural string roles require the composed Binary grammar");
    }
    const StreamConfiguration& configuration() const noexcept { return configuration_; }
    void write_graph(std::ostream& out, const CObject& root, const Context& c = {}) const {
        StreamValueSession session(values_); serialization::write_graph(out, root, *grammar_, bind(c, session));
    }
    void write_graph(std::ostream& out, const ObjectGraph& root, const Context& c = {}) const {
        StreamValueSession session(values_); serialization::write_graph(out, root, *grammar_, bind(c, session));
    }
    ObjectGraph read_graph_strict(std::istream& in, const Context& c = {}) const {
        StreamValueSession session(values_); return serialization::read_graph_strict(in, *grammar_, bind(c, session));
    }
    void write_tree(std::ostream& out, const CObject& root, const Context& c = {}) const {
        StreamValueSession session(values_); serialization::write_tree(out, root, *grammar_, bind(c, session));
    }
    std::shared_ptr<CObject> read_tree_strict(std::istream& in, const Context& c = {}, const CClassInfo& expected = CObject::static_class_info()) const {
        StreamValueSession session(values_); return serialization::read_tree_strict(in, *grammar_, bind(c, session), expected);
    }
};
} // namespace lo6rs::serialization
