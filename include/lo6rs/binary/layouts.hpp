/** @file
 * @brief Semantic class/type layouts and inspected document metadata.
 */
#pragma once
#include <lo6rs/memory.hpp>
#include <array>
#include <optional>
#include <string>

namespace lo6rs::serialization {
/// Semantic wire shape, not native memory layout or RTTI. Custom descriptors
/// must supply a stable shape identifier and parameters for their own codecs.
struct CBinaryTypeLayout {
    std::string tag;
    memory::Vector<std::string> m_settings;
    memory::Vector<CBinaryTypeLayout> children;
    bool operator==(const CBinaryTypeLayout&) const = default;
};
struct CBinaryPropertyLayout {
    std::string name;
    CBinaryTypeLayout type;
    bool operator==(const CBinaryPropertyLayout&) const = default;
};
/// Parent-first class entry with only locally declared serialized properties.
struct CBinaryClassLayout {
    std::string name;
    std::optional<std::size_t> parent;
    memory::Vector<CBinaryPropertyLayout> properties;
};
/// Inspected dictionaries and physical section offsets; no native objects are created.
struct CBinaryDocumentInfo {
    memory::Vector<std::string> strings;
    memory::Vector<CBinaryClassLayout> classes;
    memory::Vector<CBinaryPropertyLayout> dynamic_types;
    std::array<std::uint64_t, 3> m_sectionOffsets{};
    memory::Map<std::string, std::uint64_t> m_extraSectionOffsets;
    std::uint64_t size{};
};
} // namespace lo6rs::serialization
