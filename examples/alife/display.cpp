/** @file
 * @brief Render transient terrain and living population; print read-only metadata.
 */
#include "presentation.hpp"
#include "level.hpp"
#include "persistence.hpp"
#include "simulation.hpp"
#include <lo6rs/metadata.hpp>
#include <charconv>
#include <iostream>

namespace alife {
void display(const CLevel& level, const CGame* game_ptr) {
    auto terrain = grid(level);
    std::string cells(terrain.size(), '.');
    const auto nutrients = fertility(level);
    for (std::size_t i = 0; i < terrain.size(); ++i)
        if (terrain[i])
            cells[i] = terrain[i]->glyph();
        else if (!nutrients.empty() && nutrients[i] > 0)
            cells[i] = ':';
    int grazers = 0, hunters = 0;
    if (game_ptr)
        for (const auto& c : game_ptr->m_creatures) {
            char glyph = dynamic_cast<const CCooperativeCreature*>(c.get()) ? 'C' : c->glyph();
            if (auto ecological_ptr = dynamic_cast<const CEcologicalCreature*>(c.get());
                ecological_ptr && !hunter(*c)) {
                const auto& color = ecological_ptr->m_color;
                if (color.m_r > color.m_g && color.m_r > color.m_b)
                    glyph = 'r';
                else if (color.m_b > color.m_r && color.m_b > color.m_g)
                    glyph = 'b';
            }
            cells[cell(level, c->m_x, c->m_y)] = glyph;
            (hunter(*c) ? hunters : grazers)++;
        }
    std::cout << localization::translate(
        localization::CLocalizedString(level.m_title, "level title"));
    if (game_ptr)
        std::cout << " generation=" << game_ptr->m_generation << " grazers=" << grazers
                  << " hunters=" << hunters << " births="
                  << game_ptr->m_nextId - 1 - level.m_grazerStart - level.m_hunterStart
                  << " rng=" << game_ptr->m_rng;
    std::cout << '\n';
    if (game_ptr) {
        if (auto reproductive_ptr = dynamic_cast<const CReproductiveGame*>(game_ptr)) {
            std::array<int, 3> strategies{};
            for (const auto& c : game_ptr->m_creatures)
                if (auto individual_ptr = dynamic_cast<const CReproductiveCreature*>(c.get()))
                    ++strategies.at(static_cast<std::size_t>(individual_ptr->m_reproductionMode));
            std::cout << "Grazer strategies (clonal facultative sexual): " << strategies[0] << ' '
                      << strategies[1] << ' ' << strategies[2]
                      << " | clonal births=" << reproductive_ptr->m_clonalBirths
                      << " sexual births=" << reproductive_ptr->m_sexualBirths
                      << " strategy mutations=" << reproductive_ptr->m_strategyMutations << '\n';
        }
        std::array<int, 7> grazer_response{}, hunter_response{};
        std::array<int, 4> emission{};
        int count = 0;
        for (const auto& c : game_ptr->m_creatures)
            if (auto evolving_ptr = dynamic_cast<const CEvolvingTrailCreature*>(c.get())) {
                ++count;
                auto& response = hunter(*c) ? hunter_response : grazer_response;
                ++response.at(static_cast<std::size_t>(evolving_ptr->m_trailResponse + 3));
                if (!hunter(*c))
                    ++emission.at(static_cast<std::size_t>(evolving_ptr->m_emission));
            }
        if (count) {
            auto print_counts = [](std::string_view label, const auto& bins) {
                std::cout << label;
                for (auto n : bins)
                    std::cout << ' ' << n;
                std::cout << '\n';
            };
            print_counts("Grazer response (-3..3):", grazer_response);
            print_counts("Hunter response (-3..3):", hunter_response);
            print_counts("Grazer emission (0..3):", emission);
        }
    }
    std::cout << "   ";
    for (int x = 0; x < level.m_width; ++x)
        std::cout << (x / 10 ? char('0' + x / 10) : ' ');
    std::cout << "\n   ";
    for (int x = 0; x < level.m_width; ++x)
        std::cout << x % 10;
    std::cout << '\n';
    for (int y = 0; y < level.m_height; ++y)
        std::cout << (y < 10 ? " " : "") << y << ' '
                  << cells.substr(y * level.m_width, level.m_width) << '\n';
    for (std::size_t i = 0; i < level.m_terrain.size(); ++i)
        if (auto zone_ptr = dynamic_cast<const CFertilityZone*>(level.m_terrain[i].get()))
            std::cout << "zone " << i << ": bonus=" << zone_ptr->m_bonus
                      << " vertices=" << zone_ptr->m_vertices.m_vertices.size() << '\n';
    std::cout << std::flush;
}
int number(std::string_view value, int min, int max) {
    int result = 0;
    auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), result);
    require(error == std::errc{} && end == value.data() + value.size() && result >= min &&
                result <= max,
            "invalid integer argument");
    return result;
}
std::uint32_t seed_number(std::string_view value) {
    std::uint32_t result = 0;
    auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), result);
    require(error == std::errc{} && end == value.data() + value.size() && result != 0,
            "invalid gameplay seed (expected 1-4294967295)");
    return result;
}
// Only follow the ownership tree; metadata cross-references can form cycles.
static void print_metadata(const metadata::CNode& node, std::ostream& out, std::size_t depth = 0) {
    std::string indent(depth * 2, ' ');
    out << indent << node.m_kind << ": " << node.m_programmatic << " (" << node.m_human << ")\n";
    for (const auto& detail : node.m_details)
        out << indent << "  " << detail << '\n';
    for (const auto* ref_ptr : node.m_references)
        out << indent << "  -> " << ref_ptr->m_programmatic << '\n';
    for (const auto* child_ptr : node.m_children)
        print_metadata(*child_ptr, out, depth + 1);
}
void show_metadata(const fs::path& directory, std::optional<std::string_view> name) {
    discover(directory);
    std::optional<LevelRef> retained;
    if (name) {
        retained.emplace(levels().findCanonicalId(*name));
        (void)(*retained)->m_pData; // intentionally load only this level
    }
    metadata::CSnapshot snapshot;
    print_metadata(snapshot.root(), std::cout);
}
} // namespace alife
