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
void display(const CLevel& level, const CGame* game) {
    auto terrain = grid(level);
    std::string cells(terrain.size(), '.');
    const auto nutrients = fertility(level);
    for (std::size_t i = 0; i < terrain.size(); ++i)
        if (terrain[i])
            cells[i] = terrain[i]->glyph();
        else if (!nutrients.empty() && nutrients[i] > 0)
            cells[i] = ':';
    int grazers = 0, hunters = 0;
    if (game)
        for (const auto& c : game->creatures) {
            char glyph = dynamic_cast<const CCooperativeCreature*>(c.get()) ? 'C' : c->glyph();
            if (auto ecological = dynamic_cast<const CEcologicalCreature*>(c.get());
                ecological && !hunter(*c)) {
                const auto& color = ecological->color;
                if (color.m_r > color.m_g && color.m_r > color.m_b)
                    glyph = 'r';
                else if (color.m_b > color.m_r && color.m_b > color.m_g)
                    glyph = 'b';
            }
            cells[cell(level, c->x, c->y)] = glyph;
            (hunter(*c) ? hunters : grazers)++;
        }
    std::cout << localization::translate(localization::CLocalizedString(level.title, "level title"));
    if (game)
        std::cout << " generation=" << game->generation << " grazers=" << grazers
                  << " hunters=" << hunters
                  << " births=" << game->next_id - 1 - level.grazer_start - level.hunter_start
                  << " rng=" << game->rng;
    std::cout << '\n';
    if (game) {
        if (auto reproductive = dynamic_cast<const CReproductiveGame*>(game)) {
            std::array<int, 3> strategies{};
            for (const auto& c : game->creatures)
                if (auto individual = dynamic_cast<const CReproductiveCreature*>(c.get()))
                    ++strategies.at(static_cast<std::size_t>(individual->reproduction_mode));
            std::cout << "Grazer strategies (clonal facultative sexual): " << strategies[0] << ' '
                      << strategies[1] << ' ' << strategies[2]
                      << " | clonal births=" << reproductive->clonal_births
                      << " sexual births=" << reproductive->sexual_births
                      << " strategy mutations=" << reproductive->strategy_mutations << '\n';
        }
        std::array<int, 7> grazer_response{}, hunter_response{};
        std::array<int, 4> emission{};
        int count = 0;
        for (const auto& c : game->creatures)
            if (auto evolving = dynamic_cast<const CEvolvingTrailCreature*>(c.get())) {
                ++count;
                auto& response = hunter(*c) ? hunter_response : grazer_response;
                ++response.at(static_cast<std::size_t>(evolving->trail_response + 3));
                if (!hunter(*c))
                    ++emission.at(static_cast<std::size_t>(evolving->emission));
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
    for (int x = 0; x < level.width; ++x)
        std::cout << (x / 10 ? char('0' + x / 10) : ' ');
    std::cout << "\n   ";
    for (int x = 0; x < level.width; ++x)
        std::cout << x % 10;
    std::cout << '\n';
    for (int y = 0; y < level.height; ++y)
        std::cout << (y < 10 ? " " : "") << y << ' ' << cells.substr(y * level.width, level.width)
                  << '\n';
    for (std::size_t i = 0; i < level.terrain.size(); ++i)
        if (auto zone = dynamic_cast<const CFertilityZone*>(level.terrain[i].get()))
            std::cout << "zone " << i << ": bonus=" << zone->bonus
                      << " vertices=" << zone->vertices.size() << '\n';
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
    for (const auto* ref : node.m_references)
        out << indent << "  -> " << ref->m_programmatic << '\n';
    for (const auto* child : node.m_children)
        print_metadata(*child, out, depth + 1);
}
void show_metadata(const fs::path& directory, std::optional<std::string_view> name) {
    discover(directory);
    std::optional<LevelRef> retained;
    if (name) {
        retained.emplace(levels().findCanonicalId(*name));
        (void)(*retained)->data; // intentionally load only this level
    }
    metadata::CSnapshot snapshot;
    print_metadata(snapshot.root(), std::cout);
}
} // namespace alife
