/** @file
 * @brief Per-document codec dispatch, dictionary coordination and opaque recovery.
 */
#pragma once
#include <lo6rs/binary/class_dictionary.hpp>
#include <lo6rs/binary/string_dictionary.hpp>
#include <lo6rs/binary/plan.hpp>

namespace lo6rs::serialization::binary_detail {
enum class SchemaReadMode { inspect_only, reconcile_native };
/// Coordinates one read or write; owns dictionaries and borrows immutable codecs.
class Session final : public CBinaryDocumentSession {
    const CBinaryConfiguration& f_;
    const CSectionLayout& layout_;
    StreamDirection direction_;
    const CStreamIndexCodec& index_;
    const CStreamIndexCodec& collection_;
    const CStreamFieldCodec& framing_;
    CStreamSectionStates extra_states_;
    StringDictionary strings_;
    StreamValueSession values_;
    CClassDictionary classes_;
    std::shared_ptr<const RecoveryProvenance> recovery_;
    bool captured_opaque_ = false;

    void put_index(std::ostream& s, std::size_t n) const {
        index_.write(s, n);
    }
    std::size_t get_index(std::istream& s) const {
        return index_.read(s);
    }
    const RecoveryProvenance* writing_recovery() const noexcept {
        return direction_ == StreamDirection::write ? recovery_.get() : nullptr;
    }

public:
    Session(const CBinaryConfiguration& f, const CCompiledStreamValues& plan,
            const CSectionLayout& layout, const CStreamIndexCodec& index,
            const CStreamIndexCodec& collection, const CStreamFieldCodec& framing,
            StreamDirection direction, const Context& limits)
        : f_(f), layout_(layout), direction_(direction), index_(index), collection_(collection),
          framing_(framing), strings_(f.string_offsets, index),
          values_(plan,
                  {f.uses_string_dictionary() ? &strings_ : nullptr, &index_, &extra_states_}),
          classes_(f, index, framing, values_, limits) {
        for (std::size_t i = 0; i < f.extra_sections.size(); ++i)
            extra_states_.add(layout.extra_names[i],
                              f.extra_sections[i]->create(direction, limits));
    }
    std::string encode_extra(std::string_view name, const Context& c) {
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::CLimitedOutput limited(&buffer, remaining);
        std::ostream out(&limited);
        extra_states_.at(name).write(out, c, values_.services());
        if (!out)
            throw Error("invalid custom stream section");
        return std::move(buffer).str();
    }
    void decode_extra(std::string_view name, const std::string& bytes, const Context& c) {
        std::istringstream in(bytes);
        extra_states_.at(name).read(in, c, values_.services());
        require_end(in);
    }
    const StreamValueSession& values() const noexcept {
        return values_;
    }
    BinaryIntegerEncoding integer_encoding() const noexcept override {
        return f_.integers;
    }
    bool requires_document_end() const noexcept override {
        return !f_.magic.empty();
    }
    void write_count(std::ostream& out, std::size_t n) override {
        collection_.write(out, n);
    }
    std::size_t read_count(std::istream& in) override {
        return collection_.read(in);
    }
    void write_reference(std::ostream& out, std::string_view id, const Context& c) override {
        if (f_.references == BinaryReferenceEncoding::numeric)
            put_index(out, detail::address_identity(id));
        else if (c.object_identity == ObjectIdentityEncoding::address32)
            Codec<std::uint32_t, Binary>::write(out, detail::address_identity(id), c);
        else
            write_string(out, id, c);
    }
    std::string read_reference(std::istream& in, const Context& c) override {
        if (f_.references == BinaryReferenceEncoding::numeric ||
            c.object_identity == ObjectIdentityEncoding::address32) {
            auto n = f_.references == BinaryReferenceEncoding::numeric
                         ? get_index(in)
                         : Codec<std::uint32_t, Binary>::read(in, c);
            return n ? std::to_string(n) : std::string{};
        }
        return read_string(in, c);
    }
    void write_string(std::ostream& out, std::string_view value, const Context& c,
                      BinaryStringRole role = BinaryStringRole::value) override {
        values_.write_string(out, value, c, role);
    }
    std::string read_string(std::istream& in, const Context& c,
                            BinaryStringRole role = BinaryStringRole::value) override {
        return values_.read_string(in, c, role);
    }
    void write_class(std::ostream& out, std::string_view name, const Context& c) override {
        classes_.write_class(out, name, c, writing_recovery());
    }
    std::string read_class(std::istream& in, const Context& c) override {
        return classes_.read_class(in, c);
    }
    void register_object(const CClassInfo& cls, const Context& c) override {
        classes_.register_object(cls, c, writing_recovery());
    }
    const memory::Vector<std::string>* read_order(const CClassInfo& cls,
                                                  const Context& c) override {
        return classes_.read_order(cls, c, recovery_.get(), direction_);
    }
    void prepare_recovery(const Context& c, RecoveryDocumentKind kind) {
        if (!supports_recovery(f_, c))
            throw Error(
                "configured binary recovery requires the default framed dictionary profile");
        auto state = memory::make_shared<RecoveryProvenance>();
        state->strings = strings_.snapshot();
        state->classes = classes_.classes();
        state->legacy_resource_names = c.legacy_resource_name_domain;
        state->kind = kind;
        recovery_ = std::move(state);
    }
    void seed_recovery(std::shared_ptr<const COpaqueStreamProvenance> state, const Context& c,
                       RecoveryDocumentKind kind) {
        if (!state)
            return;
        recovery_ = std::dynamic_pointer_cast<const RecoveryProvenance>(std::move(state));
        if (!recovery_ || !supports_recovery(f_, c) || recovery_->kind != kind ||
            recovery_->legacy_resource_names != c.legacy_resource_name_domain)
            throw Error("incompatible binary recovery provenance");
        for (const auto& str : recovery_->strings)
            (void)strings_.intern_string(str, c);
        classes_.seed(*recovery_, c);
    }
    std::shared_ptr<const COpaqueStreamProvenance> opaque_provenance() const override {
        return recovery_;
    }
    std::string_view opaque_format_id() const noexcept override {
        return "LO6B:1";
    }
    std::shared_ptr<const COpaqueStreamProvenance> captured_provenance() const noexcept {
        return captured_opaque_ ? recovery_ : nullptr;
    }
    bool accepts_opaque(const CGenericData& data) const noexcept override {
        return writing_recovery() && data.stream_provenance == recovery_ &&
               data.format == opaque_format_id() && !data.unknown_class_name &&
               data.graph_identity_context == (recovery_->kind == RecoveryDocumentKind::graph);
    }
    CGenericValue capture_opaque(std::istream& in, const Context& c) override {
        if (!recovery_ || writing_recovery())
            throw Error("binary opaque capture unavailable");
        CGenericValue value;
        value.kind = CGenericValue::Kind::fragment;
        read_payload(in, c, [&](std::istream& source) {
            for (auto ch = source.rdbuf()->sbumpc(); ch != EOF; ch = source.rdbuf()->sbumpc()) {
                if (value.spelling.size() >= c.max_graph_bytes)
                    throw Error("opaque binary field byte limit exceeded");
                value.spelling.push_back(static_cast<char>(ch));
            }
        });
        captured_opaque_ = true;
        return value;
    }
    const memory::Vector<std::string>* write_order(const CObject& object,
                                                   const Context& c) override {
        if (!writing_recovery())
            return nullptr;
        if (!classes_.retained(class_name(object.class_info(), c), *recovery_))
            return nullptr;
        return read_order(object.class_info(), c);
    }
    void attach_root_provenance(CObject& root) const {
        if (!captured_opaque_ || root.generic_data())
            return;
        auto data = std::make_unique<CGenericData>();
        data->format = opaque_format_id();
        data->stream_provenance = recovery_;
        root.replace_generic_data(std::move(data));
    }
    void write_payload(std::ostream& out, const Context& c,
                       const std::function<void(std::ostream&)>& value) override {
        stream_detail::write_framed_value(framing_, out, c, value);
    }
    void read_payload(std::istream& in, const Context& c,
                      const std::function<void(std::istream&)>& value) override {
        stream_detail::read_framed_value(framing_, in, c, value);
    }
    void skip_payload(std::istream& in, const Context& c) override {
        if (framing_.skipping() != StreamFieldSkipping::supported)
            throw Error("cannot skip unframed binary field");
        framing_.skip(in, c);
        if (!in)
            throw Error("field codec failed to skip a value");
    }
    /// Finalize producers before their dependencies; never revisit native objects.
    memory::Vector<std::string> encode_sections(std::string objects, const Context& c) {
        memory::Vector<std::string> sections(3 + f_.extra_sections.size());
        sections[2] = std::move(objects);
        if (f_.magic.empty())
            return sections;
        for (auto i : layout_.plan.finalization_order()) {
            auto slot = layout_.slots[i];
            switch (slot) {
            case 2:
                break; // staged by the single traversal
            case 1:
                sections[1] = classes_.encode_classes(c);
                break;
            case 0:
                sections[0] = strings_.encode_strings(c);
                break;
            default:
                sections[slot] = encode_extra(layout_.extra_names[slot - 3], c);
                break;
            }
        }
        return sections;
    }
    /// Populate section services in dependency order before object reconstruction.
    void decode_sections(const memory::Vector<std::string>& sections, const Context& c,
                         bool dynamic_enabled, SchemaReadMode mode) {
        for (auto i : layout_.plan.read_order()) {
            auto slot = layout_.slots[i];
            switch (slot) {
            case 0:
                strings_.decode_strings(sections[0], c);
                break;
            case 1:
                classes_.decode_classes(sections[1], c, dynamic_enabled);
                if (mode == SchemaReadMode::reconcile_native)
                    classes_.validate_dynamic_types(c);
                break;
            case 2:
                break; // reconstruction after schema preparation
            default:
                decode_extra(layout_.extra_names[slot - 3], sections[slot], c);
                break;
            }
        }
    }
    CBinaryDocumentInfo info() const {
        CBinaryDocumentInfo result;
        result.strings = strings_.snapshot();
        result.classes = classes_.classes();
        result.dynamic_types = classes_.dynamic_types();
        return result;
    }
};
} // namespace lo6rs::serialization::binary_detail
