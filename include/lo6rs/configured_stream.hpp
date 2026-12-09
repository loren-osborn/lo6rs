/** @file
 * @brief Common compiled document facade for Text, Wire and composed Binary.
 */
#pragma once
#include <lo6rs/configured_binary.hpp>
#include <lo6rs/stream/document.hpp>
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
/// Dispatch a common document API to its selected compiled physical profile.
/// Does not change the native configured format inventory or infer a grammar from input.
class CCompiledDocumentFormat {
    using Plan = std::variant<CCompiledStreamFormat, CCompiledBinaryFormat>;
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

public:
    /// Reserved application-facing mode IDs, not physical format identifiers.
    enum DefaultSerializationTypes : unsigned int { TEXT = 0, BINARY = 1, WIRE = 2 };
    explicit CCompiledDocumentFormat(CDocumentConfiguration c) : m_plan(compile(std::move(c))) {}
    CDocumentConfiguration configuration() const {
        return std::visit(
            [](const auto& p) -> CDocumentConfiguration { return {p.configuration()}; }, m_plan);
    }
    /// Structural reader-knowledge analysis; legacy Text/Wire are not modeled yet.
    std::optional<CKnowledgePlan> readerKnowledge() const {
        if (const auto* binary_ptr = std::get_if<CCompiledBinaryFormat>(&m_plan))
            return binary_ptr->readerKnowledge();
        return std::nullopt;
    }
    void writeGraph(std::ostream& out, const CObject& root, const CContext& c = {}) const {
        std::visit([&](const auto& p) { p.writeGraph(out, root, c); }, m_plan);
    }
    void writeGraph(std::ostream& out, const CObjectGraph& graph, const CContext& c = {}) const {
        std::visit([&](const auto& p) { p.writeGraph(out, graph, c); }, m_plan);
    }
    CObjectGraph readGraph(std::istream& in, const CContext& c = {}) const {
        return std::visit([&](const auto& p) { return p.readGraph(in, c); }, m_plan);
    }
    std::shared_ptr<CObject>
    readTree(std::istream& in, const CContext& c = {},
             const CClassInfo& expected = CObject::staticClassInfo()) const {
        return std::visit([&](const auto& p) { return p.readTree(in, c, expected); }, m_plan);
    }
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSection(std::istream& in, std::size_t size, const CContext& c = {},
                    const CClassInfo& expected = CObject::staticClassInfo()) const {
        return std::visit([&](const auto& p) { return p.readTreeSection(in, size, c, expected); },
                          m_plan);
    }
    void readObject(std::istream& in, std::size_t size, CObject& object,
                    const CContext& c = {}) const {
        std::visit([&](const auto& p) { p.readObject(in, size, object, c); }, m_plan);
    }
    CObjectGraph readGraphStrict(std::istream& in, const CContext& c = {}) const {
        return std::visit([&](const auto& p) { return p.readGraphStrict(in, c); }, m_plan);
    }
    void writeTree(std::ostream& out, const CObject& root, const CContext& c = {}) const {
        std::visit([&](const auto& p) { p.writeTree(out, root, c); }, m_plan);
    }
    std::shared_ptr<CObject>
    readTreeStrict(std::istream& in, const CContext& c = {},
                   const CClassInfo& expected = CObject::staticClassInfo()) const {
        return std::visit([&](const auto& p) { return p.readTreeStrict(in, c, expected); }, m_plan);
    }
    template <class... Bases>
    CObjectGraph readGraphPermissive(std::istream& in, const CContext& c = {}) const {
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readGraphPermissive<Bases...>(in, c);
        return std::get<CCompiledBinaryFormat>(m_plan).readGraph(
            in, detail::permissive_read_options<Bases...>(c));
    }
    template <class... Bases>
    std::shared_ptr<CObject>
    readTreePermissive(std::istream& in, const CContext& c = {},
                       const CClassInfo& expected = CObject::staticClassInfo()) const {
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readTreePermissive<Bases...>(in, c, expected);
        return std::get<CCompiledBinaryFormat>(m_plan).readTree(
            in, detail::permissive_read_options<Bases...>(c), expected);
    }
    std::string encodeTreeSection(std::span<const CObject* const> roots,
                                  const CContext& c = {}) const {
        return std::visit([&](const auto& p) { return p.encodeTreeSection(roots, c); }, m_plan);
    }
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSectionStrict(std::istream& in, std::size_t size, const CContext& c = {},
                          const CClassInfo& expected = CObject::staticClassInfo()) const {
        return std::visit(
            [&](const auto& p) { return p.readTreeSectionStrict(in, size, c, expected); }, m_plan);
    }
    template <class... Bases>
    memory::Vector<std::shared_ptr<CObject>>
    readTreeSectionPermissive(std::istream& in, std::size_t size, const CContext& c = {},
                              const CClassInfo& expected = CObject::staticClassInfo()) const {
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readTreeSectionPermissive<Bases...>(in, size, c, expected);
        return std::get<CCompiledBinaryFormat>(m_plan).readTreeSection(
            in, size, detail::permissive_read_options<Bases...>(c), expected);
    }

    std::string encodeObject(const CObject& object, const CContext& c = {}) const {
        return std::visit([&](const auto& p) { return p.encodeObject(object, c); }, m_plan);
    }
    void readObjectStrict(std::istream& in, std::size_t size, CObject& object,
                          const CContext& c = {}) const {
        std::visit([&](const auto& p) { p.readObjectStrict(in, size, object, c); }, m_plan);
    }
    template <class... Bases>
    void readObjectPermissive(std::istream& in, std::size_t size, CObject& object,
                              const CContext& c = {}) const {
        if (auto plan_ptr = std::get_if<CCompiledStreamFormat>(&m_plan))
            return plan_ptr->template readObjectPermissive<Bases...>(in, size, object, c);
        std::get<CCompiledBinaryFormat>(m_plan).readObject(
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
