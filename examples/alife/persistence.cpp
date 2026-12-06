/** @file
 * @brief Format selection, serialization, new-file writes and lazy level discovery.
 */
#include "persistence.hpp"
#include "level.hpp"
#include <lo6rs/filesystem_catalog.hpp>
#include <sstream>

namespace alife {
const CFormat& file_format(const fs::path& path) {
    if (path.extension() == ".bin")
        return format<CBinary>();
    if (path.extension() == ".wire")
        return format<CWire>();
    return format<CText>();
}
std::string encode(const CObject& object, const CFormat& f, bool level_bool, bool canonical_bool,
                   bool legacy_level_bool) {
    std::ostringstream out(std::ios::binary);
    if (level_bool && !legacy_level_bool && f.m_pTreeClassWrite)
        write_tree(out, object, f, context(false, legacy_level_bool));
    else if (level_bool)
        write_object(out, object, f, context(false, legacy_level_bool));
    else
        write_graph(out, object, f, context(canonical_bool));
    return out.str();
}
void write_new(const fs::path& path, std::string_view bytes) {
    // Never overwrite even an earlier save or a baseline level. This demo
    // intentionally uses new output paths instead of atomic replacement.
    require(!fs::exists(path) && !fs::is_symlink(path), "output already exists: " + path.string());
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    require(bool(out), "cannot write output: " + path.string());
}
void save(const fs::path& path, const CObject& object, bool level_bool, bool legacy_level_bool) {
    write_new(path, encode(object, file_format(path), level_bool, false, legacy_level_bool));
}
std::shared_ptr<CLevel> clone_level(const CLevel& level) {
    auto bytes = encode(level, format<CText>(), true);
    std::istringstream in(bytes);
    return decode<CLevel>(in, format<CText>(), true);
}
void discover(const fs::path& directory) {
    discover_directory(
        levels(), directory,
        [](const fs::path& path) -> std::optional<std::string> {
            if (path.extension() != ".level")
                return {};
            auto name = path.filename().generic_string();
            return name;
        },
        [](const fs::path& path) {
            auto level_ptr = load<CLevel>(path, true);
            validate(*level_ptr);
            return std::make_unique<CLevelAsset>(CLevelAsset{level_ptr});
        });
    levels().seal();
}
} // namespace alife
