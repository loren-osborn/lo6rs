/** @file
 * @brief Terminal presentation, argument parsing and localized UI commands.
 */
#pragma once
#include "model/world.hpp"
#include "support.hpp"
#include <lo6rs/localization.hpp>

namespace alife {
void display(const CLevel& level, const CGame* game_ptr = nullptr);
int number(std::string_view value, int min, int max);
std::uint32_t seed_number(std::string_view value);
void show_metadata(const fs::path& directory, std::optional<std::string_view> name = {});
void extract_localization(const fs::path& levels_directory, const fs::path& output);
void write_language_pack(const fs::path& path);
void inspect_object(CGame& game, CObject& object, std::istream& in, std::ostream& out);
void play(CGame& game);

// Keep the selected pack alive until after play's worker joins.
class CLanguageSelection {
    localization::CLanguagePack m_pack;

public:
    explicit CLanguageSelection(const char* path_ptr);
    ~CLanguageSelection();
    CLanguageSelection(const CLanguageSelection&) = delete;
    CLanguageSelection& operator=(const CLanguageSelection&) = delete;
};
} // namespace alife
