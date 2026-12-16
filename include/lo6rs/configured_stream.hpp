/** @file
 * @brief Prepared serialization plans for documents and exact structural bodies.
 */
#pragma once
#include <lo6rs/configured_binary.hpp>
#include <lo6rs/stream/document.hpp>
#include <lo6rs/serialization/record_layout.hpp>
#include <variant>

namespace lo6rs::serialization {
/// One public document-level configuration and execution interface. Profiles
/// retain their own physical grammar and compatibility identity.
struct CDocumentConfiguration {
    std::variant<CStreamConfiguration, CBinaryConfiguration> m_profile;
    static CDocumentConfiguration text() {
        return {CStreamConfiguration::native(StreamGrammar::TEXT)};
    }
    static CDocumentConfiguration binary() {
        return {CBinaryConfiguration::dictionary()};
    }
    /// Explicit selection of the versioned self-describing Binary candidate.
    static CDocumentConfiguration selfDescribingBinary() {
        return {CBinaryConfiguration::selfDescribing()};
    }
    static CDocumentConfiguration wire() {
        return {CStreamConfiguration::native(StreamGrammar::WIRE)};
    }
    static CDocumentConfiguration packed() {
        return {CBinaryConfiguration::packed()};
    }
};
/// Immutable prepared representation: a compiled Text/Wire or Binary document,
/// or an exact-class structural body. Document-only operations reject a
/// structural body before I/O. Does not infer a grammar from input.
class CPreparedSerializationPlan {
    using RecordPlan = std::shared_ptr<const CReflectedRecordLayout>;
    using Plan = std::variant<CCompiledStreamFormat, CCompiledBinaryFormat, RecordPlan>;
    Plan m_plan;
    static Plan compile(CDocumentConfiguration c) {
        return std::visit(
            [](auto&& profile) -> Plan {
                using P = std::remove_cvref_t<decltype(profile)>;
                if constexpr (std::same_as<P, CStreamConfiguration>)
                    return Plan(std::in_place_type<CCompiledStreamFormat>, std::move(profile));
                else
                    return Plan(std::in_place_type<CCompiledBinaryFormat>, std::move(profile));
            },
            std::move(c.m_profile));
    }

