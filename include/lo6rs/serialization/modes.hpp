/** @file
 * @brief Application-owned named serialization configurations.
 */
#pragma once
#include <lo6rs/configured_stream.hpp>
#include <map>

namespace lo6rs::serialization {
using DefaultSerializationTypes = CCompiledDocumentFormat::DefaultSerializationTypes;
/// Registry of immutable prepared plans in one unsigned int ID space.
/// Each instance starts with the standard modes. Configure before sharing;
/// concurrent registry mutation requires external synchronization.
class CSerializationRegistry {
public:
    using Plan = std::shared_ptr<const CCompiledDocumentFormat>;

private:
    std::map<unsigned int, Plan> m_modes;
    static Plan prepare(CDocumentConfiguration configuration) {
        return std::make_shared<const CCompiledDocumentFormat>(std::move(configuration));
    }

public:
    CSerializationRegistry() {
        registerMode(DefaultSerializationTypes::TEXT, CDocumentConfiguration::text());
        registerMode(DefaultSerializationTypes::BINARY, CDocumentConfiguration::binary());
        registerMode(DefaultSerializationTypes::WIRE, CDocumentConfiguration::wire());
    }
    /// Return an owning snapshot, valid even after explicit replacement.
    Plan lookup(unsigned int mode) const {
        const auto it = m_modes.find(mode);
        if (it == m_modes.end())
            throw CError("unknown serialization mode");
        return it->second;
    }
    /// Register a new ID; existing IDs (including reserved ones) reject.
    void registerMode(unsigned int mode, CDocumentConfiguration configuration) {
        if (m_modes.contains(mode))
            throw CError("duplicate serialization mode");
        m_modes.emplace(mode, prepare(std::move(configuration)));
    }
    /// Deliberately change an existing mapping, including a standard mode.
    /// A failed preparation leaves the old plan installed.
    void replaceMode(unsigned int mode, CDocumentConfiguration configuration) {
        const auto it = m_modes.find(mode);
        if (it == m_modes.end())
            throw CError("unknown serialization mode");
        it->second = prepare(std::move(configuration));
    }
};
/// Read-only standard registry for consumers without application-specific modes.
inline const CSerializationRegistry& default_serialization_registry() {
    static const CSerializationRegistry registry;
    return registry;
}
} // namespace lo6rs::serialization
