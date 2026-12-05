/** @file
 * @brief Owning reconstructed graph, original identities and recovery evidence.
 */
#pragma once
#include <lo6rs/serialization.hpp>

namespace lo6rs::serialization {
namespace detail {
class CGraphReadSession;
}
/// Owns one shared reference to each reconstructed node. Raw pointer fields remain borrowed.
class CObjectGraph {
    memory::Vector<std::shared_ptr<CObject>> m_nodes;
    memory::Vector<std::string> m_identities;
    ObjectIdentityEncoding m_encoding = ObjectIdentityEncoding::SEQUENTIAL;
    memory::String m_identityFormat;
    friend class detail::CGraphReadSession;
    friend class CCompiledBinaryFormat;
    std::shared_ptr<const COpaqueStreamProvenance> m_pStreamProvenance;
    memory::Vector<std::shared_ptr<const CUnknownClass>> m_unknownClasses;
    memory::Vector<std::shared_ptr<const CUnknownPropertySet>> m_unknownPropertySets;
    void finalize_unknown_definitions(const CFormat& f, const CContext& c) {
        detail::CUnknownPopulationBuilder::finalize(m_nodes, f, c, m_unknownClasses,
                                                   m_unknownPropertySets);
    }

public:
    const auto& unknown_classes() const noexcept {
        return m_unknownClasses;
    }
    const auto& unknown_property_sets() const noexcept {
        return m_unknownPropertySets;
    }
    std::size_t size() const noexcept {
        return m_nodes.size();
    }
    const std::string& identity(std::size_t i) const {
        return m_identities.at(i);
    }
    ObjectIdentityEncoding identity_encoding() const noexcept {
        return m_encoding;
    }
    std::string_view identity_format() const noexcept {
        return m_identityFormat;
    }
    CObject& at(std::size_t i) {
        return *m_nodes.at(i);
    }
    const CObject& at(std::size_t i) const {
        return *m_nodes.at(i);
    }
    CObject& root() {
        return at(0);
    }
    const CObject& root() const {
        return at(0);
    }
    std::shared_ptr<CObject> shared_at(std::size_t i) {
        return m_nodes.at(i);
    }
    std::shared_ptr<const CObject> shared_at(std::size_t i) const {
        return m_nodes.at(i);
    }
    std::shared_ptr<CObject> shared_root() {
        return shared_at(0);
    }
    std::shared_ptr<const CObject> shared_root() const {
        return shared_at(0);
    }
};
} // namespace lo6rs::serialization
