/** @file
 * @brief Document I/O and bounded root-owned ALife reconstruction.
 */
#pragma once
#include "model/world.hpp"
#include "support.hpp"
#include <lo6rs/graph.hpp>
#include <lo6rs/tree.hpp>
#include <fstream>

namespace alife {
CSerializationOptions context(bool canonical_bool = false, bool legacy_level_bool = false);
const CFormat& file_format(const fs::path& path);
std::string encode(const CObject& object, const CFormat& f, bool level_bool,
                   bool canonical_bool = false, bool legacy_level_bool = false);
void write_new(const fs::path& path, std::string_view bytes);
void save(const fs::path& path, const CObject& object, bool level_bool,
          bool legacy_level_bool = false);
std::shared_ptr<CLevel> clone_level(const CLevel& level);
void discover(const fs::path& directory);

template <class T>
std::shared_ptr<T> decode(std::istream& in, const CFormat& f, bool level_bool,
                          bool legacy_level_bool = false) {
    std::shared_ptr<T> root;
    if (level_bool && !legacy_level_bool && f.m_pTreeClassRead) {
        root = std::dynamic_pointer_cast<T>(
            read_tree_strict(in, f, context(false, legacy_level_bool), T::GetStaticClassInfo()));
    } else if (level_bool) {
        root = memory::make_shared<T>();
        read_object_strict(in, *root, f, context(false, legacy_level_bool));
    } else {
        auto graph = read_graph_strict(in, f, context());
        root = std::dynamic_pointer_cast<T>(graph.sharedRoot());
        if (auto game_ptr = dynamic_cast<const CGame*>(root.get()))
            validate_companions(*game_ptr);
        if (auto experiment_ptr = dynamic_cast<const CEvolutionExperiment*>(root.get()))
            for (const auto& entry : experiment_ptr->m_worlds)
                if (entry.second)
                    validate_companions(*entry.second);
    }
    if (f.m_bHumanReadable)
        in >> std::ws;
    require(in.peek() == EOF, "trailing file data");
    require(root != nullptr, "wrong document root");
    // Keep only the root after checking borrowed ecological aliases against
    // owning world membership. Dead creatures can then expire.
    return root;
}
template <class T>
std::shared_ptr<T> load(const fs::path& path, bool level_bool, bool legacy_level_bool = false) {
    std::ifstream in(path, std::ios::binary);
    require(bool(in), "cannot open input: " + path.string());
    require(fs::file_size(path) <= MAX_SAVE_BYTES, "input too large");
    return decode<T>(in, file_format(path), level_bool, legacy_level_bool);
}
} // namespace alife
