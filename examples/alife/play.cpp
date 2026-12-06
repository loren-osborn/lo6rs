/** @file
 * @brief Paused/running terminal loop and serialized bookmark editing.
 */
#include "presentation.hpp"
#include "persistence.hpp"
#include "model/bookmark.hpp"
#include "simulation.hpp"
#include "level.hpp"
#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>
#include <sstream>

namespace alife {
void play(CGame& game) {
    validate(game);
    std::mutex mutex;
    bool running_bool = false;
    // All world, catalog, and terminal-output access occurs under this lock.
    // The worker never blocks on stdin, so EOF and quit join safely.
    std::jthread worker([&](std::stop_token stop) {
        while (!stop.stop_requested()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            std::lock_guard lock(mutex);
            if (!running_bool || stop.stop_requested())
                continue;
            try {
                advance(game, 1);
                if (game.m_generation % 10 == 0)
                    display(*game.m_pLevel, &game);
            } catch (const std::exception& e) {
                running_bool = false;
                std::cout << "Error: " << e.what() << '\n';
            }
        }
    });
    auto help = [] {
        std::cout
            << "run | pause | step N | show | edit X Y [terrain|creature] | bookmark X Y "
               "FILE | edit-bookmark FILE [terrain|creature] | edit-zone INDEX | save FILE | quit\n"
            << std::flush;
    };
    display(*game.m_pLevel, &game);
    help();
    for (std::string line; std::getline(std::cin, line);) {
        std::lock_guard lock(mutex);
        std::istringstream cmd(line);
        std::string op;
        cmd >> op;
        try {
            if (op == "quit")
                break;
            if (op == "run") {
                running_bool = true;
                std::cout << localization::translate(
                                 localization::CLocalizedString("Running", "simulation status"))
                          << '\n';
            } else if (op == "pause") {
                running_bool = false;
                std::cout << localization::translate(
                                 localization::CLocalizedString("Paused", "simulation status"))
                          << '\n';
                display(*game.m_pLevel, &game);
            } else if (op == "show")
                display(*game.m_pLevel, &game);
            else {
                require(!running_bool, "pause before editing, stepping or saving");
                if (op == "step") {
                    std::string n;
                    cmd >> n;
                    advance(game, number(n, 0, MAX_GENERATION));
                    display(*game.m_pLevel, &game);
                } else if (op == "bookmark") {
                    std::string xs, ys, path, extra;
                    cmd >> xs >> ys >> path;
                    require(!path.empty() && !(cmd >> extra), "expected bookmark X Y FILE");
                    CBookmark bookmark;
                    bookmark.m_position = {number(xs, 0, game.m_pLevel->m_width - 1),
                                           number(ys, 0, game.m_pLevel->m_height - 1)};
                    save(path, bookmark, true);
                } else if (op == "edit-zone") {
                    std::string index, extra;
                    require(bool(cmd >> index) && !(cmd >> extra) &&
                                !game.m_pLevel->m_terrain.empty(),
                            "expected edit-zone INDEX");
                    auto i =
                        number(index, 0, static_cast<int>(game.m_pLevel->m_terrain.size()) - 1);
                    auto* zone_ptr =
                        dynamic_cast<CFertilityZone*>(game.m_pLevel->m_terrain[i].get());
                    require(zone_ptr, "terrain index is not a fertility zone");
                    inspect_object(game, *zone_ptr, std::cin, std::cout);
                    display(*game.m_pLevel, &game);
                } else if (op == "edit" || op == "edit-bookmark") {
                    std::string kind, extra;
                    int x, y;
                    if (op == "edit-bookmark") {
                        std::string path;
                        cmd >> path >> kind;
                        require(!path.empty(), "missing bookmark path");
                        auto bookmark_ptr = load<CBookmark>(path, true);
                        x = bookmark_ptr->m_position.m_x;
                        y = bookmark_ptr->m_position.m_y;
                        require(inside(*game.m_pLevel, x, y), "bookmark outside current level");
                    } else {
                        std::string xs, ys;
                        cmd >> xs >> ys >> kind;
                        x = number(xs, 0, game.m_pLevel->m_width - 1);
                        y = number(ys, 0, game.m_pLevel->m_height - 1);
                    }
                    require(!(cmd >> extra), "unexpected edit argument");
                    require(kind.empty() || kind == "terrain" || kind == "creature",
                            "unknown object layer");
                    CObject* target_ptr = nullptr;
                    if (kind != "terrain")
                        for (const auto& c : game.m_creatures)
                            if (c->m_x == x && c->m_y == y)
                                target_ptr = c.get();
                    if (!target_ptr && kind != "creature")
                        for (const auto& t : game.m_pLevel->m_terrain)
                            if (!dynamic_cast<CFertilityZone*>(t.get()) && t->m_x == x &&
                                t->m_y == y)
                                target_ptr = t.get();
                    require(target_ptr, "no object at cell");
                    inspect_object(game, *target_ptr, std::cin, std::cout);
                    display(*game.m_pLevel, &game);
                } else if (op == "save") {
                    std::string path;
                    std::getline(cmd >> std::ws, path);
                    require(!path.empty(), "missing save path");
                    validate(game);
                    save(path, game, false);
                } else if (op != "help")
                    throw std::runtime_error("unknown play command");
            }
        } catch (const std::exception& e) {
            std::cout << "Error: " << e.what() << '\n';
        }
        help();
    }
    worker.request_stop();
}
} // namespace alife
