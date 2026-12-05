/** @file
 * @brief Per-document codec dispatch, dictionary coordination and opaque recovery.
 */
#pragma once
#include <lo6rs/binary/class_dictionary.hpp>
#include <lo6rs/binary/string_dictionary.hpp>
#include <lo6rs/binary/plan.hpp>

namespace lo6rs::serialization::binary_detail {
enum class SchemaReadMode { INSPECT_ONLY, RECONCILE_NATIVE };
/// Coordinates one read or write; owns dictionaries and borrows immutable codecs.
class CSession final : public CBinaryDocumentSession {
    const CBinaryConfiguration& m_configuration;
    const CSectionLayout& m_layout;
    StreamDirection m_direction;
    const CStreamIndexCodec& m_index;
    const CStreamIndexCodec& m_collection;
    const CStreamFieldCodec& m_framing;
    CStreamSectionStates m_extraStates;
    CStringDictionary m_strings;
    CStreamValueSession m_values;
    CClassDictionary m_classes;
    std::shared_ptr<const CRecoveryProvenance> m_pRecovery;
    bool m_capturedOpaque = false;

    void put_index(std::ostream& s, std::size_t n) const {
        m_index.write(s, n);
    }
    std::size_t get_index(std::istream& s) const {
        return m_index.read(s);
    }
    const CRecoveryProvenance* writing_recovery() const noexcept {
        return m_direction == StreamDirection::WRITE ? m_pRecovery.get() : nullptr;
    }

public:
    CSession(const CBinaryConfiguration& f, const CCompiledStreamValues& plan,
            const CSectionLayout& layout, const CStreamIndexCodec& index,
            const CStreamIndexCodec& collection, const CStreamFieldCodec& framing,
            StreamDirection direction, const CContext& limits)
        : m_configuration(f), m_layout(layout), m_direction(direction), m_index(index), m_collection(collection),
          m_framing(framing), m_strings(f.string_offsets, index),
          m_values(plan,
                  {f.uses_string_dictionary() ? &m_strings : nullptr, &m_index, &m_extraStates}),
          m_classes(f, index, framing, m_values, limits) {
        for (std::size_t i = 0; i < f.extra_sections.size(); ++i)
            m_extraStates.add(layout.extra_names[i],
                              f.extra_sections[i]->create(direction, limits));
    }
    std::string encode_extra(std::string_view name, const CContext& c) {
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::CLimitedOutput limited(&buffer, remaining);
        std::ostream out(&limited);
        m_extraStates.at(name).write(out, c, m_values.services());
        if (!out)
            throw CError("invalid custom stream section");
        return std::move(buffer).str();
    }
    void decode_extra(std::string_view name, const std::string& bytes, const CContext& c) {
        std::istringstream in(bytes);
        m_extraStates.at(name).read(in, c, m_values.services());
        require_end(in);
    }
    const CStreamValueSession& values() const noexcept {
        return m_values;
    }
    BinaryIntegerEncoding integer_encoding() const noexcept override {
        return m_configuration.integers;
    }
    bool requires_document_end() const noexcept override {
        return !m_configuration.magic.empty();
    }
    void write_count(std::ostream& out, std::size_t n) override {
        m_collection.write(out, n);
    }
    std::size_t read_count(std::istream& in) override {
        return m_collection.read(in);
    }
    void write_reference(std::ostream& out, std::string_view id, const CContext& c) override {
        if (m_configuration.references == BinaryReferenceEncoding::NUMERIC)
            put_index(out, detail::address_identity(id));
        else if (c.object_identity == ObjectIdentityEncoding::ADDRESS32)
            CCodec<std::uint32_t, CBinary>::write(out, detail::address_identity(id), c);
        else
            write_string(out, id, c);
    }
    std::string read_reference(std::istream& in, const CContext& c) override {
        if (m_configuration.references == BinaryReferenceEncoding::NUMERIC ||
            c.object_identity == ObjectIdentityEncoding::ADDRESS32) {
            auto n = m_configuration.references == BinaryReferenceEncoding::NUMERIC
                         ? get_index(in)
                         : CCodec<std::uint32_t, CBinary>::read(in, c);
            return n ? std::to_string(n) : std::string{};
        }
        return read_string(in, c);
    }
    void write_string(std::ostream& out, std::string_view value, const CContext& c,
                      BinaryStringRole role = BinaryStringRole::VALUE) override {
        m_values.write_string(out, value, c, role);
    }
    std::string read_string(std::istream& in, const CContext& c,
                            BinaryStringRole role = BinaryStringRole::VALUE) override {
        return m_values.read_string(in, c, role);
    }
    void write_class(std::ostream& out, std::string_view name, const CContext& c) override {
        m_classes.write_class(out, name, c, writing_recovery());
    }
    std::string read_class(std::istream& in, const CContext& c) override {
        return m_classes.read_class(in, c);
    }
    void register_object(const CClassInfo& cls, const CContext& c) override {
        m_classes.register_object(cls, c, writing_recovery());
    }
    const memory::Vector<std::string>* read_order(const CClassInfo& cls,
                                                  const CContext& c) override {
        return m_classes.read_order(cls, c, m_pRecovery.get(), m_direction);
    }
    void prepare_recovery(const CContext& c, RecoveryDocumentKind kind) {
        if (!supports_recovery(m_configuration, c))
            throw CError(
                "configured binary recovery requires the default framed dictionary profile");
        auto pState = memory::make_shared<CRecoveryProvenance>();
        pState->strings = m_strings.snapshot();
        pState->classes = m_classes.classes();
        pState->legacy_resource_names = c.legacy_resource_name_domain;
        pState->kind = kind;
        m_pRecovery = std::move(pState);
    }
    void seed_recovery(std::shared_ptr<const COpaqueStreamProvenance> pState, const CContext& c,
                       RecoveryDocumentKind kind) {
        if (!pState)
            return;
        m_pRecovery = std::dynamic_pointer_cast<const CRecoveryProvenance>(std::move(pState));
        if (!m_pRecovery || !supports_recovery(m_configuration, c) || m_pRecovery->kind != kind ||
            m_pRecovery->legacy_resource_names != c.legacy_resource_name_domain)
            throw CError("incompatible binary recovery provenance");
        for (const auto& str : m_pRecovery->strings)
            (void)m_strings.intern_string(str, c);
        m_classes.seed(*m_pRecovery, c);
    }
    std::shared_ptr<const COpaqueStreamProvenance> opaque_provenance() const override {
        return m_pRecovery;
    }
    std::string_view opaque_format_id() const noexcept override {
        return "LO6B:1";
    }
    std::shared_ptr<const COpaqueStreamProvenance> captured_provenance() const noexcept {
        return m_capturedOpaque ? m_pRecovery : nullptr;
    }
    bool accepts_opaque(const CGenericData& data) const noexcept override {
        return writing_recovery() && data.stream_provenance == m_pRecovery &&
               data.format == opaque_format_id() && !data.unknown_class_name &&
               data.graph_identity_context == (m_pRecovery->kind == RecoveryDocumentKind::GRAPH);
    }
    CGenericValue capture_opaque(std::istream& in, const CContext& c) override {
        if (!m_pRecovery || writing_recovery())
            throw CError("binary opaque capture unavailable");
        CGenericValue value;
        value.kind = CGenericValue::Kind::fragment;
        read_payload(in, c, [&](std::istream& source) {
            for (auto ch = source.rdbuf()->sbumpc(); ch != EOF; ch = source.rdbuf()->sbumpc()) {
                if (value.spelling.size() >= c.max_graph_bytes)
                    throw CError("opaque binary field byte limit exceeded");
                value.spelling.push_back(static_cast<char>(ch));
            }
        });
        m_capturedOpaque = true;
        return value;
    }
    const memory::Vector<std::string>* write_order(const CObject& object,
                                                   const CContext& c) override {
        if (!writing_recovery())
            return nullptr;
        if (!m_classes.retained(class_name(object.classInfo(), c), *m_pRecovery))
            return nullptr;
        return read_order(object.classInfo(), c);
    }
    void attach_root_provenance(CObject& root) const {
        if (!m_capturedOpaque || root.genericData())
            return;
        auto pData = std::make_unique<CGenericData>();
        pData->format = opaque_format_id();
        pData->stream_provenance = m_pRecovery;
        root.replaceGenericData(std::move(pData));
    }
    void write_payload(std::ostream& out, const CContext& c,
                       const std::function<void(std::ostream&)>& value) override {
        stream_detail::write_framed_value(m_framing, out, c, value);
    }
    void read_payload(std::istream& in, const CContext& c,
                      const std::function<void(std::istream&)>& value) override {
        stream_detail::read_framed_value(m_framing, in, c, value);
    }
    void skip_payload(std::istream& in, const CContext& c) override {
        if (m_framing.skipping() != StreamFieldSkipping::SUPPORTED)
            throw CError("cannot skip unframed binary field");
        m_framing.skip(in, c);
        if (!in)
            throw CError("field codec failed to skip a value");
    }
    /// Finalize producers before their dependencies; never revisit native objects.
    memory::Vector<std::string> encode_sections(std::string objects, const CContext& c) {
        memory::Vector<std::string> sections(3 + m_configuration.extra_sections.size());
        sections[2] = std::move(objects);
        if (m_configuration.magic.empty())
            return sections;
        for (auto i : m_layout.plan.finalization_order()) {
            auto slot = m_layout.slots[i];
            switch (slot) {
            case 2:
                break; // staged by the single traversal
            case 1:
                sections[1] = m_classes.encode_classes(c);
                break;
            case 0:
                sections[0] = m_strings.encode_strings(c);
                break;
            default:
                sections[slot] = encode_extra(m_layout.extra_names[slot - 3], c);
                break;
            }
        }
        return sections;
    }
    /// Populate section services in dependency order before object reconstruction.
    void decode_sections(const memory::Vector<std::string>& sections, const CContext& c,
                         bool dynamic_enabled, SchemaReadMode mode) {
        for (auto i : m_layout.plan.read_order()) {
            auto slot = m_layout.slots[i];
            switch (slot) {
            case 0:
                m_strings.decode_strings(sections[0], c);
                break;
            case 1:
                m_classes.decode_classes(sections[1], c, dynamic_enabled);
                if (mode == SchemaReadMode::RECONCILE_NATIVE)
                    m_classes.validate_dynamic_types(c);
                break;
            case 2:
                break; // reconstruction after schema preparation
            default:
                decode_extra(m_layout.extra_names[slot - 3], sections[slot], c);
                break;
            }
        }
    }
    CBinaryDocumentInfo info() const {
        CBinaryDocumentInfo result;
        result.strings = m_strings.snapshot();
        result.classes = m_classes.classes();
        result.dynamic_types = m_classes.dynamic_types();
        return result;
    }
};
} // namespace lo6rs::serialization::binary_detail
