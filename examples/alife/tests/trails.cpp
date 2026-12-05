/** @file
 * @brief Mutable image and diffusion contracts.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_trails() {
    auto game = trail_demo();
    auto& field = game->m_trails;
    require(field.m_pixels.m_bytes.size() == 144 && field.m_palette.m_bytes.size() == 1024,
            "missing trail raster");
    const auto original = encode(*game, format<CBinary>(), false, true);
    {
        auto probe = trail_demo();
        auto& level = *probe->m_pLevel;
        auto& bytes = probe->m_trails.m_pixels.m_bytes;
        const int p = cell(level, 5, 5), q = cell(level, 6, 5);
        bytes[p] = 80;
        diffuse(*probe, level);
        require(bytes[p] == 38 && bytes[q] == 8 && bytes[cell(level, 4, 4)] == 0,
                "diffusion or decay changed");
        auto& creature = *probe->m_creatures.front();
        require(trail_bias(*probe, creature, q, p) == 15, "trail attraction not applied");
        probe->m_policy = TrailPolicy::AVOID;
        require(trail_bias(*probe, creature, q, p) == -15, "trail avoidance not applied");
        probe->m_policy = TrailPolicy::IGNORE;
        require(trail_bias(*probe, creature, q, p) == 0, "ignored trail still affects movement");
        probe->m_kernel = {};
        bool rejected = false;
        try {
            validate(*probe);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "all-zero diffusion kernel accepted");
        probe->m_kernel = game->m_kernel;
        probe->m_trails.m_width += 1;
        rejected = false;
        try {
            validate(*probe);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "wrong raster dimensions accepted");
    }
    for (auto f : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::istringstream input(encode(*game, *f, false));
        auto restored = decode<CTrailGame>(input, *f, false);
        validate(*restored);
        require(encode(*restored, format<CBinary>(), false, true) == original,
                "trail checkpoint changed");
        {
            editor::CSession edit;
            edit.select(*restored);
            edit.editPath("kernel", {1, 1}, 8);
            require(restored->m_kernel[1][1] == 8 && edit.undo() && restored->m_kernel == game->m_kernel,
                    "nested diffusion kernel edit/undo");
            edit.edit("label", CString(""));
            require(restored->m_label.c_str() && *restored->m_label.c_str() == '\0' && edit.undo() &&
                        !restored->m_label.c_str(),
                    "null versus empty label undo");
            edit.edit("sensitivity", 0.25);
            require(restored->m_sensitivity == 0.25 && edit.undo() && restored->m_sensitivity == 0.5,
                    "floating-point edit/undo");
            edit.edit("policy", TrailPolicy::AVOID);
            require(restored->m_policy == TrailPolicy::AVOID && edit.undo() &&
                        restored->m_policy == TrailPolicy::FOLLOW,
                    "enum edit/undo");
            auto changed = field;
            changed.m_pixels.m_bytes[0] = 255;
            edit.edit("trails", changed);
            require(restored->m_trails == changed && edit.undo() && restored->m_trails == field,
                    "raster snapshot undo");
            changed.m_palette.m_bytes.clear();
            bool rejected = false;
            try {
                edit.edit("trails", changed);
            } catch (const std::exception&) {
                rejected = true;
            }
            require(rejected && restored->m_trails == field, "invalid raster edit mutated field");
        }
        require(encode(*restored, format<CBinary>(), false, true) == original,
                "editor changed checkpoint");
        alife::advance(*restored, 20);
        require(restored->m_trails != field && restored->m_history.m_bytes.size() == 20 &&
                    restored->m_history.m_bytes.back() > 0,
                "trail simulation did not change raster");
        std::istringstream checkpoint(encode(*restored, *f, false));
        auto resumed = decode<CTrailGame>(checkpoint, *f, false);
        alife::advance(*restored, 30);
        alife::advance(*resumed, 30);
        require(encode(*restored, format<CBinary>(), false, true) ==
                    encode(*resumed, format<CBinary>(), false, true),
                "trail replay diverged");
    }
    require(encode(*game, format<CBinary>(), false, true) == original,
            "branch mutated original trail raster");
    auto long_run = trail_demo();
    alife::advance(*long_run, 300);
    require(long_run->m_history.m_bytes.size() == 256, "trail history not bounded");
    std::cout << "ALife mutable trail fields PASS\n";
}

// Verify inheritance, mutation, editing, and format-independent replay.
} // namespace alife
