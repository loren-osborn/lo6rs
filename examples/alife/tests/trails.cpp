/** @file
 * @brief Mutable image and diffusion contracts.
 */
#include "tests/contract_support.hpp"

namespace alife {
void test_trails() {
    auto game_ptr = trail_demo();
    auto& field = game_ptr->m_trails;
    require(field.m_pixels.m_bytes.size() == 144 && field.m_palette.m_bytes.size() == 1024,
            "missing trail raster");
    const auto original = encode(*game_ptr, format<CBinary>(), false, true);
    {
        auto probe_ptr = trail_demo();
        auto& level = *probe_ptr->m_pLevel;
        auto& bytes = probe_ptr->m_trails.m_pixels.m_bytes;
        const int p = cell(level, 5, 5), q = cell(level, 6, 5);
        bytes[p] = 80;
        diffuse(*probe_ptr, level);
        require(bytes[p] == 38 && bytes[q] == 8 && bytes[cell(level, 4, 4)] == 0,
                "diffusion or decay changed");
        auto& creature = *probe_ptr->m_creatures.front();
        require(trail_bias(*probe_ptr, creature, q, p) == 15, "trail attraction not applied");
        probe_ptr->m_policy = TrailPolicy::AVOID;
        require(trail_bias(*probe_ptr, creature, q, p) == -15, "trail avoidance not applied");
        probe_ptr->m_policy = TrailPolicy::IGNORE;
        require(trail_bias(*probe_ptr, creature, q, p) == 0,
                "ignored trail still affects movement");
        probe_ptr->m_kernel = {};
        bool rejected_bool = false;
        try {
            validate(*probe_ptr);
        } catch (const std::exception&) {
            rejected_bool = true;
        }
        require(rejected_bool, "all-zero diffusion kernel accepted");
        probe_ptr->m_kernel = game_ptr->m_kernel;
        probe_ptr->m_trails.m_width += 1;
        rejected_bool = false;
        try {
            validate(*probe_ptr);
        } catch (const std::exception&) {
            rejected_bool = true;
        }
        require(rejected_bool, "wrong raster dimensions accepted");
    }
    for (auto f_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        std::istringstream input(encode(*game_ptr, *f_ptr, false));
        auto restored_ptr = decode<CTrailGame>(input, *f_ptr, false);
        validate(*restored_ptr);
        require(encode(*restored_ptr, format<CBinary>(), false, true) == original,
                "trail checkpoint changed");
        {
            editor::CSession edit;
            edit.select(*restored_ptr);
            edit.editPath("kernel", {1, 1}, 8);
            require(restored_ptr->m_kernel[1][1] == 8 && edit.undo() &&
                        restored_ptr->m_kernel == game_ptr->m_kernel,
                    "nested diffusion kernel edit/undo");
            edit.edit("label", CString(""));
            require(restored_ptr->m_label.c_str() && *restored_ptr->m_label.c_str() == '\0' &&
                        edit.undo() && !restored_ptr->m_label.c_str(),
                    "null versus empty label undo");
            edit.edit("sensitivity", 0.25);
            require(restored_ptr->m_sensitivity == 0.25 && edit.undo() &&
                        restored_ptr->m_sensitivity == 0.5,
                    "floating-point edit/undo");
            edit.edit("policy", TrailPolicy::AVOID);
            require(restored_ptr->m_policy == TrailPolicy::AVOID && edit.undo() &&
                        restored_ptr->m_policy == TrailPolicy::FOLLOW,
                    "enum edit/undo");
            auto changed = field;
            changed.m_pixels.m_bytes[0] = 255;
            edit.edit("trails", changed);
            require(restored_ptr->m_trails == changed && edit.undo() &&
                        restored_ptr->m_trails == field,
                    "raster snapshot undo");
            changed.m_palette.m_bytes.clear();
            bool rejected_bool = false;
            try {
                edit.edit("trails", changed);
            } catch (const std::exception&) {
                rejected_bool = true;
            }
            require(rejected_bool && restored_ptr->m_trails == field,
                    "invalid raster edit mutated field");
        }
        require(encode(*restored_ptr, format<CBinary>(), false, true) == original,
                "editor changed checkpoint");
        alife::advance(*restored_ptr, 20);
        require(restored_ptr->m_trails != field && restored_ptr->m_history.m_bytes.size() == 20 &&
                    restored_ptr->m_history.m_bytes.back() > 0,
                "trail simulation did not change raster");
        std::istringstream checkpoint(encode(*restored_ptr, *f_ptr, false));
        auto resumed_ptr = decode<CTrailGame>(checkpoint, *f_ptr, false);
        alife::advance(*restored_ptr, 30);
        alife::advance(*resumed_ptr, 30);
        require(encode(*restored_ptr, format<CBinary>(), false, true) ==
                    encode(*resumed_ptr, format<CBinary>(), false, true),
                "trail replay diverged");
    }
    require(encode(*game_ptr, format<CBinary>(), false, true) == original,
            "branch mutated original trail raster");
    auto long_run_ptr = trail_demo();
    alife::advance(*long_run_ptr, 300);
    require(long_run_ptr->m_history.m_bytes.size() == 256, "trail history not bounded");
    std::cout << "ALife mutable trail fields PASS\n";
}

// Verify inheritance, mutation, editing, and format-independent replay.
} // namespace alife
