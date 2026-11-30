/** @file
 * @brief Semantic class/type layouts and inspected document metadata.
 */
#pragma once
#include <lo6rs/memory.hpp>
#include <array>
#include <optional>
#include <string>

namespace lo6rs::serialization {
// Semantic wire shape, not native memory layout or RTTI. Custom descriptors
// must supply a stable shape identifier and parameters for their own codecs.
struct BinaryTypeLayout {
    std::string tag;
    memory::Vector<std::string> settings;
    memory::Vector<BinaryTypeLayout> children;
    bool operator==(const BinaryTypeLayout&) const = default;
};
struct BinaryPropertyLayout {
    std::string name;
    BinaryTypeLayout type;
    bool operator==(const BinaryPropertyLayout&) const = default;
};
struct BinaryClassLayout {
    std::string name;
    std::optional<std::size_t> parent;
    memory::Vector<BinaryPropertyLayout> properties;
};
struct BinaryDocumentInfo {
    memory::Vector<std::string> strings;
    memory::Vector<BinaryClassLayout> classes;
    memory::Vector<BinaryPropertyLayout> dynamic_types;
    std::array<std::uint64_t, 3> section_offsets{};
    memory::Map<std::string, std::uint64_t> extra_section_offsets;
    std::uint64_t size{};
};
} // namespace lo6rs::serialization
