// Small deterministic ALife application. All persistent state is reflected.
// Preserve the existing metadata descriptor publication order in the CLI.
#include <lo6rs/metadata.hpp>
#include "allocation_profile.hpp"
#include "runtime/behavior.hpp"
#include "runtime/recovery.hpp"
#include "runtime/species.hpp"
#include "scenarios/worlds.hpp"
#include "scenarios/level_generation.hpp"
#include "tests/acceptance.hpp"
#include "presentation.hpp"
#include "persistence.hpp"
#include "simulation.hpp"
#include "level.hpp"
#include <lo6rs/editor.hpp>
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <limits>

// Read-only use of the standard environment API; neither executable mutates it.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
static const char* read_environment(const char* name_ptr) {
    return std::getenv(name_ptr);
}
#ifdef _MSC_VER
#pragma warning(pop)
#endif

using namespace lo6rs;
#ifdef LO6RS_ALIFE_NODE
int alife_main(int argc, char** argv_ptr) try {
#else
int main(int argc, char** argv_ptr) try {
#endif
    // Scope exit occurs after command-local game objects are destroyed, but
    // before process-wide registries are torn down. Never change saved bytes.
    struct CReportAllocations {
        ~CReportAllocations() {
            const auto* enabled_ptr = read_environment("LO6RS_ALIFE_ALLOCATIONS");
            if (enabled_ptr && std::string_view(enabled_ptr) == "1")
                alife::allocation_profile::write(std::cerr, alife::allocation_profile::snapshot());
        }
    } report_allocations;
    using namespace alife;
    init_prototypes(read_environment("ALIFE_SHIFT_PROTOTYPES") != nullptr);
    if (argc < 2)
        throw std::invalid_argument("expected command; see examples/alife/README.md");
    std::unique_ptr<CBehaviorHost> host_ptr;
    const std::string_view option = argv_ptr[1];
    if (option == "--runtime" || option == "--js") {
        require(argc >= 3, "expected command after behavior option");
        host_ptr = std::make_unique<CBehaviorHost>(option == "--js");
        g_pBehaviorHost = host_ptr.get();
        --argc;
        ++argv_ptr;
    }
#ifdef LO6RS_ALIFE_JS
    std::unique_ptr<CScriptSpeciesHost> species_host_ptr;
#endif
    if (option == "--species") {
        require(argc >= 4, "expected script and command after --species");
#ifdef LO6RS_ALIFE_JS
        species_host_ptr = std::make_unique<CScriptSpeciesHost>(argv_ptr[2]);
        g_pScriptSpeciesHost = species_host_ptr.get();
        argc -= 2;
        argv_ptr += 2;
#else
        throw std::invalid_argument("JavaScript species adapter not built");
#endif
    }
    std::string_view command = argv_ptr[1];
#ifdef LO6RS_ALIFE_JS
    if (command == "species-self-test" && argc == 2) {
        test_script_species();
    } else if (command == "species-demo" && argc == 4) {
        auto game_ptr = species_demo(argv_ptr[2]);
        save(argv_ptr[3], *game_ptr, false);
        display(*game_ptr->m_pLevel, game_ptr.get());
    } else
#endif
        if (command == "trail-self-test" && argc == 2) {
        test_trails();
    } else if (command == "learned-trail-self-test" && argc == 2) {
        test_learned_trails();
    } else if (command == "reproduction-demo" && argc >= 3 && argc <= 6) {
        std::string_view mode = argc >= 5 ? argv_ptr[4] : "facultative";
        require(mode == "clonal" || mode == "facultative" || mode == "sexual",
                "unknown reproductive strategy");
        auto game_ptr = reproductive_demo(argc >= 4 ? seed_number(argv_ptr[3]) : 1,
                                          mode == "clonal"   ? ReproductionMode::CLONAL
                                          : mode == "sexual" ? ReproductionMode::SEXUAL
                                                             : ReproductionMode::FACULTATIVE,
                                          argc >= 6 ? number(argv_ptr[5], 0, 1000000) : 10);
        save(argv_ptr[2], *game_ptr, false);
        display(*game_ptr->m_pLevel, game_ptr.get());
    } else if (command == "founder-brood-demo" && argc >= 3 && argc <= 5) {
        auto game_ptr = reproductive_demo<CFounderBroodGame>(
            argc >= 4 ? seed_number(argv_ptr[3]) : 1, ReproductionMode::CLONAL,
            argc >= 5 ? number(argv_ptr[4], 0, 1000000) : 1000);
        save(argv_ptr[2], *game_ptr, false);
        display(*game_ptr->m_pLevel, game_ptr.get());
    } else if (command == "reproduction-self-test" && argc == 2) {
        test_reproduction();
    } else if (command == "evolving-trail-demo" && argc >= 3 && argc <= 5) {
        const std::string_view habitat = argc == 5 ? argv_ptr[4] : "abundant";
        require(habitat == "abundant" || habitat == "lean", "unknown evolving trail habitat");
        auto game_ptr =
            evolving_trail_demo(argc >= 4 ? seed_number(argv_ptr[3]) : 1,
                                habitat == "lean" ? TrailHabitat::LEAN : TrailHabitat::ABUNDANT);
        save(argv_ptr[2], *game_ptr, false);
        display(*game_ptr->m_pLevel, game_ptr.get());
    } else if (command == "evolving-trail-self-test" && argc == 2) {
        test_evolving_trails();
    } else if (command == "trail-demo" && argc == 3) {
        auto game_ptr = trail_demo();
        save(argv_ptr[2], *game_ptr, false);
        display(*game_ptr->m_pLevel, game_ptr.get());
    } else if (command == "ecology-self-test" && argc == 2) {
        test_ecology();
    } else if (command == "ecology-demo" && argc == 3) {
        auto game_ptr = ecology_demo();
        save(argv_ptr[2], *game_ptr, false);
        display(*game_ptr->m_pLevel, game_ptr.get());
    } else if (command == "genome-self-test" && argc == 2) {
        test_genome_branches();
    } else if (command == "experiment-self-test" && argc == 2) {
        test_experiment();
    } else if (command == "experiment-demo" && argc == 3) {
        auto experiment_ptr = experiment_demo();
        validate_experiment(*experiment_ptr);
        save(argv_ptr[2], *experiment_ptr, false);
    } else if (command == "experiment-resume" && argc == 5) {
        auto experiment_ptr = load<CEvolutionExperiment>(argv_ptr[2], false);
        advance_experiment(*experiment_ptr, number(argv_ptr[4], 0, MAX_GENERATION));
        save(argv_ptr[3], *experiment_ptr, false);
        for (auto& [name, world] : experiment_ptr->m_worlds) {
            std::cout << name << ":\n";
            display(*world->m_pLevel, world.get());
        }
    } else if (command == "genome-demo" && argc == 3) {
        auto game_ptr = genome_demo();
        save(argv_ptr[2], *game_ptr, false);
        display(*game_ptr->m_pLevel, game_ptr.get());
    } else if (command == "cooperative-self-test" && argc == 2) {
        test_cooperative_colony();
    } else if (command == "cooperative-demo" && argc == 3) {
        auto game_ptr = cooperative_demo();
        save(argv_ptr[2], *game_ptr, false);
        display(*game_ptr->m_pLevel, game_ptr.get());
    } else if (command == "dynamic-self-test" && argc == 2) {
        test_dynamic_properties();
    } else if (command == "behavior-test" && argc == 2) {
        test_runtime_behavior();
    } else if (command == "recover" && argc == 4) {
        recover_game(argv_ptr[2], argv_ptr[3]);
    } else if (command == "behavior-edit" && argc == 6) {
        require(g_pBehaviorHost, "behavior-edit requires runtime provider");
        auto game_ptr = load<CGame>(argv_ptr[2], false);
        validate(*game_ptr);
        const int id = number(argv_ptr[4], 1, std::numeric_limits<int>::max());
        auto it = std::find_if(game_ptr->m_creatures.begin(), game_ptr->m_creatures.end(),
                               [id](const auto& c) { return c->m_id == id; });
        require(it != game_ptr->m_creatures.end() &&
                    dynamic_cast<const CRuntimeDefinedClass*>(&(*it)->GetClassInfo()),
                "expected runtime creature ID");
        editor::CSession editor;
        editor.select(**it);
        editor.edit("threshold", number(argv_ptr[5], 0, 100));
        save(argv_ptr[3], *game_ptr, false);
    } else if (command == "generate" && (argc == 3 || argc == 4)) {
        generate_files(argv_ptr[2],
                       argc == 4 ? static_cast<std::uint32_t>(number(argv_ptr[3], 1, 2147483645))
                                 : 20261126u);
    } else if (command == "metadata" && (argc == 3 || argc == 4)) {
        show_metadata(argv_ptr[2],
                      argc == 4 ? std::optional<std::string_view>(argv_ptr[3]) : std::nullopt);
    } else if (command == "extract-localization" && argc == 4) {
        extract_localization(argv_ptr[2], argv_ptr[3]);
    } else if (command == "language-pack" && argc == 3) {
        write_language_pack(argv_ptr[2]);
    } else if ((command == "export-legacy-level" || command == "import-legacy-level") &&
               argc == 4) {
        const bool importing_bool = command == "import-legacy-level";
        const fs::path legacy_path = importing_bool ? argv_ptr[2] : argv_ptr[3];
        const auto& legacy_format = legacy_path.extension() == ".bin"    ? format<CBinary>()
                                    : legacy_path.extension() == ".wire" ? format<CWire>()
                                                                         : format<CLegacyText>();
        if (importing_bool) {
            std::ifstream in(argv_ptr[2], std::ios::binary);
            require(bool(in), "cannot open legacy level");
            auto old_ptr = decode<CBaseline>(in, legacy_format, true, true);
            save(argv_ptr[3], *materialize(*old_ptr), true);
        } else {
            auto level_ptr = load<CLevel>(argv_ptr[2], true);
            validate(*level_ptr);
            write_new(argv_ptr[3],
                      encode(baseline_from(*level_ptr), legacy_format, true, false, true));
        }
    } else if (command == "migrate-legacy-level" && argc == 4) {
        std::ifstream in(argv_ptr[2], std::ios::binary);
        require(bool(in), "cannot open legacy level");
        auto old_ptr = decode<CBaseline>(in, format<CLegacyText>(), true);
        save(argv_ptr[3], *materialize(*old_ptr), true);
    } else if (command == "migrate-legacy-save" && argc == 4) {
        std::ifstream in(argv_ptr[2], std::ios::binary);
        require(bool(in), "cannot open legacy save");
        auto c = context();
        c.select(CGame::GetStaticClassInfo(), "legacy_save");
        auto graph = read_graph_strict(in, format<CLegacyText>(), c);
        in >> std::ws;
        require(in.peek() == EOF, "trailing legacy data");
        auto* game_ptr = dynamic_cast<CGame*>(&graph.root());
        require(game_ptr, "wrong legacy save root");
        validate(*game_ptr);
        save(argv_ptr[3], *game_ptr, false);
    } else if (command == "self-test" && (argc == 3 || argc == 4)) {
        self_test(argv_ptr[2], argc == 4 ? std::optional<fs::path>(argv_ptr[3]) : std::nullopt);
    } else if (command == "level" && argc == 4) {
        discover(argv_ptr[2]);
        LevelRef reference(levels().findCanonicalId(argv_ptr[3]));
        display(*reference->m_pData);
    } else if (command == "tune" && argc == 6) {
        auto level_ptr = load<CLevel>(argv_ptr[2], true);
        validate(*level_ptr);
        std::string_view property = argv_ptr[4];
        // Limit this simple CLI to settings that have native int semantics.
        constexpr std::string_view SETTINGS[] = {"grazer_start", "hunter_start", "hunter_limit",
                                                 "ambient_food", "prey_reward",  "mutation_rate"};
        require(std::find(std::begin(SETTINGS), std::end(SETTINGS), property) != std::end(SETTINGS),
                "unknown or unsupported setting");
        editor::CSession editor;
        editor.select(*level_ptr);
        editor.edit(std::string(property), number(argv_ptr[5], 0, MAX_POPULATION));
        validate(*level_ptr);
        save(argv_ptr[3], *level_ptr, true);
    } else if (command == "new" && (argc == 6 || argc == 7)) {
        const auto seed =
            argc == 7 ? std::optional<std::uint32_t>(seed_number(argv_ptr[6])) : std::nullopt;
        discover(argv_ptr[2]);
        auto game_ptr = new_game(argv_ptr[3], seed);
        advance(*game_ptr, number(argv_ptr[5], 0, MAX_GENERATION));
        save(argv_ptr[4], *game_ptr, false);
        display(*game_ptr->m_pLevel, game_ptr.get());
    } else if (command == "resume" && argc == 5) {
        auto game_ptr = load<CGame>(argv_ptr[2], false);
        advance(*game_ptr, number(argv_ptr[4], 0, MAX_GENERATION));
        save(argv_ptr[3], *game_ptr, false);
        display(*game_ptr->m_pLevel, game_ptr.get());
    } else if (command == "inspect" && (argc == 3 || argc == 4)) {
        CLanguageSelection language(argc == 4 ? argv_ptr[3] : nullptr);
        auto game_ptr = load<CGame>(argv_ptr[2], false);
        validate(*game_ptr);
        display(*game_ptr->m_pLevel, game_ptr.get());
    } else if (command == "extract-level" && argc == 4) {
        auto game_ptr = load<CGame>(argv_ptr[2], false);
        validate(*game_ptr);
        save(argv_ptr[3], game_ptr->m_baseline, true);
    } else if (command == "canonical" && argc == 3) {
        auto game_ptr = load<CGame>(argv_ptr[2], false);
        validate(*game_ptr);
        std::cout << encode(*game_ptr, format<CText>(), false, true);
    } else if (command == "play" && (argc == 3 || argc == 4)) {
        CLanguageSelection language(argc == 4 ? argv_ptr[3] : nullptr);
        auto game_ptr = load<CGame>(argv_ptr[2], false);
        play(*game_ptr);
    } else if (command == "play-new" && (argc == 4 || argc == 5)) {
        const auto seed =
            argc == 5 ? std::optional<std::uint32_t>(seed_number(argv_ptr[4])) : std::nullopt;
        discover(argv_ptr[2]);
        auto game_ptr = new_game(argv_ptr[3], seed);
        play(*game_ptr);
    } else {
        throw std::invalid_argument(
            "invalid command or argument count; see examples/alife/README.md");
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << "ALife: " << e.what() << '\n';
    return 1;
}