    // Document-only operations must reject before touching the transport.
    template <class Action> decltype(auto) withDocument(Action&& action) const {
        using Result = std::invoke_result_t<Action, const CCompiledStreamFormat&>;
        return std::visit(
            [&](const auto& plan) -> Result {
                if constexpr (std::same_as<std::remove_cvref_t<decltype(plan)>, RecordPlan>)
                    throw CLegacyException(
                        "direct record plan does not support document operation");
                else
                    return std::invoke(action, plan);
            },
            m_plan);
    }
    void requireDocument() const {
        if (directOnly())
            throw CLegacyException("direct record plan does not support document operation");
    }

public:
    /// Reserved application-facing mode IDs, not physical format identifiers.
    enum DefaultSerializationTypes : unsigned int { TEXT = 0, BINARY = 1, WIRE = 2 };
    explicit CPreparedSerializationPlan(CDocumentConfiguration c) : m_plan(compile(std::move(c))) {}
    /// Trusted structural plan, limited to exact-class direct object operations.
    explicit CPreparedSerializationPlan(const CReflectedRecordLayout& layout)
        : m_plan(layout.prepare()) {}
    bool nativeTextClassBodies() const noexcept {
        const auto* plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan);
        return plan_ptr && plan_ptr->nativeTextClassBodies();
    }
    /// Native grammar eligible for opt-in definite embedded body selection.
    const CFormat* binaryInlineGrammar() const noexcept {
        if (const auto* binary_ptr = std::get_if<CCompiledBinaryFormat>(&m_plan))
            return binary_ptr->binaryInlineBodies() ? &format<CBinary>() : nullptr;
        if (const auto* stream_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return stream_ptr->binaryInlineBodies() ? &format<CWire>() : nullptr;
        return nullptr;
    }
    bool dictionaryInlineBodies() const noexcept {
        const auto* binary_ptr = std::get_if<CCompiledBinaryFormat>(&m_plan);
        return binary_ptr && binary_ptr->dictionaryInlineBodies();
    }
    bool directOnly() const noexcept {
        return std::holds_alternative<RecordPlan>(m_plan);
    }
    /// Return a structural body snapshot; ordinary document plans are not bodies.
    std::shared_ptr<const CReflectedRecordLayout> inlineLayout() const {
        if (const auto* record_ptr = std::get_if<RecordPlan>(&m_plan))
            return *record_ptr;
        throw CLegacyException("document plan cannot be used as an inline structural body");
    }
    /// Direct structural plans do not yet have portable document configurations.
    CDocumentConfiguration configuration() const {
        return withDocument(
            [](const auto& p) -> CDocumentConfiguration { return {p.configuration()}; });
    }
    /// Query the selected body mechanism, not the requested mode ID. Child
    /// bodies and existing provenance checks remain authoritative at execution.
    CObjectMetadataCoverage metadataCoverage(const CContext& c = {}) const {
        if (const auto* record_ptr = std::get_if<RecordPlan>(&m_plan))
            return (*record_ptr)->metadataCoverage();
        return withDocument([&](const auto& p) { return p.metadataCoverage(c); });
    }
    /// Structural reader-knowledge analysis; legacy Text/Wire are not modeled yet.
    std::optional<CKnowledgePlan> readerKnowledge() const {
        if (const auto* binary_ptr = std::get_if<CCompiledBinaryFormat>(&m_plan))
            return binary_ptr->readerKnowledge();
        return std::nullopt;
    }
    void writeGraph(std::ostream& out, const CObject& root, const CContext& c = {}) const {
        withDocument([&](const auto& p) { p.writeGraph(out, root, c); });
    }
    void writeGraph(std::ostream& out, const CObjectGraph& graph, const CContext& c = {}) const {
        withDocument([&](const auto& p) { p.writeGraph(out, graph, c); });
    }
    CObjectGraph readGraph(std::istream& in, const CContext& c = {}) const {
        return withDocument([&](const auto& p) { return p.readGraph(in, c); });
    }
    std::shared_ptr<CObject>
    readTree(std::istream& in, const CContext& c = {},
             const CClassInfo& expected = CObject::GetStaticClassInfo()) const {
        return withDocument([&](const auto& p) { return p.readTree(in, c, expected); });
    }
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSection(std::istream& in, std::size_t size, const CContext& c = {},
                    const CClassInfo& expected = CObject::GetStaticClassInfo()) const {
        return withDocument(
            [&](const auto& p) { return p.readTreeSection(in, size, c, expected); });
    }
    void readObject(std::istream& in, std::size_t size, CObject& object,
                    const CContext& c = {}) const {
        if (auto record_ptr = std::get_if<RecordPlan>(&m_plan))
            (*record_ptr)->readObject(in, size, object, c);
        else
            withDocument([&](const auto& p) { p.readObject(in, size, object, c); });
    }
    CObjectGraph readGraphStrict(std::istream& in, const CContext& c = {}) const {
        return withDocument([&](const auto& p) { return p.readGraphStrict(in, c); });
    }
    void writeTree(std::ostream& out, const CObject& root, const CContext& c = {}) const {
        withDocument([&](const auto& p) { p.writeTree(out, root, c); });
    }
    std::shared_ptr<CObject>
    readTreeStrict(std::istream& in, const CContext& c = {},
                   const CClassInfo& expected = CObject::GetStaticClassInfo()) const {
        return withDocument([&](const auto& p) { return p.readTreeStrict(in, c, expected); });
    }
    template <class... Bases>
    CObjectGraph readGraphPermissive(std::istream& in, const CContext& c = {}) const {
        requireDocument();
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readGraphPermissive<Bases...>(in, c);
        return std::get<CCompiledBinaryFormat>(m_plan).readGraph(
            in, detail::permissive_read_options<Bases...>(c));
    }
    template <class... Bases>
    std::shared_ptr<CObject>
    readTreePermissive(std::istream& in, const CContext& c = {},
                       const CClassInfo& expected = CObject::GetStaticClassInfo()) const {
        requireDocument();
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readTreePermissive<Bases...>(in, c, expected);
        return std::get<CCompiledBinaryFormat>(m_plan).readTree(
            in, detail::permissive_read_options<Bases...>(c), expected);
    }
    std::string encodeTreeSection(std::span<const CObject* const> roots,
                                  const CContext& c = {}) const {
        return withDocument([&](const auto& p) { return p.encodeTreeSection(roots, c); });
    }
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSectionStrict(std::istream& in, std::size_t size, const CContext& c = {},
                          const CClassInfo& expected = CObject::GetStaticClassInfo()) const {
        return withDocument(
            [&](const auto& p) { return p.readTreeSectionStrict(in, size, c, expected); });
    }
    template <class... Bases>
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSectionPermissive(std::istream& in, std::size_t size, const CContext& c = {},
                              const CClassInfo& expected = CObject::GetStaticClassInfo()) const {
        requireDocument();
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readTreeSectionPermissive<Bases...>(in, size, c, expected);
        return std::get<CCompiledBinaryFormat>(m_plan).readTreeSection(
            in, size, detail::permissive_read_options<Bases...>(c), expected);
    }

    std::string encodeObject(const CObject& object, const CContext& c = {}) const {
        if (auto record_ptr = std::get_if<RecordPlan>(&m_plan))
            return (*record_ptr)->encodeObject(object, c);
        return withDocument([&](const auto& p) { return p.encodeObject(object, c); });
    }
    void readObjectStrict(std::istream& in, std::size_t size, CObject& object,
                          const CContext& c = {}) const {
        if (auto record_ptr = std::get_if<RecordPlan>(&m_plan))
            (*record_ptr)->readObject(in, size, object, detail::strict_read_options(c));
        else
            withDocument([&](const auto& p) { p.readObjectStrict(in, size, object, c); });
    }
    template <class... Bases>
    void readObjectPermissive(std::istream& in, std::size_t size, CObject& object,
                              const CContext& c = {}) const {
        requireDocument();
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readObjectPermissive<Bases...>(in, size, object, c);
        std::get<CCompiledBinaryFormat>(m_plan).readObject(
            in, size, object, detail::permissive_read_options<Bases...>(c));
    }
};
inline const CPreparedSerializationPlan& default_stream_text() {
    static const CPreparedSerializationPlan p(CDocumentConfiguration::text());
    return p;
}
inline const CPreparedSerializationPlan& default_stream_binary() {
    static const CPreparedSerializationPlan p(CDocumentConfiguration::binary());
    return p;
}
inline const CPreparedSerializationPlan& default_stream_wire() {
    static const CPreparedSerializationPlan p(CDocumentConfiguration::wire());
    return p;
}
} // namespace lo6rs::serialization
