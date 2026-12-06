/** @file
 * @brief Extract executable and level strings; scope selection of a language pack.
 */
#include "presentation.hpp"
#include "persistence.hpp"
#include <sstream>

namespace alife {
// Extraction explicitly selects the executable keys and each level asset.
// The output directory must be new, to avoid overwriting translation work.
void extract_localization(const fs::path& levels_directory, const fs::path& output) {
    using namespace localization;
    require(!fs::exists(output), "localization output directory already exists");
    discover(levels_directory);
    CExtractionCatalog extraction;
    extraction.record(CLocalizedString("Running", "simulation status"));
    extraction.record(CLocalizedString("Paused", "simulation status"));
    for (auto index : levels().ids()) {
        LevelRef ref(index);
        extraction.record(CLocalizedString(ref->m_pData->m_title, "level title"),
                          std::string(levels().itemName(index).m_programmatic));
    }
    extraction.writeFiles(output);
}
void write_language_pack(const fs::path& path) {
    using namespace localization;
    CLanguagePack pack;
    pack.add(CLocalizedString("Maze", "level title"), "Laberinto");
    pack.add(CLocalizedString("Meadow", "level title"), "Pradera");
    pack.add(CLocalizedString("Volcanic springs", "level title"), "Manantiales volcánicos");
    pack.add(CLocalizedString("Running", "simulation status"), "En marcha");
    pack.add(CLocalizedString("Paused", "simulation status"), "En pausa");
    std::ostringstream out(std::ios::binary);
    pack.write(out, file_format(path), context());
    write_new(path, out.str());
}
// Keep the selected pack alive until after play's worker joins. No language
// selection or pack mutation occurs while the simulation is running.
CLanguageSelection::CLanguageSelection(const char* path_ptr) {
    if (!path_ptr)
        return;
    std::ifstream in(path_ptr, std::ios::binary);
    require(bool(in), "cannot open language pack");
    require(fs::file_size(path_ptr) <= (8u << 20), "language pack too large");
    m_pack.read(in, file_format(path_ptr), context());
    if (file_format(path_ptr).m_bHumanReadable)
        in >> std::ws;
    require(in.peek() == EOF, "trailing language pack data");
    localization::select_language(&m_pack);
}
CLanguageSelection::~CLanguageSelection() {
    localization::select_language(nullptr);
}
} // namespace alife
