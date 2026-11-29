// Small deterministic ALife application. All persistent state is reflected.
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include "allocation_profile.hpp"
#include <lo6rs/filesystem_catalog.hpp>
#include <lo6rs/metadata.hpp>
#include <lo6rs/script_class_declarations.hpp>
#ifdef LO6RS_ALIFE_JS
#include "javascript_behavior.hpp"
#include "javascript_engine.hpp"
#endif
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <mutex>
#include <thread>
#include <type_traits>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace alife {
using namespace lo6rs;
using namespace lo6rs::resources;
using namespace lo6rs::serialization;
namespace fs = std::filesystem;
constexpr int max_population = 140;
constexpr int max_generation = 1000000;
constexpr std::size_t max_save_bytes = 8u << 20;

struct LivingType : CObject {
    bool predator = false;
    int metabolism = 1, reproduction = 32, lifespan = 65;
    LO6RS_DECLARE_CLASS(LivingType, CObject);
};
struct LivingTag {
    using dependencies = Dependencies<>;
};
using LivingTypes = DynamicResourceList<LivingType, LivingTag>;
LivingTypes& living_types() {
    static LivingTypes catalog({"alife.living-types", "Living types"});
    return catalog;
}
using LivingRef = ResourceIndex<living_types, true>;
struct WallTag {
    using dependencies = Dependencies<LivingTag>;
};
using PassRef = ResourceIndex<living_types, false, WallTag>;
struct WallType : CObject {
    int max_hp = 100;
    bool destructible = false;
    std::vector<PassRef> passable;
    WallType() = default;
    WallType(const WallType&) = default;
    WallType& operator=(const WallType& other) {
        if (this != &other) {
            // ResourceIndex is copy-constructible, but deliberately not assignable.
            auto replacement = other.passable;
            CObject::operator=(other);
            max_hp = other.max_hp;
            destructible = other.destructible;
            passable.swap(replacement);
        }
        return *this;
    }
    LO6RS_DECLARE_CLASS(WallType, CObject);
};
using WallTypes = StaticResourceList<WallType, WallTag>;
WallTypes& wall_types() {
    static WallTypes catalog({"alife.wall-types", "Wall types"});
    return catalog;
}
using WallRef = ResourceIndex<wall_types, true>;
void init_prototypes(bool shifted = false) {
    auto living = [](const char* name, bool predator, int metabolism, int birth, int life) {
        living_types().append_named(name, [=] {
            auto p = std::make_unique<LivingType>();
            p->predator = predator;
            p->metabolism = metabolism;
            p->reproduction = birth;
            p->lifespan = life;
            return p;
        });
    };
    if (shifted)
        living("unused", false, 1, 32, 65);
    living("grazer", false, 1, 32, 65);
    living("hunter", true, 1, 45, 85);
    living("scout", false, 1, 35, 75);
    // Built-in entries remain stable by application convention.
    auto wall = [](const char* name, int hp, bool destructible, bool gate) {
        wall_types().append_named(name, [=] {
            auto p = std::make_unique<WallType>();
            p->max_hp = hp;
            p->destructible = destructible;
            if (gate)
                p->passable.emplace_back(living_types().find_canonical_id("scout"));
            return p;
        });
    };
    if (shifted)
        wall("unused", 100, false, false);
    wall("stone", 100, false, false);
    wall("brittle", 4, true, false);
    wall("gate", 20, false, true);
    wall_types().seal();
}
struct Terrain : CObject {
    int x = 0, y = 0;
    virtual char glyph() const {
        return '?';
    }
    virtual int effect() const {
        return 0;
    }
    virtual bool solid() const {
        return false;
    }
    LO6RS_DECLARE_CLASS(Terrain, CObject);
};
struct Wall : Terrain {
    WallRef wall_type;
    int hp = 100;
    Wall() = default;
    Wall(const Wall&) = default;
    Wall& operator=(const Wall& other) {
        if (this != &other) {
            set_type(other.wall_type.index());
            Terrain::operator=(other);
            hp = other.hp;
        }
        return *this;
    }
    void set_type(int index) {
        LO6RS_SET_RESOURCE(wall_type, index);
    }
    bool solid() const override {
        return !wall_type || !wall_type->destructible || hp > 0;
    }
    bool permits(const LivingRef& type) const {
        return !solid() ||
               (wall_type && type &&
                std::any_of(wall_type->passable.begin(), wall_type->passable.end(),
                            [&](const auto& ref) { return ref.index() == type.index(); }));
    }
    char glyph() const override {
        return !solid()                                    ? '.'
               : wall_type && wall_type->destructible      ? '%'
               : wall_type && !wall_type->passable.empty() ? '='
                                                           : '#';
    }
    LO6RS_DECLARE_CLASS(Wall, Terrain);
};
struct Food : Terrain {
    int nutrition = 9;
    int effect() const override {
        return nutrition;
    }
    char glyph() const override {
        return '+';
    }
    LO6RS_DECLARE_CLASS(Food, Terrain);
};
// Area terrain coexists with ordinary cell terrain. The polygon uses cell
// coordinates, implicit closure, and includes its boundary.
struct FertilityZone : Terrain {
    std::vector<Point2<int>> vertices{{1, 1}, {5, 1}, {5, 5}, {1, 5}};
    int bonus = 3;
    bool contains(Point2<int> point) const {
        if (vertices.size() < 3)
            return false;
        bool inside = false;
        for (std::size_t i = 0, j = vertices.size() - 1; i < vertices.size(); j = i++) {
            const auto& a = vertices[j];
            const auto& b = vertices[i];
            const auto cross = (b.x - a.x) * (point.y - a.y) - (b.y - a.y) * (point.x - a.x);
            if (cross == 0 && point.x >= std::min(a.x, b.x) && point.x <= std::max(a.x, b.x) &&
                point.y >= std::min(a.y, b.y) && point.y <= std::max(a.y, b.y))
                return true;
            if ((a.y > point.y) != (b.y > point.y) && ((cross > 0) == (b.y > a.y)))
                inside = !inside;
        }
        return inside;
    }
    LO6RS_DECLARE_CLASS(FertilityZone, Terrain);
};
struct Hazard : Terrain {
    int damage = 5;
    int effect() const override {
        return -damage;
    }
    char glyph() const override {
        return '!';
    }
    LO6RS_DECLARE_CLASS(Hazard, Terrain);
};
struct Spring : Terrain {
    int healing = 3;
    int effect() const override {
        return healing;
    }
    char glyph() const override {
        return '~';
    }
    LO6RS_DECLARE_CLASS(Spring, Terrain);
};
struct LevelSettings : CObject {
    std::string title;
    int width = 32, height = 20;
    int grazer_start = 45, hunter_start = 9, hunter_limit = 18;
    int ambient_food = 2, prey_reward = 23;
    int mutation_rate = 8;
    std::uint32_t seed = 1;
    LO6RS_DECLARE_CLASS(LevelSettings, CObject);
};
// Historical migration schema only; ordinary levels contain actual terrain objects.
struct TerrainSpec : CObject {
    int kind = 0, x = 0, y = 0, parameter = 0;
    WallRef wall_type;
    TerrainSpec() = default;
    TerrainSpec(const TerrainSpec&) = default;
    TerrainSpec& operator=(const TerrainSpec& other) {
        if (this != &other) {
            LO6RS_SET_RESOURCE(wall_type, other.wall_type.index());
            CObject::operator=(other);
            kind = other.kind;
            x = other.x;
            y = other.y;
            parameter = other.parameter;
        }
        return *this;
    }
    void set_type(int index) {
        LO6RS_SET_RESOURCE(wall_type, index);
    }
    LO6RS_DECLARE_CLASS(TerrainSpec, CObject);
};
struct Baseline : LevelSettings {
    std::vector<TerrainSpec> terrain;
    LO6RS_DECLARE_CLASS(Baseline, LevelSettings);
};
struct Level : LevelSettings {
    std::vector<std::shared_ptr<Terrain>> terrain;
    Level() = default;
    Level(int w, int h) {
        width = w;
        height = h;
    }
    LO6RS_DECLARE_CLASS(Level, LevelSettings);
};
struct LevelAsset {
    std::shared_ptr<const Level> data;
};
struct LevelTag {
    using dependencies = Dependencies<WallTag, LivingTag>;
};
using Levels = StaticResourceList<LevelAsset, LevelTag>;
Levels& levels() {
    static Levels catalog({"alife.levels", "ALife levels"});
    return catalog;
}
using LevelRef = ResourceIndex<levels, true>;
enum class Behavior : unsigned { normal = 1, rest = 2, wander = 3 };
constexpr unsigned enabled_bit = 0, behavior_bit = 1, modifier_bit = 3, drive_bit = 6;
TypedType<std::uint16_t> creature_status_type() {
    static const auto type = bitfield_type<std::uint16_t>(
        {{{"enabled", "Movement enabled"}, enabled_bit, 1, boolean_type(true)},
         {{"behavior", "Behavior"},
          behavior_bit,
          2,
          enum_type<Behavior>({{Behavior::normal, {"normal", "Normal"}},
                               {Behavior::rest, {"rest", "Rest"}},
                               {Behavior::wander, {"wander", "Wander"}}},
                              Behavior::normal)},
         {{"modifier", "Metabolic modifier"}, modifier_bit, 3, integer_type<int>(-2, 2, 0)},
         {{"drive", "Target drive"}, drive_bit, 2, integer_type<unsigned>(0, 3, 2)}});
    return type;
}
struct Creature : CObject {
    int id = 0, x = 0, y = 0, energy = 20, age = 0;
    int thrift = 0; // Heritable trait: lowers metabolism by one when positive.
    LivingRef living_type;
    // Intentions refer to existing world objects; collections own them.
    std::weak_ptr<Creature> creature_target;
    std::weak_ptr<Food> food_target;
    std::uint16_t status = std::any_cast<std::uint16_t>(creature_status_type()->default_value());
    Creature() = default;
    Creature(const Creature&) = default;
    Creature& operator=(const Creature& other) {
        if (this != &other) {
            set_type(other.living_type.index());
            CObject::operator=(other);
            id = other.id;
            x = other.x;
            y = other.y;
            energy = other.energy;
            age = other.age;
            thrift = other.thrift;
            creature_target = other.creature_target;
            food_target = other.food_target;
            status = other.status;
        }
        return *this;
    }
    virtual bool permits_movement() const {
        return true;
    }
    bool movement_enabled() const {
        return (status >> enabled_bit) & 1;
    }
    Behavior behavior() const {
        return static_cast<Behavior>((status >> behavior_bit) & 3);
    }
    int modifier() const {
        int v = (status >> modifier_bit) & 7;
        return v >= 4 ? v - 8 : v;
    }
    int drive() const {
        return (status >> drive_bit) & 3;
    }
    int heal(int amount) {
        energy = std::min(100, energy + amount);
        return energy;
    }
    void set_type(int index) {
        LO6RS_SET_RESOURCE(living_type, index);
    }
    char glyph() const {
        return living_type->predator                                              ? 'H'
               : living_type.index() == living_types().find_canonical_id("scout") ? 's'
                                                                                  : 'g';
    }
    LO6RS_DECLARE_CLASS(Creature, CObject);
};
// Opt-in native subtype: social connections observe, never own, world members.
struct CooperativeCreature : Creature {
    std::map<int, std::weak_ptr<Creature>> allies;
    int reserve = 12;
    LO6RS_DECLARE_CLASS(CooperativeCreature, Creature);
};
constexpr unsigned color_bit = 0, waypoint_bit = 1, companion_bit = 2;
TypedType<std::uint8_t> ecology_senses_type() {
    static const auto type = bitfield_type<std::uint8_t>(
        {{{"color", "Color-sensitive hunting"}, color_bit, 1, boolean_type(true)},
         {{"waypoint", "Seek waypoint"}, waypoint_bit, 1, boolean_type(true)},
         {{"companion", "Follow companion"}, companion_bit, 1, boolean_type(true)}});
    return type;
}
struct EcologicalCreature : Creature {
    Rgba8 color;
    Rgba8 preferred_color;
    std::optional<Point2<int>> waypoint;
    // Borrowed alias, deliberately not a weak_ptr: the owning Game validates
    // membership before detaching the ObjectGraph, and clears it before removal.
    Creature* companion = nullptr;
    std::uint8_t senses = std::any_cast<std::uint8_t>(ecology_senses_type()->default_value());
    bool senses_enabled(unsigned bit) const {
        return (senses >> bit) & 1;
    }
    LO6RS_DECLARE_CLASS(EcologicalCreature, Creature);
};
// Positive response follows scent; negative response avoids it.
struct EvolvingTrailCreature : EcologicalCreature {
    int trail_response = 0; // -3..3
    int emission = 1;       // 0..3, grazers only deposit
    LO6RS_DECLARE_CLASS(EvolvingTrailCreature, EcologicalCreature);
};
// Facultative reproduction lets a lone mutant retain a viable clonal lineage.
// Mating types are symmetric, not biological sexes.
enum class ReproductionMode { clonal, facultative, sexual };
enum class MatingType { a, b };
using MatingAlleles = std::array<int, 2>;
struct ReproductiveCreature : EvolvingTrailCreature {
    ReproductionMode reproduction_mode = ReproductionMode::clonal;
    MatingType mating_type = MatingType::a;
    MatingAlleles mating_emission{2, 2}, mating_response{2, 2};
    int cooldown = 0;
    std::array<int, 2> parent_ids{};
    std::array<std::weak_ptr<Creature>, 2> parents;
    LO6RS_DECLARE_CLASS(ReproductiveCreature, EvolvingTrailCreature);
};
// Genome is an embedded value, never a shared identity. Preferences retain
// prototype names independently of the population and of editor snapshots.
using Alleles = std::array<int, 2>;
using Preferences = std::map<std::string, std::vector<LivingRef>>;
struct Genome : CObject {
    std::map<std::string, Alleles> loci{{"thrift", {0, 0}}};
    Preferences preferences;
    Genome() = default;
    Genome(const Genome&) = default;
    Genome& operator=(const Genome& other) {
        if (this != &other) {
            // Copy construction retains resource indices; assignment of the
            // nested vector elements is deliberately unavailable.
            auto next_loci = other.loci;
            auto next_preferences = other.preferences;
            CObject::operator=(other);
            loci.swap(next_loci);
            preferences.swap(next_preferences);
        }
        return *this;
    }
    LO6RS_DECLARE_CLASS(Genome, CObject);
};
struct GeneticCreature : Creature {
    Genome genome;
    void express_genome() {
        const auto& alleles = genome.loci.at("thrift");
        const int sum = alleles[0] + alleles[1];
        thrift = (sum > 0) - (sum < 0);
    }
    LO6RS_DECLARE_CLASS(GeneticCreature, Creature);
};
// A user bookmark is a separate document, not a change to the game schema.
struct CellPosition {
    int x = 0, y = 0;
};
struct Bookmark : CObject {
    CellPosition position;
    LO6RS_DECLARE_CLASS(Bookmark, CObject);
};
struct TerrainPreview : CObject {
    Image image;
    std::vector<Point2<int>> boundary;
    Rgba8 color;
    CString label;
    LO6RS_DECLARE_CLASS(TerrainPreview, CObject);
};
struct Game : CObject {
    Level baseline; // original terrain, independent of the mutable world
    std::shared_ptr<Level> level;
    std::shared_ptr<Terrain> landmark; // second owning path into the world (DAG)
    int generation = 0, next_id = 1;
    std::uint32_t rng = 1;
    std::vector<std::shared_ptr<Creature>> creatures;
    std::weak_ptr<Creature> tracked;
    LO6RS_DECLARE_CLASS(Game, CObject);
};
// A mutable indexed image is simulation state, not a renderer cache.
enum class TrailPolicy { follow, avoid, ignore };
using DiffusionKernel = std::array<std::array<int, 3>, 3>;
struct TrailGame : Game {
    Image trails;
    ByteBuffer history; // peak concentration, last 256 generations
    DiffusionKernel kernel{{{0, 1, 0}, {1, 4, 1}, {0, 1, 0}}};
    int decay = 2, deposit = 48;
    double sensitivity = 0.5;
    TrailPolicy policy = TrailPolicy::follow;
    CString label;
    LO6RS_DECLARE_CLASS(TrailGame, Game);
};
struct ReproductiveGame : TrailGame {
    std::array<Image, 2> mating_fields;
    int transition_per_million = 10;
    int clonal_births = 0, sexual_births = 0, strategy_mutations = 0;
    LO6RS_DECLARE_CLASS(ReproductiveGame, TrailGame);
};
// Separate logical world type preserves the earlier transition policy and save layout.
struct FounderBroodGame : ReproductiveGame {
    LO6RS_DECLARE_CLASS(FounderBroodGame, ReproductiveGame);
};
// A persistent collection of independent experiments and value snapshots.
struct EvolutionExperiment : CObject {
    std::map<std::string, std::shared_ptr<Game>> worlds;
    std::map<std::string, Genome> archive;
    std::weak_ptr<Game> selected;
    LO6RS_DECLARE_CLASS(EvolutionExperiment, CObject);
};
// Called while ObjectGraph still owns all reconstructed nodes. Raw edges must
// not be the sole reason a creature survives reconstruction.
void validate_companions(const Game& game) {
    for (const auto& member : game.creatures) {
        if (auto reproductive = dynamic_cast<const ReproductiveCreature*>(member.get())) {
            const auto& ids = reproductive->parent_ids;
            if (ids[0] < 0 || ids[1] < 0 || ids[0] >= member->id || ids[1] >= member->id ||
                (ids[1] != 0 && (ids[0] == 0 || ids[0] == ids[1])))
                throw std::runtime_error("invalid historical parent IDs");
            for (std::size_t i = 0; i < ids.size(); ++i)
                if (auto parent = reproductive->parents[i].lock();
                    parent &&
                    (parent->id != ids[i] || std::find(game.creatures.begin(), game.creatures.end(),
                                                       parent) == game.creatures.end()))
                    throw std::runtime_error(
                        "parent must belong to the same world and match its ID");
        }
        auto ecological = dynamic_cast<const EcologicalCreature*>(member.get());
        if (!ecological || !ecological->companion)
            continue;
        const auto target = ecological->companion;
        if (target == member.get() ||
            std::none_of(game.creatures.begin(), game.creatures.end(),
                         [&](const auto& other) { return other.get() == target; }))
            throw std::runtime_error("companion must belong to the same world");
    }
}
// Test-only: attempt to persist an address into another node's embedded map.
struct ArchiveAliasProbe : CObject {
    std::shared_ptr<EvolutionExperiment> experiment;
    Genome* alias = nullptr;
    LO6RS_DECLARE_CLASS(ArchiveAliasProbe, CObject);
};
// Legacy schema conversion is used only by explicit migration/profile tests.
Baseline baseline_from(const Level& level);
std::shared_ptr<Level> materialize(const Baseline& baseline);
} // namespace alife

// Creature is now a native base as well as a runtime-defined base.
#define ALIFE_CREATURE_METHODS(X)                                                                  \
    X(                                                                                             \
        required, bool, permits_movement, "permits_movement", (), const, (), "Permits movement",   \
        { throw std::logic_error("unresolved creature cannot simulate movement"); },               \
        ::lo6rs::boolean_type())
LO6RS_DECLARE_INHERITABLE_METHODS(alife::Creature, ALIFE_CREATURE_METHODS)
#undef ALIFE_CREATURE_METHODS

namespace lo6rs::serialization {
template <class F> struct Codec<alife::CellPosition, F> {
    static void validate(const alife::CellPosition& p) {
        if (p.x < 0 || p.x > 63 || p.y < 0 || p.y > 63)
            throw Error("bookmark coordinate out of range");
    }
    static void write(std::ostream& out, const alife::CellPosition& p, const Context& context) {
        validate(p);
        Codec<std::array<int, 2>, F>::write(out, {p.x, p.y}, context);
    }
    static alife::CellPosition read(std::istream& in, const Context& context) {
        auto coordinates = Codec<std::array<int, 2>, F>::read(in, context);
        alife::CellPosition p{coordinates[0], coordinates[1]};
        validate(p);
        return p;
    }
};
// Dimensions are physically in the asset header, not repeated in its body.
// The profile remains explicitly selected only for this illustrative fixture.
static bool asset_header_profile(const Context& c) {
    auto it = c.profiles.find(&alife::LevelSettings::static_class_info());
    return it != c.profiles.end() && it->second == "asset-header";
}
static void check_asset_dimensions(int w, int h) {
    if (w < 8 || w > 64 || h < 8 || h > 64)
        throw Error("invalid ALife asset dimensions");
}
static std::pair<int, int> read_asset_dimensions(std::istream& in, const Context& c) {
    const auto w = Codec<std::uint8_t, Binary>::read(in, c);
    const auto h = Codec<std::uint8_t, Binary>::read(in, c);
    check_asset_dimensions(w, h);
    return {w, h};
}
void AssetHeaderBinary::tree_parameters_write(std::ostream& out, const CObject& object,
                                              const Context& c) {
    if (auto level = dynamic_cast<const alife::Level*>(&object)) {
        if (!asset_header_profile(c))
            throw Error("ALife asset header profile required");
        check_asset_dimensions(level->width, level->height);
        Codec<std::uint8_t, Binary>::write(out, static_cast<std::uint8_t>(level->width), c);
        Codec<std::uint8_t, Binary>::write(out, static_cast<std::uint8_t>(level->height), c);
    }
}
std::unique_ptr<CObject>
AssetHeaderBinary::tree_construct_read(std::istream& in, const CClassInfo& cls, const Context& c) {
    if (&cls != &alife::Level::static_class_info())
        return cls.create();
    if (!asset_header_profile(c))
        throw Error("ALife asset header profile required");
    auto [w, h] = read_asset_dimensions(in, c);
    return std::make_unique<alife::Level>(w, h);
}
void AssetHeaderBinary::tree_embedded_parameters_read(std::istream& in, CObject& object,
                                                      const Context& c) {
    if (auto level = dynamic_cast<alife::Level*>(&object)) {
        if (!asset_header_profile(c))
            throw Error("ALife asset header profile required");
        auto [w, h] = read_asset_dimensions(in, c);
        level->width = w;
        level->height = h;
    }
}
// Illustrative external asset has a raw occupancy preview before the ordinary
// reflected level. This is redundant metadata, not a second terrain serializer.
static std::size_t asset_preview_size(const alife::Level& level, const Context& c) {
    check_asset_dimensions(level.width, level.height);
    auto size = static_cast<std::size_t>(level.width) * level.height;
    if (size > c.max_collection || size > c.max_graph_bytes)
        throw Error("ALife asset preview limit exceeded");
    return size;
}
static std::string asset_preview(const alife::Level& level, const Context& c) {
    std::string pixels(asset_preview_size(level, c), '\0');
    for (const auto& terrain : level.terrain) {
        if (!terrain || terrain->x < 0 || terrain->x >= level.width || terrain->y < 0 ||
            terrain->y >= level.height)
            throw Error("invalid terrain for ALife asset preview");
        pixels[static_cast<std::size_t>(terrain->y) * level.width + terrain->x] = '\1';
    }
    return pixels;
}
void AssetHeaderBinary::tree_body_write(std::ostream& out, const CObject& object, const Context& c,
                                        const std::function<void()>& reflected) {
    if (auto level = dynamic_cast<const alife::Level*>(&object)) {
        auto pixels = asset_preview(*level, c);
        out.write(pixels.data(), pixels.size());
        if (!out)
            throw Error("ALife asset preview write failed");
    }
    reflected();
}
void AssetHeaderBinary::tree_body_read(std::istream& in, CObject& object, const Context& c,
                                       const std::function<void()>& reflected) {
    if (auto level = dynamic_cast<alife::Level*>(&object)) {
        std::string pixels(asset_preview_size(*level, c), '\0');
        if (!in.read(pixels.data(), pixels.size()))
            throw Error("truncated ALife asset preview");
        reflected();
        if (pixels != asset_preview(*level, c))
            throw Error("inconsistent ALife asset preview");
    } else
        reflected();
}
} // namespace lo6rs::serialization

using namespace lo6rs;
LO6RS_BEGIN_CLASS(alife::LivingType, "Living type")
LO6RS_PROPERTY(predator, "Predator", boolean_type());
LO6RS_PROPERTY(metabolism, "Metabolism", integer_type<int>(1, 20));
LO6RS_PROPERTY(reproduction, "Reproduction threshold", integer_type<int>(12, 80));
LO6RS_PROPERTY(lifespan, "Lifespan", integer_type<int>(1, 1000));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::WallType, "Wall type")
LO6RS_PROPERTY(max_hp, "Maximum HP", integer_type<int>(1, 100));
LO6RS_PROPERTY(destructible, "Destructible", boolean_type());
LO6RS_PROPERTY(passable, "Passable living types",
               sequence_type<alife::PassRef>(resources::resource_index_type<alife::PassRef>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Terrain, "ALife terrain")
LO6RS_PRESENTED_PROPERTY(x, "X", PropertyPresentation::hidden, integer_type<int>(0, 63));
LO6RS_PRESENTED_PROPERTY(y, "Y", PropertyPresentation::hidden, integer_type<int>(0, 63));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Wall, "Wall")
LO6RS_RESOURCE_PROPERTY(wall_type, "Wall type");
LO6RS_PROPERTY(hp, "Current HP", integer_type<int>(1, 100));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Food, "Food patch")
LO6RS_PROPERTY(nutrition, "Nutrition", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::FertilityZone, "Fertility zone")
LO6RS_PROPERTY(vertices, "Vertices", polygon_type(integer_type<int>(0, 63)));
LO6RS_PROPERTY(bonus, "Food bonus", integer_type<int>(1, 12, 3));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Hazard, "Hazard")
LO6RS_PROPERTY(damage, "Damage", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Spring, "Spring")
LO6RS_PROPERTY(healing, "Healing", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::LevelSettings, "ALife level settings")
LO6RS_PROPERTY(title, "Title", string_type());
LO6RS_PROPERTY(width, "Width", integer_type<int>(8, 64));
LO6RS_PROPERTY(height, "Height", integer_type<int>(8, 64));
LO6RS_PROPERTY(grazer_start, "Initial grazers", integer_type<int>(0, alife::max_population));
LO6RS_PROPERTY(hunter_start, "Initial hunters", integer_type<int>(0, alife::max_population));
LO6RS_PROPERTY(hunter_limit, "Hunter population limit",
               integer_type<int>(0, alife::max_population));
LO6RS_PROPERTY(ambient_food, "Ambient food", integer_type<int>(0, 8));
LO6RS_PROPERTY(prey_reward, "Prey energy", integer_type<int>(1, 50));
LO6RS_PROPERTY(mutation_rate, "Mutation percent", integer_type<int>(0, 100));
LO6RS_PROPERTY(seed, "Seed", integer_type<std::uint32_t>(1));
LO6RS_PROFILE("asset-header", "Asset header settings",
              {{"title", "Title"},
               {"grazer_start", "Initial grazers"},
               {"hunter_start", "Initial hunters"},
               {"hunter_limit", "Hunter population limit"},
               {"ambient_food", "Ambient food"},
               {"prey_reward", "Prey energy"},
               {"mutation_rate", "Mutation percent"},
               {"seed", "Seed"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::TerrainSpec, "Terrain record")
LO6RS_PROPERTY(kind, "Kind", integer_type<int>(0, 3));
LO6RS_PROPERTY(x, "X", integer_type<int>(0, 63));
LO6RS_PROPERTY(y, "Y", integer_type<int>(0, 63));
LO6RS_PROPERTY(parameter, "Parameter", integer_type<int>(1, 100));
LO6RS_RESOURCE_PROPERTY(wall_type, "Wall type");
// Illustrative older schema: same native data, different names and order.
LO6RS_PROFILE("legacy", "Legacy terrain record",
              {{"x", "Column"},
               {"y", "Row"},
               {"kind", "Kind"},
               {"parameter", "Strength"},
               {"wall_type", "Wall type"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Baseline, "ALife baseline")
LO6RS_PROPERTY(terrain, "Terrain",
               sequence_type<alife::TerrainSpec>(object_type<alife::TerrainSpec>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Level, "ALife level")
LO6RS_PROPERTY(
    terrain, "Terrain",
    sequence_type<std::shared_ptr<alife::Terrain>>(shared_object_type<alife::Terrain>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Creature, "ALife creature")
LO6RS_PRESENTED_PROPERTY(id, "ID", PropertyPresentation::non_editable, integer_type<int>(1));
LO6RS_PRESENTED_PROPERTY(x, "X", PropertyPresentation::hidden, integer_type<int>(0, 63));
LO6RS_PRESENTED_PROPERTY(y, "Y", PropertyPresentation::hidden, integer_type<int>(0, 63));
LO6RS_PROPERTY(energy, "Energy", integer_type<int>(1, 100, 20));
LO6RS_PRESENTED_PROPERTY(age, "Age", PropertyPresentation::non_editable,
                         integer_type<int>(0, alife::max_generation));
LO6RS_PROPERTY(thrift, "Thrift", integer_type<int>(-1, 1));
LO6RS_RESOURCE_PROPERTY(living_type, "Living type");
LO6RS_PROPERTY(creature_target, "Creature target", weak_object_type<alife::Creature>());
LO6RS_PROPERTY(food_target, "Food target", weak_object_type<alife::Food>());
LO6RS_PROPERTY(status, "Status", alife::creature_status_type());
LO6RS_METHOD(heal, "Heal", integer_type<int>(1, 100),
             parameter("amount", integer_type<int>(1, 30, 5), 10));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS(alife::CooperativeCreature, "Cooperative creature")
LO6RS_PROPERTY(allies, "Allies",
               map_type<int, std::weak_ptr<alife::Creature>>(integer_type<int>(1),
                                                             weak_object_type<alife::Creature>()));
LO6RS_PROPERTY(reserve, "Energy reserve", integer_type<int>(1, 100, 12));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS(alife::EcologicalCreature, "Ecological creature")
LO6RS_PROPERTY(color, "Color", rgba8_type());
LO6RS_PROPERTY(preferred_color, "Preferred prey color", rgba8_type());
LO6RS_PROPERTY(waypoint, "Waypoint", optional_type(point_type(integer_type<int>(0, 63))));
LO6RS_PROPERTY(companion, "Companion", object_pointer_type<alife::Creature>());
LO6RS_PROPERTY(senses, "Senses", alife::ecology_senses_type());
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS(alife::EvolvingTrailCreature, "Evolving trail creature")
LO6RS_PROPERTY(trail_response, "Inherited trail response", integer_type<int>(-3, 3));
LO6RS_PROPERTY(emission, "Inherited scent emission", integer_type<int>(0, 3, 1));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS(alife::ReproductiveCreature, "Reproductive creature")
LO6RS_PROPERTY(reproduction_mode, "Reproductive strategy",
               enum_type<alife::ReproductionMode>(
                   {{alife::ReproductionMode::clonal, {"clonal", "Clonal"}},
                    {alife::ReproductionMode::facultative, {"facultative", "Facultative"}},
                    {alife::ReproductionMode::sexual, {"sexual", "Sexual"}}},
                   alife::ReproductionMode::clonal));
LO6RS_PROPERTY(mating_type, "Mating type",
               enum_type<alife::MatingType>({{alife::MatingType::a, {"a", "A"}},
                                             {alife::MatingType::b, {"b", "B"}}},
                                            alife::MatingType::a));
LO6RS_PROPERTY(mating_emission, "Mating emission alleles",
               array_type<int, 2>(integer_type<int>(0, 3, 2)));
LO6RS_PROPERTY(mating_response, "Mating response alleles",
               array_type<int, 2>(integer_type<int>(0, 3, 2)));
LO6RS_PROPERTY(cooldown, "Reproductive cooldown", integer_type<int>(0, 4));
LO6RS_PRESENTED_PROPERTY(parent_ids, "Parent IDs", PropertyPresentation::non_editable,
                         array_type<int, 2>(integer_type<int>(0)));
LO6RS_PRESENTED_PROPERTY(
    parents, "Living parents", PropertyPresentation::non_editable,
    array_type<std::weak_ptr<alife::Creature>, 2>(weak_object_type<alife::Creature>()));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS(alife::Genome, "Genome")
LO6RS_PROPERTY(loci, "Loci",
               map_type<std::string, alife::Alleles>(string_type(),
                                                     array_type<int, 2>(integer_type<int>(-1, 1))));
LO6RS_PROPERTY(preferences, "Prototype affinities",
               map_type<std::string, std::vector<alife::LivingRef>>(
                   string_type(),
                   sequence_type<alife::LivingRef>(resource_index_type<alife::LivingRef>())));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::GeneticCreature, "Genetic creature")
LO6RS_PROPERTY(genome, "Genome", object_type<alife::Genome>());
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS(alife::Bookmark, "ALife cell bookmark")
LO6RS_PROPERTY(position, "Position", value_type<alife::CellPosition>());
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS(alife::TerrainPreview, "ALife terrain preview")
LO6RS_PROPERTY(image, "Image", image_type());
LO6RS_PROPERTY(boundary, "Boundary", polygon_type(integer_type<int>(0, 64)));
LO6RS_PROPERTY(color, "Color", rgba8_type());
LO6RS_PROPERTY(label, "Label", cstring_type(64, true));
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS(alife::Game, "ALife save")
LO6RS_PROPERTY(baseline, "Original level", object_type<alife::Level>());
LO6RS_PROPERTY(level, "Level", shared_object_type<alife::Level>(false));
LO6RS_PROPERTY(landmark, "Landmark", shared_object_type<alife::Terrain>());
LO6RS_PROPERTY(generation, "Generation", integer_type<int>(0, alife::max_generation));
LO6RS_PROPERTY(next_id, "Next ID", integer_type<int>(1));
LO6RS_PROPERTY(rng, "Random state", integer_type<std::uint32_t>(1));
LO6RS_PROPERTY(
    creatures, "Creatures",
    sequence_type<std::shared_ptr<alife::Creature>>(shared_object_type<alife::Creature>()));
LO6RS_PROPERTY(tracked, "Tracked creature", weak_object_type<alife::Creature>());
LO6RS_PROFILE("legacy_save", "Legacy save",
              {CSerializedField::adapt<alife::Game, alife::Baseline>(
                   "Original level", object_type<alife::Baseline>(),
                   [](const alife::Game&) -> alife::Baseline {
                       throw serialization::Error("legacy save writing unsupported");
                   },
                   [](alife::Game& game, const alife::Baseline& old) {
                       game.baseline = *alife::materialize(old);
                   }),
               {"level", "Level"},
               {"landmark", "Landmark"},
               {"generation", "Generation"},
               {"next_id", "Next ID"},
               {"rng", "Random state"},
               {"creatures", "Creatures"},
               {"tracked", "Tracked creature"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::TrailGame, "Trail world")
LO6RS_PROPERTY(trails, "Pheromone field", image_type());
LO6RS_PROPERTY(history, "Peak history", byte_buffer_type());
LO6RS_PROPERTY(kernel, "Diffusion kernel",
               array_type<std::array<int, 3>, 3>(array_type<int, 3>(integer_type<int>(0, 8))));
LO6RS_PROPERTY(decay, "Decay", integer_type<int>(0, 255, 2));
LO6RS_PROPERTY(deposit, "Deposit", integer_type<int>(0, 255, 48));
LO6RS_PROPERTY(sensitivity, "Sensitivity", float_type<double>(0.0, 1.0, 0.5));
LO6RS_PROPERTY(policy, "Trail policy",
               enum_type<alife::TrailPolicy>({{alife::TrailPolicy::follow, {"follow", "Follow"}},
                                              {alife::TrailPolicy::avoid, {"avoid", "Avoid"}},
                                              {alife::TrailPolicy::ignore, {"ignore", "Ignore"}}},
                                             alife::TrailPolicy::follow));
LO6RS_PROPERTY(label, "Label", cstring_type(64, true));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::ReproductiveGame, "Reproductive ecology")
LO6RS_PROPERTY(mating_fields, "Mating fields", array_type<Image, 2>(image_type()));
LO6RS_PROPERTY(transition_per_million, "Strategy mutation per million",
               integer_type<int>(0, 1000000, 10));
LO6RS_PRESENTED_PROPERTY(clonal_births, "Clonal births", PropertyPresentation::non_editable,
                         integer_type<int>(0));
LO6RS_PRESENTED_PROPERTY(sexual_births, "Sexual births", PropertyPresentation::non_editable,
                         integer_type<int>(0));
LO6RS_PRESENTED_PROPERTY(strategy_mutations, "Strategy mutations",
                         PropertyPresentation::non_editable, integer_type<int>(0));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::FounderBroodGame, "Founder brood ecology")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::EvolutionExperiment, "Evolution experiment")
LO6RS_PROPERTY(worlds, "Worlds",
               map_type<std::string, std::shared_ptr<alife::Game>>(
                   string_type(), shared_object_type<alife::Game>(false)));
LO6RS_PROPERTY(archive, "Genome archive",
               map_type<std::string, alife::Genome>(string_type(), object_type<alife::Genome>()));
LO6RS_PROPERTY(selected, "Selected world", weak_object_type<alife::Game>(false));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::ArchiveAliasProbe, "Archive alias probe")
LO6RS_PROPERTY(experiment, "Experiment", shared_object_type<alife::EvolutionExperiment>(false));
LO6RS_PROPERTY(alias, "Alias", object_pointer_type<alife::Genome>());
LO6RS_END_CLASS()

namespace alife {
void require(bool condition, std::string_view message) {
    if (!condition)
        throw std::runtime_error(std::string(message));
}
// Two logical creature layouts, one compiled bridge, and no engine types in
// the simulation. The optional adapter supplies only a callable resolver.
struct BehaviorDefinition {
    const char* programmatic;
    const char* human;
    const char* callable;
    int threshold;
    bool predator;
};
constexpr BehaviorDefinition behavior_definitions[] = {
    {"ALifeCautiousGrazer", "Cautious grazer", "graze", 24, false},
    {"ALifePatientHunter", "Patient hunter", "hunt", 30, true}};
const BehaviorDefinition* behavior_definition(std::string_view name, bool human) {
    for (const auto& definition : behavior_definitions)
        if (name == (human ? definition.human : definition.programmatic))
            return &definition;
    return nullptr;
}
class BehaviorHost {
    using Declarations = scripting::ClassDeclarations;
    std::shared_ptr<scripting::Session> session_ = std::make_shared<scripting::Session>();
    Declarations declarations_;
    static Declarations::CallableResolver
    native_resolver(const std::shared_ptr<scripting::Session>& session) {
        using namespace scripting;
        return [weak = std::weak_ptr(session)](std::string_view name) -> Session::Callable {
            require(name == "hunt" || name == "graze", "unknown behavior callable");
            return [weak, hunter = name == "hunt"](const Array& args) -> Value {
                auto active = weak.lock();
                require(bool(active), "expired behavior session");
                auto self = std::get<ObjectToken>(args.at(0));
                const auto energy = std::get<double>(active->get(self, "energy"));
                const auto threshold = std::get<double>(active->get(self, "threshold"));
                return energy >= threshold &&
                       (!hunter || std::get<bool>(active->get(self, "patient")));
            };
        };
    }
    static Declarations::CallableResolver
    resolver(bool javascript, const std::shared_ptr<scripting::Session>& session) {
        if (!javascript)
            return native_resolver(session);
#ifdef LO6RS_ALIFE_JS
        return javascript_behavior_resolver(session);
#else
        throw std::invalid_argument("JavaScript behavior adapter not built");
#endif
    }

public:
    explicit BehaviorHost(bool javascript)
        : declarations_(session_, resolver(javascript, session_)) {
        using namespace scripting;
        declarations_.allow_base(Creature::static_class_info());
        declarations_.allow_type<int>(
            "energy", [](Session& session, const std::optional<Value>& value) {
                auto type = integer_type<int>(0, 100);
                return value ? integer_type<int>(
                                   0, 100, std::any_cast<int>(session.decode_value(*type, *value)))
                             : type;
            });
        declarations_.allow_type<bool>("flag", [](Session& session,
                                                  const std::optional<Value>& value) {
            return value ? boolean_type(
                               std::any_cast<bool>(session.decode_value(*boolean_type(), *value)))
                         : boolean_type();
        });
    }
    const CClassInfo& ensure(const BehaviorDefinition& definition) {
        using namespace scripting;
        for (auto cls : class_registry())
            if (cls->name().programmatic == definition.programmatic)
                return *cls;
        Array properties{
            Value(Array{std::string("threshold"), std::string("Movement threshold"),
                        std::string("energy"), Array{double(definition.threshold)},
                        Array{Value(Array{std::string("units"), std::string("energy")})}})};
        if (definition.predator)
            properties.push_back(Array{std::string("patient"), std::string("Patient"),
                                       std::string("flag"), Array{true}, Array{}});
        return declarations_.define(Array{
            std::string(definition.programmatic), std::string(definition.human),
            std::string(Creature::static_class_info().name().programmatic), properties,
            Array{Value(Array{std::string("behavior_family"), std::string(definition.callable)})},
            Array{
                Value(Array{std::string("permits_movement"), std::string(definition.callable)})}});
    }
};
// Command-scoped, non-owning pointer. No provider is required for native play.
BehaviorHost* behavior_host = nullptr;
#ifdef LO6RS_ALIFE_JS
// Only explicitly supplied, trusted scripts can publish species. A save's
// class name is never a script filename or permission to execute code.
class ScriptSpeciesHost {
    using Declarations = scripting::ClassDeclarations;
    std::shared_ptr<scripting::Session> session_ = std::make_shared<scripting::Session>();
    std::shared_ptr<JavaScriptEngine> engine_ = make_javascript_engine(*session_);
    struct Registration {
        Declarations declarations;
        std::vector<const CClassInfo*> species;
        bool accepting = true;
    };
    std::shared_ptr<Registration> registration_;

public:
    explicit ScriptSpeciesHost(const fs::path& script)
        : registration_(std::make_shared<Registration>(
              Registration{Declarations(session_,
                                        [weak = std::weak_ptr(engine_)](std::string_view name) {
                                            auto active = weak.lock();
                                            require(bool(active), "expired species engine");
                                            return active->retain_global_callable(name);
                                        }),
                           {},
                           true})) {
        using namespace scripting;
        auto& declarations = registration_->declarations;
        declarations.allow_base(GeneticCreature::static_class_info());
        declarations.allow_type<int>("energy", [](Session& session, const std::optional<Value>& v) {
            auto type = integer_type<int>(0, 100);
            return v ? integer_type<int>(0, 100,
                                         std::any_cast<int>(session.decode_value(*type, *v)))
                     : type;
        });
        declarations.allow_type<bool>("flag", [](Session& session, const std::optional<Value>& v) {
            return v ? boolean_type(std::any_cast<bool>(session.decode_value(*boolean_type(), *v)))
                     : boolean_type();
        });
        declarations.allow_type<Alleles>("alleles", [](Session&, const std::optional<Value>& v) {
            require(!v, "alleles use the semantic default [0, 0]");
            return array_type<int, 2>(integer_type<int>(-1, 1));
        });
        engine_->bind_host_callable(
            "defineSpecies", [weak = std::weak_ptr(registration_)](const Array& args) -> Value {
                auto active = weak.lock();
                require(active && active->accepting, "species declarations are closed");
                require(args.size() == 1, "expected one species declaration");
                const auto& cls = active->declarations.define(std::get<Array>(args.front()));
                active->species.push_back(&cls);
                return std::string(cls.name().programmatic);
            });
        require(fs::file_size(script) <= (1u << 20), "species script too large");
        std::ifstream input(script, std::ios::binary);
        require(bool(input), "cannot open species script");
        const std::string source((std::istreambuf_iterator<char>(input)), {});
        try {
            engine_->evaluate(source);
        } catch (...) {
            registration_->accepting = false;
            throw;
        }
        registration_->accepting = false;
        require(!registration_->species.empty(), "script declared no species");
    }
    bool allows(const CClassInfo& cls) const {
        const auto& species = registration_->species;
        return std::find(species.begin(), species.end(), &cls) != species.end();
    }
    const CClassInfo& find(std::string_view name) const {
        for (auto cls : registration_->species)
            if (cls->name().programmatic == name)
                return *cls;
        throw std::invalid_argument("species not declared by the supplied script");
    }
};
ScriptSpeciesHost* script_species_host = nullptr;
#endif
// Explicit PRNG: no implementation-dependent standard distributions or hidden
// state. Unsigned arithmetic and modulo define the reproducible demo sequence.
int random(std::uint32_t& state, int limit) {
    require(state != 0 && limit > 0, "invalid random state or bound");
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return static_cast<int>(state % static_cast<std::uint32_t>(limit));
}
Context context(bool canonical = false, bool legacy_level = false) {
    Context c;
    if (legacy_level)
        c.select(TerrainSpec::static_class_info(), "legacy");
    c.max_collection = 8192;
    // Inline Text may discover a new creature through an ally map before the
    // population sequence reaches it. Budget for a path through all 140
    // creatures, plus container framing, without changing library defaults.
    c.max_depth = 8 * max_population + 32;
    c.max_graph_bytes = max_save_bytes;
    c.object_identity =
        canonical ? ObjectIdentityEncoding::sequential : ObjectIdentityEncoding::address32;
    if (behavior_host)
        c.load_graph_class = [](std::string_view name, const Format& f) {
            if (auto definition = behavior_definition(name, f.human_readable))
                behavior_host->ensure(*definition);
        };
    c.allow_graph_class = [](const CClassInfo& t) {
#ifdef LO6RS_ALIFE_JS
        if (script_species_host && script_species_host->allows(t))
            return true;
#endif
        if (behavior_host && dynamic_cast<const CRuntimeDefinedClass*>(&t) &&
            t.is_a(Creature::static_class_info()) &&
            behavior_definition(t.name().programmatic, false))
            return true;
        return &t == &Level::static_class_info() || &t == &Wall::static_class_info() ||
               &t == &Food::static_class_info() || &t == &Hazard::static_class_info() ||
               &t == &FertilityZone::static_class_info() || &t == &Spring::static_class_info() ||
               &t == &Game::static_class_info() || &t == &TrailGame::static_class_info() ||
               &t == &ReproductiveGame::static_class_info() ||
               &t == &FounderBroodGame::static_class_info() ||
               &t == &Creature::static_class_info() ||
               &t == &CooperativeCreature::static_class_info() ||
               &t == &EcologicalCreature::static_class_info() ||
               &t == &EvolvingTrailCreature::static_class_info() ||
               &t == &ReproductiveCreature::static_class_info() ||
               &t == &GeneticCreature::static_class_info() || &t == &Genome::static_class_info() ||
               &t == &EvolutionExperiment::static_class_info() ||
               &t == &Bookmark::static_class_info() || &t == &TerrainPreview::static_class_info();
    };
    return c;
}
const Format& file_format(const fs::path& path) {
    if (path.extension() == ".bin")
        return format<Binary>();
    if (path.extension() == ".wire")
        return format<Wire>();
    return format<Text>();
}
std::string encode(const CObject& object, const Format& f, bool level, bool canonical = false,
                   bool legacy_level = false) {
    std::ostringstream out(std::ios::binary);
    if (level && !legacy_level && f.tree_class_write)
        write_tree(out, object, f, context(false, legacy_level));
    else if (level)
        write_object(out, object, f, context(false, legacy_level));
    else
        write_graph(out, object, f, context(canonical));
    return out.str();
}
template <class T>
std::shared_ptr<T> decode(std::istream& in, const Format& f, bool level,
                          bool legacy_level = false) {
    std::shared_ptr<T> root;
    if (level && !legacy_level && f.tree_class_read) {
        root = std::dynamic_pointer_cast<T>(
            read_tree_strict(in, f, context(false, legacy_level), T::static_class_info()));
    } else if (level) {
        root = memory::make_shared<T>();
        read_object_strict(in, *root, f, context(false, legacy_level));
    } else {
        auto graph = read_graph_strict(in, f, context());
        root = std::dynamic_pointer_cast<T>(graph.shared_root());
        if (auto game = dynamic_cast<const Game*>(root.get()))
            validate_companions(*game);
        if (auto experiment = dynamic_cast<const EvolutionExperiment*>(root.get()))
            for (const auto& entry : experiment->worlds)
                if (entry.second)
                    validate_companions(*entry.second);
    }
    if (f.human_readable)
        in >> std::ws;
    require(in.peek() == EOF, "trailing file data");
    require(root != nullptr, "wrong document root");
    // Keep only the root after checking borrowed ecological aliases against
    // owning world membership. Dead creatures can then expire.
    return root;
}
template <class T>
std::shared_ptr<T> load(const fs::path& path, bool level, bool legacy_level = false) {
    std::ifstream in(path, std::ios::binary);
    require(bool(in), "cannot open input: " + path.string());
    require(fs::file_size(path) <= max_save_bytes, "input too large");
    return decode<T>(in, file_format(path), level, legacy_level);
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
void save(const fs::path& path, const CObject& object, bool level, bool legacy_level = false) {
    write_new(path, encode(object, file_format(path), level, false, legacy_level));
}
int cell(const Level& level, int x, int y) {
    return y * level.width + x;
}
bool inside(const Level& level, int x, int y) {
    return x >= 0 && x < level.width && y >= 0 && y < level.height;
}
void validate_zone(const Level& level, const FertilityZone& zone) {
    require(zone.vertices.size() >= 3 && zone.vertices.size() <= 64 && zone.bonus >= 1 &&
                zone.bonus <= 12,
            "invalid fertility zone");
    int area = 0;
    for (std::size_t i = 0; i < zone.vertices.size(); ++i) {
        const auto& a = zone.vertices[i];
        const auto& b = zone.vertices[(i + 1) % zone.vertices.size()];
        require(inside(level, a.x, a.y) && inside(level, b.x, b.y) && a != b,
                "invalid fertility vertex");
        area += a.x * b.y - b.x * a.y;
    }
    require(area != 0, "degenerate fertility polygon");
}
// No allocations for ordinary levels; overlapping zones add up to a bounded
// food supplement. Separate from the solid/single-cell terrain grid.
std::vector<int> fertility(const Level& level) {
    std::vector<int> result;
    for (const auto& t : level.terrain) {
        auto zone = dynamic_cast<const FertilityZone*>(t.get());
        if (!zone)
            continue;
        if (result.empty())
            result.resize(static_cast<std::size_t>(level.width * level.height));
        for (int y = 0; y < level.height; ++y)
            for (int x = 0; x < level.width; ++x)
                if (zone->contains({x, y})) {
                    auto& value = result[cell(level, x, y)];
                    value = std::min(24, value + zone->bonus);
                }
    }
    return result;
}
using Grid = std::vector<Terrain*>;
Grid grid(const Level& level) {
    require(level.width >= 8 && level.width <= 64 && level.height >= 8 && level.height <= 64,
            "invalid level dimensions");
    Grid result(static_cast<std::size_t>(level.width * level.height));
    std::unordered_set<const FertilityZone*> zones;
    for (const auto& t : level.terrain) {
        require(t && inside(level, t->x, t->y), "invalid terrain coordinate");
        if (auto zone = dynamic_cast<const FertilityZone*>(t.get())) {
            validate_zone(level, *zone);
            require(zones.insert(zone).second && zones.size() <= 32,
                    "duplicate or too many fertility zones");
            continue;
        }
        if (auto wall = dynamic_cast<Wall*>(t.get()))
            require(wall->wall_type && wall->hp > 0 && wall->hp <= wall->wall_type->max_hp,
                    "invalid wall type or HP");
        auto& slot = result[cell(level, t->x, t->y)];
        require(!slot, "duplicate terrain cell");
        slot = t.get();
    }
    return result;
}
bool open(const Grid& terrain, int index, const LivingRef* type = nullptr) {
    if (auto wall = dynamic_cast<Wall*>(terrain[index]); wall && type)
        return wall->permits(*type);
    return !terrain[index] || !terrain[index]->solid();
}
void validate(const Level& level) {
    auto terrain = grid(level);
    int capacity = 0;
    for (int i = 0; i < static_cast<int>(terrain.size()); ++i)
        capacity += open(terrain, i);
    require(!level.title.empty() && level.seed != 0 && level.grazer_start >= 0 &&
                level.hunter_start >= 0 && level.hunter_start <= level.hunter_limit &&
                level.grazer_start + level.hunter_start <= std::min(capacity, max_population),
            "invalid initial population or level settings");
}
template <class T> std::shared_ptr<T> place(Level& level, int x, int y) {
    auto t = memory::make_shared<T>();
    t->x = x;
    t->y = y;
    if constexpr (std::is_same_v<T, Wall>)
        t->set_type(wall_types().find_canonical_id("stone"));
    level.terrain.push_back(t);
    return t;
}
Baseline baseline_from(const Level& level) {
    Baseline result;
    static_cast<LevelSettings&>(result) = level;
    for (const auto& t : level.terrain) {
        TerrainSpec record;
        record.x = t->x;
        record.y = t->y;
        if (auto wall = dynamic_cast<const Wall*>(t.get())) {
            record.kind = 0;
            record.parameter = wall->hp;
            record.set_type(wall->wall_type.index());
        } else if (auto food = dynamic_cast<const Food*>(t.get())) {
            record.kind = 1;
            record.parameter = food->nutrition;
        } else if (auto hazard = dynamic_cast<const Hazard*>(t.get())) {
            record.kind = 2;
            record.parameter = hazard->damage;
        } else if (auto spring = dynamic_cast<const Spring*>(t.get())) {
            record.kind = 3;
            record.parameter = spring->healing;
        } else
            throw std::runtime_error("unknown terrain kind");
        result.terrain.push_back(record);
    }
    return result;
}
std::shared_ptr<Level> materialize(const Baseline& baseline) {
    auto level = memory::make_shared<Level>();
    static_cast<LevelSettings&>(*level) = baseline;
    for (const auto& record : baseline.terrain) {
        require(record.kind >= 0 && record.kind <= 3, "invalid terrain kind");
        if (record.kind == 0) {
            require(bool(record.wall_type), "wall requires a prototype");
            auto wall = place<Wall>(*level, record.x, record.y);
            wall->set_type(record.wall_type.index());
            wall->hp = record.parameter;
        } else {
            require(!record.wall_type && record.parameter >= 1 && record.parameter <= 30,
                    "invalid non-wall terrain parameter");
            if (record.kind == 1)
                place<Food>(*level, record.x, record.y)->nutrition = record.parameter;
            if (record.kind == 2)
                place<Hazard>(*level, record.x, record.y)->damage = record.parameter;
            if (record.kind == 3)
                place<Spring>(*level, record.x, record.y)->healing = record.parameter;
        }
    }
    validate(*level);
    return level;
}
std::shared_ptr<Level> clone_level(const Level& level) {
    auto bytes = encode(level, format<Text>(), true);
    std::istringstream in(bytes);
    return decode<Level>(in, format<Text>(), true);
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
            auto level = load<Level>(path, true);
            validate(*level);
            return std::make_unique<LevelAsset>(LevelAsset{level});
        });
    levels().seal();
}
std::shared_ptr<Level> generate(int kind, std::uint32_t seed) {
    auto level = memory::make_shared<Level>();
    level->seed = seed;
    auto rng = seed;
    level->title = kind == 0 ? "Maze" : kind == 1 ? "Meadow" : "Volcanic springs";
    level->ambient_food = kind == 2 ? 1 : 2;
    level->mutation_rate = kind == 2 ? 15 : 8;
    level->hunter_start = kind == 0 ? 6 : 9;
    level->hunter_limit = kind == 0 ? 12 : kind == 1 ? 18 : 24;
    // Alternating openings in vertical walls make a connected maze.
    for (int x = 0; x < level->width; ++x) {
        if (x == 0 || x == level->width - 1) {
            for (int y = 0; y < level->height; ++y)
                place<Wall>(*level, x, y);
        } else {
            place<Wall>(*level, x, 0);
            place<Wall>(*level, x, level->height - 1);
            if (kind == 0 && x % 5 == 0) {
                int gap = (x / 5 % 2 ? 2 : level->height - 5) + random(rng, 2);
                for (int y = 1; y < level->height - 1; ++y)
                    if (y < gap || y >= gap + 3) {
                        auto wall = place<Wall>(*level, x, y);
                        if (y % 7 == 0 || y % 7 == 1) {
                            wall->set_type(
                                wall_types().find_canonical_id(y % 7 == 0 ? "brittle" : "gate"));
                            wall->hp = wall->wall_type->max_hp;
                        }
                    }
            }
        }
    }
    auto terrain = grid(*level);
    for (int y = 1; y < level->height - 1; ++y) {
        for (int x = 1; x < level->width - 1; ++x) {
            if (terrain[cell(*level, x, y)])
                continue;
            int roll = random(rng, 100);
            if (roll < (kind == 1 ? 30 : 19))
                place<Food>(*level, x, y)->nutrition = 5 + random(rng, 10);
            else if (roll < (kind == 2 ? 42 : 34))
                place<Hazard>(*level, x, y)->damage = 2 + random(rng, 6);
            else if (roll < (kind == 2 ? 60 : 40))
                place<Spring>(*level, x, y)->healing = 2 + random(rng, 5);
        }
    }
    validate(*level);
    return level;
}
constexpr const char* filenames[] = {"maze.level", "meadow.level", "volcanic.level"};
void generate_files(const fs::path& directory, std::uint32_t seed) {
    fs::create_directories(directory);
    for (int kind = 0; kind < 3; ++kind) {
        auto level = generate(kind, seed + static_cast<std::uint32_t>(kind));
        save(directory / filenames[kind], *level, true);
    }
}
std::shared_ptr<Creature> create(bool hunter, const CClassInfo* runtime = nullptr) {
    auto c = runtime ? std::dynamic_pointer_cast<Creature>(memory::share(runtime->create()))
                     : memory::make_shared<Creature>();
    require(bool(c), "invalid creature factory");
    c->set_type(living_types().find_canonical_id(hunter ? "hunter" : "grazer"));
    return c;
}
bool hunter(const Creature& creature) {
    return creature.living_type->predator;
}
std::shared_ptr<Game> new_game(std::string_view name, std::optional<std::uint32_t> seed = {}) {
    auto game = memory::make_shared<Game>();
    LevelRef source(levels().find_canonical_id(name));
    game->baseline = *source->data;
    game->level = clone_level(game->baseline);
    const auto& level = *game->level;
    if (!level.terrain.empty())
        game->landmark = level.terrain.front();
    game->rng = seed.value_or(level.seed);
    auto terrain = grid(level);
    std::vector<int> free;
    for (int i = 0; i < static_cast<int>(terrain.size()); ++i)
        if (open(terrain, i))
            free.push_back(i);
    for (int i = 0; i < level.grazer_start + level.hunter_start; ++i) {
        const bool h = i >= level.grazer_start;
        const int role_index = h ? i - level.grazer_start : i;
        const auto* runtime = behavior_host && role_index % 2 == 1
                                  ? &behavior_host->ensure(behavior_definitions[h ? 1 : 0])
                                  : nullptr;
        auto c = create(h, runtime);
        if (i < level.grazer_start && i % 5 == 0)
            c->set_type(living_types().find_canonical_id("scout"));
        auto index = random(game->rng, static_cast<int>(free.size()));
        int position = free[index];
        free[index] = free.back();
        free.pop_back();
        c->id = game->next_id++;
        c->x = position % level.width;
        c->y = position / level.width;
        c->energy = 20 + random(game->rng, 15);
        c->thrift = random(game->rng, 3) - 1;
        game->creatures.push_back(c);
    }
    if (!game->creatures.empty())
        game->tracked = game->creatures.front();
    return game;
}
void validate(const Game& game) {
    require(bool(game.level), "save has no level");
    validate_companions(game);
    validate(game.baseline);
    const auto& level = *game.level;
    std::unordered_set<const Terrain*> original_terrain;
    for (const auto& t : game.baseline.terrain)
        original_terrain.insert(t.get());
    for (const auto& t : level.terrain)
        require(!original_terrain.contains(t.get()), "original level aliases mutable terrain");
    require(!game.landmark || std::find(level.terrain.begin(), level.terrain.end(),
                                        game.landmark) != level.terrain.end(),
            "landmark not in world");
    auto terrain = grid(level);
    if (auto trails = dynamic_cast<const TrailGame*>(&game)) {
        trails->trails.validate();
        require(trails->trails.format == PixelFormat::indexed8 &&
                    trails->trails.width == static_cast<unsigned>(level.width) &&
                    trails->trails.height == static_cast<unsigned>(level.height) &&
                    trails->trails.palette.bytes.size() == 1024 &&
                    trails->history.bytes.size() <= 256 &&
                    trails->history.bytes.size() <= static_cast<std::size_t>(game.generation),
                "invalid trail world raster or history");
        for (auto p : TrailGame::static_class_info().properties())
            p->type().validate(p->address(*trails));
        int weight = 0;
        for (const auto& row : trails->kernel)
            for (int v : row)
                weight += v;
        require(weight > 0, "empty diffusion kernel");
    }
    if (auto reproductive = dynamic_cast<const ReproductiveGame*>(&game)) {
        for (const auto& field : reproductive->mating_fields) {
            field.validate();
            require(field.format == PixelFormat::indexed8 &&
                        field.width == static_cast<unsigned>(level.width) &&
                        field.height == static_cast<unsigned>(level.height) &&
                        field.palette.bytes.size() == 1024,
                    "invalid mating field");
        }
        for (auto p : ReproductiveGame::static_class_info().properties())
            p->type().validate(p->address(*reproductive));
        const auto births =
            static_cast<std::int64_t>(reproductive->clonal_births) + reproductive->sexual_births;
        require(births < game.next_id && reproductive->strategy_mutations <= births,
                "invalid reproductive counters");
    }
    require(game.rng != 0 && game.generation >= 0 && game.generation <= max_generation &&
                game.next_id > 0 && game.creatures.size() <= max_population,
            "invalid game settings");
    std::unordered_set<int> ids, positions;
    auto tracked = game.tracked.lock();
    bool found = !tracked;
    int hunters = 0;
    std::unordered_set<const Creature*> members;
    std::unordered_set<const Terrain*> terrain_members;
    for (const auto& c : game.creatures)
        members.insert(c.get());
    for (const auto& t : level.terrain)
        terrain_members.insert(t.get());
    for (const auto& c : game.creatures) {
        require(c && c->living_type && c->id > 0 && c->id < game.next_id && c->energy > 0 &&
                    c->energy <= 100 && c->age >= 0 && c->age <= game.generation &&
                    c->thrift >= -1 && c->thrift <= 1 && inside(level, c->x, c->y),
                "invalid creature");
        creature_status_type()->validate(&c->status);
        int p = cell(level, c->x, c->y);
        require(open(terrain, p, &c->living_type) && ids.insert(c->id).second &&
                    positions.insert(p).second,
                "duplicate or blocked creature");
        if (auto target = c->creature_target.lock())
            require(target.get() != c.get() && members.contains(target.get()),
                    "invalid creature target");
        if (auto target = c->food_target.lock())
            require(terrain_members.contains(target.get()), "food target not in world");
        if (auto cooperative = dynamic_cast<const CooperativeCreature*>(c.get())) {
            require(cooperative->reserve >= 1 && cooperative->reserve <= 100,
                    "invalid cooperative energy reserve");
            for (const auto& [id, reference] : cooperative->allies) {
                auto ally = reference.lock();
                require(ally && ally.get() != c.get() && id == ally->id &&
                            members.contains(ally.get()) && hunter(*ally) == hunter(*c),
                        "invalid cooperative ally");
            }
        }
        if (auto ecological = dynamic_cast<const EcologicalCreature*>(c.get())) {
            ecology_senses_type()->validate(&ecological->senses);
            require(!ecological->waypoint ||
                        inside(level, ecological->waypoint->x, ecological->waypoint->y),
                    "waypoint outside level");
        }
        if (auto evolving = dynamic_cast<const EvolvingTrailCreature*>(c.get())) {
            require(evolving->trail_response >= -3 && evolving->trail_response <= 3 &&
                        evolving->emission >= 0 && evolving->emission <= 3,
                    "invalid inherited trail traits");
        }
        if (auto reproductive = dynamic_cast<const ReproductiveCreature*>(c.get())) {
            require(dynamic_cast<const ReproductiveGame*>(&game) && !hunter(*c),
                    "reproductive grazer outside reproductive world");
            for (auto p : ReproductiveCreature::static_class_info().properties())
                p->type().validate(p->address(*reproductive));
        }
        if (auto genetic = dynamic_cast<const GeneticCreature*>(c.get())) {
            require(genetic->genome.loci.contains("thrift"), "missing thrift locus");
            for (auto p : Genome::static_class_info().properties())
                p->type().validate(p->address(genetic->genome));
        }
        if (c == tracked)
            found = true;
        if (hunter(*c))
            ++hunters;
    }
    require(found, "tracked creature not in population");
    require(hunters <= level.hunter_limit, "hunter population exceeds level limit");
}
// Recovery is deliberately a separate non-simulating command. Keep the
// original ObjectGraph so opaque fields retain their original identity context.
void recover_game(const fs::path& input, const fs::path& output) {
    require(!behavior_host, "recovery requires definitions to be withheld");
    require(&file_format(input) == &format<Text>() && &file_format(output) == &format<Text>(),
            "recovery requires Text input and output");
    std::ifstream in(input, std::ios::binary);
    require(bool(in), "cannot open recovery input");
    require(fs::file_size(input) <= max_save_bytes, "input too large");
    auto c = context();
    c.allow_unknown_graph_class = [](std::string_view name, const CClassInfo& base) {
        return behavior_definition(name, true) && &base == &Creature::static_class_info();
    };
    c.unknown_classes = UnknownClassPolicy::preserve;
    c.unknown_fields = UnknownFieldPolicy::preserve;
    c.unknown_property_candidates = [](const CUnknownPropertySet&, const CUnknownProperty&,
                                       const Format&) -> memory::Vector<TypePtr> {
        return {boolean_type(), integer_type<int>(), string_type()};
    };
    c.promote_unknown_properties = true;
    auto graph = read_graph_permissive<Creature>(in, format<Text>(), c);
    in >> std::ws;
    require(in.peek() == EOF, "trailing file data");
    auto* game = dynamic_cast<Game*>(&graph.root());
    require(game != nullptr, "wrong document root");
    validate(*game);
    require(!graph.unknown_classes().empty(), "no unresolved behavior classes");
    for (std::size_t i = 0; i < graph.size(); ++i) {
        const auto& object = graph.at(i);
        if (auto data = object.generic_data(); data && data->unknown_class_name)
            require(object.generic_data() && object.generic_data()->unknown_class_name,
                    "unexpected directly serialized placeholder");
    }
    for (const auto& set : graph.unknown_property_sets())
        require(set->unresolved_class, "unexpected unknown property on native class");
    for (const auto& cls : graph.unknown_classes()) {
        std::cout << "soft error: unresolved class " << cls->name()
                  << " instances=" << cls->definitions->instance_count << '\n';
        for (const auto& p : cls->definitions->properties)
            std::cout << "  property " << p.name << " samples=" << p.observed_instances
                      << (p.suggested_type ? " promoted" : " opaque") << '\n';
    }
    std::ostringstream out(std::ios::binary);
    c.object_identity = graph.identity_encoding();
    write_graph(out, graph, format<Text>(), c);
    write_new(output, out.str());
}
template <class T> int distance(int x, int y, const T& target) {
    return std::abs(x - target.x) + std::abs(y - target.y);
}
// Retain an intention until its target disappears or changes role.
// Stable traversal order breaks equal-distance ties.
void choose_targets(Creature& c, const Game& game, const Level& level) {
    const bool h = hunter(c);
    auto target = c.creature_target.lock();
    if (!target || target.get() == &c || target->energy <= 0 || hunter(*target) == h) {
        c.creature_target.reset();
        int best = std::numeric_limits<int>::max();
        for (const auto& other : game.creatures) {
            if (other.get() == &c || other->energy <= 0 || hunter(*other) == h)
                continue;
            int d = distance(c.x, c.y, *other);
            if (auto observer = dynamic_cast<const EcologicalCreature*>(&c);
                h && observer && observer->senses_enabled(color_bit)) {
                if (auto prey = dynamic_cast<const EcologicalCreature*>(other.get())) {
                    const auto& desired = observer->preferred_color;
                    const auto& actual = prey->color;
                    d += (std::abs(int(desired.r) - int(actual.r)) +
                          std::abs(int(desired.g) - int(actual.g)) +
                          std::abs(int(desired.b) - int(actual.b))) /
                         32;
                } else
                    d += 24; // no known coloration
            }
            if (d < best) {
                best = d;
                c.creature_target = other;
            }
        }
    }
    if (h)
        c.food_target.reset();
    else if (c.food_target.expired()) {
        int best = std::numeric_limits<int>::max();
        for (const auto& terrain : level.terrain) {
            auto food = std::dynamic_pointer_cast<Food>(terrain);
            if (!food)
                continue;
            int d = distance(c.x, c.y, *food);
            if (d < best) {
                best = d;
                c.food_target = food;
            }
        }
    }
}
// Local steering rather than global pathfinding. Saved intentions influence
// the next move even when other targets are nearer.
int target_bias(const Creature& c, int x, int y) {
    if (c.behavior() == Behavior::wander)
        return 0;
    int bias = 0;
    if (auto target = c.creature_target.lock(); target && target->energy > 0) {
        int progress = distance(c.x, c.y, *target) - distance(x, y, *target);
        bias += hunter(c) ? c.drive() * progress : -c.drive() * progress;
    }
    if (auto food = c.food_target.lock())
        bias += c.drive() * (distance(c.x, c.y, *food) - distance(x, y, *food));
    if (auto ecological = dynamic_cast<const EcologicalCreature*>(&c)) {
        if (ecological->senses_enabled(waypoint_bit) && ecological->waypoint)
            bias += 2 * (distance(c.x, c.y, *ecological->waypoint) -
                         distance(x, y, *ecological->waypoint));
        if (ecological->senses_enabled(companion_bit) && ecological->companion &&
            ecological->companion->energy > 0)
            bias += 2 * (distance(c.x, c.y, *ecological->companion) -
                         distance(x, y, *ecological->companion));
    }
    return bias;
}
// Integer convolution with edge renormalization; no floating point feedback
// in the field evolution. The palette is visual, not a concentration scale.
void diffuse_image(Image& image, const DiffusionKernel& kernel, int decay, const Level& level) {
    auto& bytes = image.pixels.bytes;
    auto next = bytes;
    for (int y = 0; y < level.height; ++y)
        for (int x = 0; x < level.width; ++x) {
            int sum = 0, weight = 0;
            for (int ky = 0; ky < 3; ++ky)
                for (int kx = 0; kx < 3; ++kx) {
                    const int nx = x + kx - 1, ny = y + ky - 1;
                    if (!inside(level, nx, ny))
                        continue;
                    const int w = kernel[ky][kx];
                    sum += w * bytes[cell(level, nx, ny)];
                    weight += w;
                }
            const int p = cell(level, x, y);
            next[p] = static_cast<std::uint8_t>(
                std::max(0, (weight ? sum / weight : int(bytes[p])) - decay));
        }
    bytes.swap(next);
}
void diffuse(TrailGame& game, const Level& level) {
    diffuse_image(game.trails, game.kernel, game.decay, level);
}
int trail_bias(const TrailGame& game, const Creature& creature, int from, int to) {
    const auto& bytes = game.trails.pixels.bytes;
    const int gain = static_cast<int>(game.sensitivity * 16.0);
    const auto policy = hunter(creature) ? TrailPolicy::follow : game.policy;
    const int bias = (int(bytes[to]) - int(bytes[from])) * gain / 16;
    // Acquired preferences are intentional instance properties in the
    // opt-in dynamic title mode, not part of the class or the inherited genome.
    for (const auto& entry : creature.dynamic_properties())
        if (entry.key == "Trail response" && entry.tag == "trail-response")
            return bias * entry.value.get<int>();
    if (auto evolving = dynamic_cast<const EvolvingTrailCreature*>(&creature))
        return bias * evolving->trail_response / 3;
    if (policy == TrailPolicy::ignore)
        return 0;
    return policy == TrailPolicy::avoid ? -bias : bias;
}
void record_trails(TrailGame& game, const Level& level) {
    auto& bytes = game.trails.pixels.bytes;
    for (const auto& c : game.creatures)
        if (!hunter(*c)) {
            auto& v = bytes[cell(level, c->x, c->y)];
            auto evolving = dynamic_cast<const EvolvingTrailCreature*>(c.get());
            const int deposit = evolving ? game.deposit * evolving->emission / 3 : game.deposit;
            v = static_cast<std::uint8_t>(std::min(255, int(v) + deposit));
        }
    auto& history = game.history.bytes;
    if (history.size() == 256)
        history.erase(history.begin());
    history.push_back(*std::max_element(bytes.begin(), bytes.end()));
}
// Strong sensory processing and secretion have energetic costs.
int trail_cost(const Creature& creature) {
    auto evolving = dynamic_cast<const EvolvingTrailCreature*>(&creature);
    if (!evolving)
        return 0;
    return (std::abs(evolving->trail_response) == 3) +
           (!hunter(creature) && evolving->emission == 3);
}
// Reflect a one-step mutation at its boundary so it always changes the trait.
int mutate_trail_trait(int value, int low, int high, std::uint32_t& rng) {
    int next = value + (random(rng, 2) ? 1 : -1);
    if (next < low || next > high)
        next = 2 * value - next;
    return next;
}
int expression(const MatingAlleles& alleles) {
    return (alleles[0] + alleles[1] + 1) / 2;
}
std::size_t mating_index(MatingType type) {
    return type == MatingType::a ? 0 : 1;
}
bool reproductive_ready(const ReproductiveCreature& c) {
    return c.age >= 4 && c.cooldown == 0 && c.energy >= c.living_type->reproduction;
}
bool mating_ready(const ReproductiveCreature& c) {
    return c.reproduction_mode != ReproductionMode::clonal && reproductive_ready(c);
}
bool compatible(const ReproductiveCreature& a, const ReproductiveCreature& b) {
    return &a != &b && mating_ready(a) && mating_ready(b) && a.mating_type != b.mating_type &&
           a.living_type.index() == b.living_type.index() && &a.class_info() == &b.class_info();
}
int mating_bias(const ReproductiveGame& game, const Creature& c, int from, int to) {
    if (hunter(c)) {
        int sum = 0;
        for (const auto& field : game.mating_fields)
            sum += int(field.pixels.bytes[to]) - int(field.pixels.bytes[from]);
        return sum / 8; // predators eavesdrop on both mating channels
    }
    const auto* individual = dynamic_cast<const ReproductiveCreature*>(&c);
    if (!individual || !mating_ready(*individual))
        return 0;
    const auto& bytes = game.mating_fields[1 - mating_index(individual->mating_type)].pixels.bytes;
    return (int(bytes[to]) - int(bytes[from])) * expression(individual->mating_response) / 8;
}
void record_mating_fields(ReproductiveGame& game, const Level& level) {
    for (const auto& c : game.creatures) {
        auto individual = dynamic_cast<const ReproductiveCreature*>(c.get());
        if (!individual || !mating_ready(*individual))
            continue;
        auto& v = game.mating_fields[mating_index(individual->mating_type)]
                      .pixels.bytes[cell(level, c->x, c->y)];
        v = static_cast<std::uint8_t>(
            std::min(255, int(v) + 32 * expression(individual->mating_emission)));
    }
}
// A founder brood is a single strategy transition, not six independent
// mutation events. Require room for the entire drawn brood; otherwise defer
// the transition and use ordinary clonal reproduction. No extra energy is created.
bool founder_brood(ReproductiveGame& game, const Level& level, const Grid& terrain,
                   std::vector<Creature*>& occupied,
                   const std::shared_ptr<ReproductiveCreature>& parent, std::size_t& live) {
    const int count = 2 + random(game.rng, 5);
    const int budget = parent->energy / 2;
    if (live + count > max_population || budget < count)
        return false;
    std::vector<int> positions;
    // Expand through available cells to distance two, never through a wall
    // or another creature. This permits a six-child brood on a square grid.
    std::vector<int> frontier{cell(level, parent->x, parent->y)};
    constexpr int dx[] = {1, 0, -1, 0}, dy[] = {0, 1, 0, -1};
    for (int depth = 0; depth < 2; ++depth) {
        std::vector<int> next;
        for (int origin : frontier) {
            for (int d = 0; d < 4; ++d) {
                const int x = origin % level.width + dx[d], y = origin / level.width + dy[d];
                if (!inside(level, x, y))
                    continue;
                const int p = cell(level, x, y);
                if (!occupied[p] && open(terrain, p, &parent->living_type) &&
                    std::find(positions.begin(), positions.end(), p) == positions.end()) {
                    positions.push_back(p);
                    next.push_back(p);
                }
            }
        }
        frontier = std::move(next);
    }
    if (positions.size() < static_cast<std::size_t>(count))
        return false;
    require(game.next_id <= std::numeric_limits<int>::max() - count, "creature ID exhausted");
    std::vector<std::shared_ptr<ReproductiveCreature>> children;
    children.reserve(count);
    const int first_type = random(game.rng, 2);
    for (int i = 0; i < count; ++i) {
        const auto j = i + random(game.rng, static_cast<int>(positions.size()) - i);
        std::swap(positions[i], positions[j]);
        auto child =
            std::dynamic_pointer_cast<ReproductiveCreature>(create(false, &parent->class_info()));
        require(bool(child), "invalid reproductive creature factory");
        child->set_type(parent->living_type.index());
        child->id = game.next_id + i;
        child->x = positions[i] % level.width;
        child->y = positions[i] / level.width;
        child->energy = budget / count + (i < budget % count ? 1 : 0);
        child->parent_ids = {parent->id, 0};
        child->parents = {parent, {}};
        child->reproduction_mode = ReproductionMode::sexual;
        // Guarantee complementary types, then independently choose the rest.
        child->mating_type =
            (i < 2 ? (first_type + i) % 2 : random(game.rng, 2)) ? MatingType::b : MatingType::a;
        for (auto& allele : child->mating_emission)
            allele = random(game.rng, 4);
        for (auto& allele : child->mating_response)
            allele = random(game.rng, 4);
        child->thrift = random(game.rng, 3) - 1;
        child->trail_response = random(game.rng, 7) - 3;
        child->emission = random(game.rng, 4);
        // These presentation and control values are not genetic loci.
        child->color = parent->color;
        child->preferred_color = parent->preferred_color;
        child->senses = parent->senses;
        children.push_back(std::move(child));
    }
    game.creatures.reserve(game.creatures.size() + children.size());
    parent->energy -= budget;
    parent->cooldown = 4;
    game.next_id += count;
    game.clonal_births += count; // one biological parent per child
    ++game.strategy_mutations;   // one founder event per brood
    for (auto& child : children) {
        occupied[cell(level, child->x, child->y)] = child.get();
        game.creatures.push_back(std::move(child));
    }
    live += count;
    return true;
}
// Separate phase: both mates have finished moving and aging. Newborns cannot
// mate in this phase, and cooldown prevents either parent from being reused.
void reproduce(ReproductiveGame& game, const Level& level, const Grid& terrain,
               std::vector<Creature*>& occupied, std::size_t initial, std::size_t& live) {
    constexpr int dx[] = {1, 0, -1, 0}, dy[] = {0, 1, 0, -1};
    for (std::size_t i = 0; i < initial && live < max_population; ++i) {
        auto a = std::dynamic_pointer_cast<ReproductiveCreature>(game.creatures[i]);
        if (!a || !reproductive_ready(*a))
            continue;
        std::shared_ptr<ReproductiveCreature> b;
        if (mating_ready(*a)) {
            for (std::size_t j = 0; j < initial; ++j) {
                auto candidate = std::dynamic_pointer_cast<ReproductiveCreature>(game.creatures[j]);
                if (candidate && compatible(*a, *candidate) &&
                    distance(a->x, a->y, *candidate) == 1) {
                    b = std::move(candidate);
                    break;
                }
            }
        }
        if (!b && a->reproduction_mode == ReproductionMode::sexual)
            continue;
        const bool brood_transition = dynamic_cast<FounderBroodGame*>(&game) &&
                                      a->reproduction_mode == ReproductionMode::clonal;
        if (brood_transition && random(game.rng, 1000000) < game.transition_per_million &&
            founder_brood(game, level, terrain, occupied, a, live))
            continue;
        int position = -1;
        const int start = random(game.rng, 4);
        for (int j = 0; j < 4; ++j) {
            int d = (start + j) % 4, x = a->x + dx[d], y = a->y + dy[d];
            if (!inside(level, x, y))
                continue;
            int p = cell(level, x, y);
            if (!occupied[p] && open(terrain, p, &a->living_type)) {
                position = p;
                break;
            }
        }
        if (position < 0)
            continue;
        require(game.next_id < std::numeric_limits<int>::max(), "creature ID exhausted");
        auto child =
            std::dynamic_pointer_cast<ReproductiveCreature>(create(false, &a->class_info()));
        require(bool(child), "invalid reproductive creature factory");
        child->set_type(a->living_type.index());
        child->id = game.next_id++;
        child->x = position % level.width;
        child->y = position / level.width;
        const int contribution_a = a->energy / (b ? 4 : 2);
        const int contribution_b = b ? b->energy / 4 : 0;
        child->energy = contribution_a + contribution_b;
        a->energy -= contribution_a;
        a->cooldown = 4;
        if (b) {
            b->energy -= contribution_b;
            b->cooldown = 4;
        }
        child->parent_ids = {a->id, b ? b->id : 0};
        child->parents = {a, b};
        auto choose = [&]() -> const ReproductiveCreature& {
            return b && random(game.rng, 2) ? *b : *a;
        };
        child->thrift = choose().thrift;
        child->trail_response = choose().trail_response;
        child->emission = choose().emission;
        child->color = choose().color;
        child->preferred_color = choose().preferred_color;
        child->senses = choose().senses;
        child->reproduction_mode = choose().reproduction_mode;
        child->mating_type = choose().mating_type;
        auto inherit = [&](const MatingAlleles& x, const MatingAlleles& y) {
            return b ? MatingAlleles{x[random(game.rng, 2)], y[random(game.rng, 2)]} : x;
        };
        child->mating_emission =
            inherit(a->mating_emission, b ? b->mating_emission : a->mating_emission);
        child->mating_response =
            inherit(a->mating_response, b ? b->mating_response : a->mating_response);
        if (random(game.rng, 100) < level.mutation_rate) {
            auto& locus = random(game.rng, 2) ? child->mating_emission : child->mating_response;
            auto& allele = locus[random(game.rng, 2)];
            allele = mutate_trail_trait(allele, 0, 3, game.rng);
            // A facultative clonal lineage can eventually produce a compatible mate.
            if (random(game.rng, 4) == 0)
                child->mating_type =
                    child->mating_type == MatingType::a ? MatingType::b : MatingType::a;
            child->trail_response = mutate_trail_trait(child->trail_response, -3, 3, game.rng);
            child->emission = mutate_trail_trait(child->emission, 0, 3, game.rng);
            child->thrift = random(game.rng, 3) - 1;
        }
        // Explicit stepwise model; not a claim about real evolutionary mechanisms.
        if (!brood_transition && child->reproduction_mode != ReproductionMode::sexual &&
            random(game.rng, 1000000) < game.transition_per_million) {
            child->reproduction_mode = child->reproduction_mode == ReproductionMode::clonal
                                           ? ReproductionMode::facultative
                                           : ReproductionMode::sexual;
            ++game.strategy_mutations;
        }
        if (b)
            ++game.sexual_births;
        else
            ++game.clonal_births;
        occupied[position] = child.get();
        game.creatures.push_back(std::move(child));
        ++live;
    }
}
// Sequential turns with a deterministic randomized direction tie-break.
// Newborns act next generation; dead creatures are removed after this turn.
void step(Game& game, const Level& level, const Grid& terrain) {
    const auto nutrients = fertility(level);
    auto trails = dynamic_cast<TrailGame*>(&game);
    if (trails)
        diffuse(*trails, level);
    auto reproductive = dynamic_cast<ReproductiveGame*>(&game);
    if (reproductive) {
        for (auto& field : reproductive->mating_fields)
            diffuse_image(field, reproductive->kernel, reproductive->decay, level);
        for (auto& c : game.creatures)
            if (auto individual = dynamic_cast<ReproductiveCreature*>(c.get());
                individual && individual->cooldown)
                --individual->cooldown;
    }
    std::vector<Creature*> occupied(terrain.size());
    for (auto& c : game.creatures)
        occupied[cell(level, c->x, c->y)] = c.get();
    auto initial = game.creatures.size();
    std::size_t live = initial;
    int hunters = static_cast<int>(std::count_if(game.creatures.begin(), game.creatures.end(),
                                                 [](const auto& c) { return hunter(*c); }));
    constexpr int dx[] = {0, 1, 0, -1, 0};
    constexpr int dy[] = {0, 0, 1, 0, -1};
    for (std::size_t i = 0; i < initial; ++i) {
        auto c = game.creatures[i]; // vector may grow
        if (c->energy <= 0)
            continue;
        bool h = hunter(*c);
        if (auto genetic = dynamic_cast<GeneticCreature*>(c.get()))
            genetic->express_genome();
        choose_targets(*c, game, level);
        int old = cell(level, c->x, c->y), best = old, best_score = -10000;
        int rotation = random(game.rng, 5);
        bool attacked = false;
        const bool can_move =
            c->movement_enabled() && c->behavior() != Behavior::rest && c->permits_movement();
        for (int j = 0; j < 5; ++j) {
            int d = (j + rotation) % 5, x = c->x + dx[d], y = c->y + dy[d];
            if (d && !can_move)
                continue;
            if (!inside(level, x, y))
                continue;
            int p = cell(level, x, y);
            if (!open(terrain, p, &c->living_type)) {
                auto wall = dynamic_cast<Wall*>(terrain[p]);
                if (h && !attacked && wall && wall->wall_type->destructible) {
                    --wall->hp;
                    attacked = true;
                }
                if (!open(terrain, p, &c->living_type))
                    continue;
            }
            auto other = occupied[p];
            // Food patches shelter grazers from predation. Hunters may
            // cross an unoccupied patch but cannot attack a grazer there.
            bool prey = other && other != c.get() && h && !hunter(*other) &&
                        !dynamic_cast<const Food*>(terrain[p]);
            if (other && other != c.get() && !prey)
                continue;
            int effect = terrain[p] ? terrain[p]->effect() : 0;
            if (!h && !nutrients.empty())
                effect += nutrients[p];
            if (h && dynamic_cast<const Food*>(terrain[p]))
                effect = 0;
            // Small exploration term avoids completely stationary agents.
            int score = effect + (prey ? 20 : 0) + random(game.rng, 13) - (p == old ? 2 : 0) +
                        target_bias(*c, x, y);
            if (trails)
                score += trail_bias(*trails, *c, old, p);
            if (reproductive)
                score += mating_bias(*reproductive, *c, old, p);
            if (score > best_score) {
                best = p;
                best_score = score;
            }
        }
        auto victim = occupied[best];
        if (victim && victim != c.get()) {
            victim->energy = 0;
            occupied[best] = nullptr;
            --live;
            c->energy += level.prey_reward;
        }
        occupied[old] = nullptr;
        c->x = best % level.width;
        c->y = best / level.width;
        auto t = terrain[best];
        int effect = t ? t->effect() : 0;
        if (!h && !nutrients.empty())
            effect += nutrients[best];
        if (h && dynamic_cast<const Food*>(t))
            effect = 0;
        c->energy =
            std::min(100, c->energy + effect + (h ? 0 : level.ambient_food) -
                              std::max(1, c->living_type->metabolism - c->thrift + c->modifier()) -
                              (trails ? trail_cost(*c) : 0));
        if (auto individual = dynamic_cast<ReproductiveCreature*>(c.get());
            individual && mating_ready(*individual) && expression(individual->mating_emission) == 3)
            --c->energy;
        ++c->age;
        // Finite lifespan ensures turnover, including in abundant environments.
        if (c->age >= c->living_type->lifespan)
            c->energy = 0;
        if (c->energy <= 0) {
            --live;
            if (h)
                --hunters;
            continue;
        }
        occupied[best] = c.get();
        if (trails) {
            // Learning is local to this living creature. Newborns deliberately
            // do not inherit acquired preferences (their dynamic bag is empty).
            for (const auto& entry : c->dynamic_properties()) {
                if (entry.key != "Trail response" || entry.tag != "trail-response")
                    continue;
                int previous = entry.value.get<int>();
                int learned = std::clamp(previous + (effect > 0) - (effect < 0), -2, 2);
                if (learned != previous)
                    c->set_dynamic_property("Trail response", learned);
                break; // the bag may have been replaced
            }
        }
        // Stable map order makes multiple donations reproducible. Share only
        // surplus, with adjacent living allies below this creature's reserve.
        if (auto cooperative = dynamic_cast<CooperativeCreature*>(c.get())) {
            for (const auto& entry : cooperative->allies) {
                auto ally = entry.second.lock();
                if (!ally || ally->energy <= 0 || distance(c->x, c->y, *ally) > 1)
                    continue;
                const int amount = std::min(
                    {4, c->energy - cooperative->reserve, cooperative->reserve - ally->energy});
                if (amount > 0) {
                    c->energy -= amount;
                    ally->energy += amount;
                }
            }
        }
        if (dynamic_cast<ReproductiveCreature*>(c.get()))
            continue; // handled once, after all existing creatures have moved
        if (c->energy < c->living_type->reproduction || live >= max_population ||
            (h && hunters >= level.hunter_limit))
            continue;
        int start = random(game.rng, 4);
        for (int j = 0; j < 4; ++j) {
            int d = 1 + (j + start) % 4, x = c->x + dx[d], y = c->y + dy[d];
            if (!inside(level, x, y))
                continue;
            int p = cell(level, x, y);
            if (!open(terrain, p, &c->living_type) || occupied[p])
                continue;
            // Offspring retain the logical class; new runtime slots start at
            // their semantic defaults, just like the native status field.
            const auto& child_class = c->class_info();
            auto child =
                create(h, &child_class == &Creature::static_class_info() ? nullptr : &child_class);
            child->set_type(c->living_type.index());
            require(game.next_id < std::numeric_limits<int>::max(), "creature ID exhausted");
            child->id = game.next_id++;
            child->x = x;
            child->y = y;
            child->energy = c->energy / 2;
            c->energy -= child->energy;
            child->thrift = c->thrift;
            if (auto ecological = dynamic_cast<EcologicalCreature*>(c.get())) {
                auto& offspring = dynamic_cast<EcologicalCreature&>(*child);
                offspring.color = ecological->color;
                offspring.preferred_color = ecological->preferred_color;
                offspring.waypoint = ecological->waypoint;
                offspring.senses = ecological->senses;
                // An individual relationship is not a heritable trait.
            }
            if (auto evolving = dynamic_cast<EvolvingTrailCreature*>(c.get())) {
                auto& offspring = dynamic_cast<EvolvingTrailCreature&>(*child);
                offspring.trail_response = evolving->trail_response;
                offspring.emission = evolving->emission;
                if (random(game.rng, 100) < level.mutation_rate) {
                    if (h || random(game.rng, 2))
                        offspring.trail_response =
                            mutate_trail_trait(offspring.trail_response, -3, 3, game.rng);
                    else
                        offspring.emission = mutate_trail_trait(offspring.emission, 0, 3, game.rng);
                }
            }
            if (auto genetic = dynamic_cast<GeneticCreature*>(c.get())) {
                auto& offspring = dynamic_cast<GeneticCreature&>(*child);
                auto& inherited = offspring.genome;
                inherited = genetic->genome;
                if (random(game.rng, 100) < level.mutation_rate) {
                    auto& alleles = inherited.loci.at("thrift");
                    auto& allele = alleles[random(game.rng, 2)];
                    // Force a different valid allele when mutation occurs.
                    allele = ((allele + 2 + random(game.rng, 2)) % 3) - 1;
                }
                offspring.express_genome();
            } else if (random(game.rng, 100) < level.mutation_rate)
                child->thrift = random(game.rng, 3) - 1;
            game.creatures.push_back(child);
            occupied[p] = child.get();
            ++live;
            if (h)
                ++hunters;
            break;
        }
    }
    if (reproductive)
        reproduce(*reproductive, level, terrain, occupied, initial, live);
    // Clear dead targets even when a temporary external shared owner exists.
    for (auto& c : game.creatures) {
        if (auto target = c->creature_target.lock(); target && target->energy <= 0)
            c->creature_target.reset();
        if (auto ecological = dynamic_cast<EcologicalCreature*>(c.get());
            ecological && ecological->companion &&
            (c->energy <= 0 || ecological->companion->energy <= 0))
            ecological->companion = nullptr;
        if (auto cooperative = dynamic_cast<CooperativeCreature*>(c.get())) {
            std::erase_if(cooperative->allies, [](const auto& entry) {
                auto ally = entry.second.lock();
                return !ally || ally->energy <= 0;
            });
        }
    }
    if (reproductive)
        for (auto& c : game.creatures)
            if (auto individual = dynamic_cast<ReproductiveCreature*>(c.get()))
                for (auto& parent : individual->parents)
                    if (auto p = parent.lock(); p && p->energy <= 0)
                        parent.reset();
    std::erase_if(game.creatures, [](const auto& c) { return c->energy <= 0; });
    // Tracking is a world-membership relation, not merely a weak lifetime
    // relation: an editor or script may still own a dead creature.
    if (auto tracked = game.tracked.lock(); !tracked || tracked->energy <= 0) {
        game.tracked.reset();
        if (!game.creatures.empty())
            game.tracked = game.creatures.front();
    }
    if (trails)
        record_trails(*trails, level);
    if (reproductive)
        record_mating_fields(*reproductive, level);
    ++game.generation;
}
void advance(Game& game, int count) {
    validate(game);
    require(count >= 0 && count <= max_generation - game.generation, "invalid generation count");
    auto& level = *game.level;
    for (int i = 0; i < count; ++i) {
        step(game, level, grid(level));
        std::erase_if(level.terrain, [&](const auto& t) {
            auto wall = dynamic_cast<Wall*>(t.get());
            if (wall && !wall->solid()) {
                if (game.landmark == t)
                    game.landmark.reset();
                return true;
            }
            return false;
        });
    }
    validate(game);
}
// Controlled, playable example: two resting grazers form a mutual aid network.
std::shared_ptr<Game> cooperative_demo() {
    auto game = memory::make_shared<Game>();
    game->level = memory::make_shared<Level>(8, 8);
    game->level->title = "Cooperative colony";
    game->level->grazer_start = 2;
    game->level->hunter_start = 0;
    game->level->hunter_limit = 0;
    game->level->ambient_food = 1;
    game->baseline = *game->level;
    auto donor = memory::make_shared<CooperativeCreature>();
    auto recipient = memory::make_shared<CooperativeCreature>();
    for (auto& member : {donor, recipient}) {
        member->set_type(living_types().find_canonical_id("grazer"));
        member->id = game->next_id++;
        member->x = member->id + 1;
        member->y = 3;
        member->status &= ~(1u << enabled_bit);
        game->creatures.push_back(member);
    }
    donor->energy = 25;
    recipient->energy = 5;
    donor->allies.emplace(recipient->id, recipient);
    recipient->allies.emplace(donor->id, donor);
    game->tracked = donor;
    validate(*game);
    return game;
}
void test_cooperative_colony() {
    const auto grazer_id = living_types().find_canonical_id("grazer");
    const auto retained = living_types().count(grazer_id);
    {
        auto game = cooperative_demo();
        auto donor = std::dynamic_pointer_cast<CooperativeCreature>(game->creatures.at(0));
        auto recipient = std::dynamic_pointer_cast<CooperativeCreature>(game->creatures.at(1));
        require(donor && recipient, "cooperative class lost");
        {
            editor::Session edit;
            edit.select(*donor);
            edit.erase_map_entry("allies", recipient->id);
            require(donor->allies.empty() && edit.undo() &&
                        donor->allies.at(recipient->id).lock() == recipient,
                    "ally editor undo lost identity");
            edit.edit("reserve", 15);
            require(donor->reserve == 15 && edit.undo() && donor->reserve == 12,
                    "cooperative policy editor undo failed");
        }
        auto reject = [&] {
            bool rejected = false;
            try {
                validate(*game);
            } catch (const std::exception&) {
                rejected = true;
            }
            require(rejected, "invalid alliance accepted");
        };
        donor->allies.emplace(donor->id, donor);
        reject();
        donor->allies.erase(donor->id);
        donor->allies.emplace(99, recipient);
        reject();
        donor->allies.erase(99);
        auto external = memory::make_shared<CooperativeCreature>();
        external->id = 99;
        donor->allies.emplace(external->id, external);
        reject();
        donor->allies.erase(external->id);
        for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
            std::istringstream in(encode(*game, *f, false));
            auto resumed = decode<Game>(in, *f, false);
            validate(*resumed);
            auto a = std::dynamic_pointer_cast<CooperativeCreature>(resumed->creatures.at(0));
            auto b = std::dynamic_pointer_cast<CooperativeCreature>(resumed->creatures.at(1));
            require(a && b && a->allies.at(b->id).lock() == b && b->allies.at(a->id).lock() == a,
                    "alliance graph identity lost");
            advance(*resumed, 1);
            require(a->energy == 21 && b->energy == 9, "mutual aid transfer failed");
            advance(*resumed, 4);
            auto direct = cooperative_demo();
            advance(*direct, 5);
            require(encode(*resumed, format<Binary>(), false, true) ==
                        encode(*direct, format<Binary>(), false, true),
                    "cooperative replay diverged");
        }
        donor->energy = 70;
        advance(*game, 1);
        require(game->creatures.size() == 3, "cooperative creature did not reproduce");
        auto child = std::dynamic_pointer_cast<CooperativeCreature>(game->creatures.back());
        require(child && child->allies.empty() && child->reserve == 12,
                "cooperative offspring lost class or inherited live alliances");
        donor->reserve = 100; // withhold aid to exercise actual death
        recipient->energy = 1;
        recipient->thrift = -1;
        advance(*game, 1);
        require(donor->allies.empty() && recipient.use_count() == 1,
                "dead ally survived in the social graph");
    }
    require(living_types().count(grazer_id) == retained, "cooperative graph leaked resources");
    // Dense networks are intentionally bounded. Inline Text expands the first
    // encounter of each object and can become very deeply indented. The table
    // codecs exercise all 140 members; Text exercises a smaller dense world.
    for (const int population : {48, max_population}) {
        auto game = memory::make_shared<Game>();
        game->level = memory::make_shared<Level>(16, 16);
        game->level->title = "Dense cooperative colony";
        game->level->grazer_start = population;
        game->level->hunter_start = 0;
        game->level->hunter_limit = 0;
        game->level->ambient_food = 1;
        game->baseline = *game->level;
        for (int i = 0; i < population; ++i) {
            auto member = memory::make_shared<CooperativeCreature>();
            member->set_type(grazer_id);
            member->id = game->next_id++;
            member->x = i % game->level->width;
            member->y = i / game->level->width;
            member->energy = (i % 2 == 0) ? 20 : 5;
            member->status &= ~(1u << enabled_bit);
            game->creatures.push_back(member);
        }
        for (const auto& member : game->creatures) {
            auto& cooperative = dynamic_cast<CooperativeCreature&>(*member);
            for (const auto& ally : game->creatures)
                if (ally != member)
                    cooperative.allies.emplace(ally->id, ally);
        }
        game->tracked = game->creatures.front();
        validate(*game);
        auto rejected_text = [&](const Context& limits, std::string_view message) {
            std::ostringstream output;
            bool rejected = false;
            try {
                write_graph(output, *game, format<Text>(), limits);
            } catch (const serialization::Error& error) {
                rejected = std::string_view(error.what()).find(message) != std::string_view::npos;
            }
            require(rejected && output.str().empty(),
                    "bounded Text graph did not reject atomically");
        };
        std::vector<const Format*> codecs{&format<Binary>(), &format<Wire>()};
        if (population == max_population) {
            // Even with a sufficient depth allowance, the actual application
            // byte budget is insufficient for this highly indented Text graph.
            rejected_text(context(), "write failed");
        } else {
            auto shallow = context();
            shallow.max_depth = Context{}.max_depth;
            rejected_text(shallow, "depth limit");
            codecs.insert(codecs.begin(), &format<Text>());
        }
        std::vector<std::string> initial;
        for (auto f : codecs) {
            initial.push_back(encode(*game, *f, false));
            std::cout << f->id << " dense save (" << population
                      << " creatures): " << initial.back().size() << " bytes\n";
        }
        advance(*game, 2);
        const auto expected = encode(*game, format<Binary>(), false, true);
        for (std::size_t i = 0; i < codecs.size(); ++i) {
            std::istringstream input(initial[i]);
            auto restored = decode<Game>(input, *codecs[i], false);
            validate(*restored);
            require(restored->creatures.size() == static_cast<std::size_t>(population),
                    "dense colony population lost");
            for (const auto& member : restored->creatures) {
                const auto& cooperative = dynamic_cast<const CooperativeCreature&>(*member);
                require(cooperative.allies.size() == static_cast<std::size_t>(population - 1),
                        "dense colony edges lost");
                for (const auto& [id, reference] : cooperative.allies)
                    require(reference.lock() == restored->creatures.at(id - 1),
                            "dense colony edge has wrong identity");
            }
            advance(*restored, 2);
            require(encode(*restored, format<Binary>(), false, true) == expected,
                    "dense colony replay diverged");
            std::weak_ptr<Creature> observer = restored->creatures.front();
            restored.reset();
            require(observer.expired(), "dense weak graph retained a world member");
            require(living_types().count(grazer_id) == retained + population,
                    "dense colony reconstruction leaked resources");
        }
    }
    require(living_types().count(grazer_id) == retained, "dense colony leaked resources");
    std::cout << "ALife cooperative colony PASS (" << max_population << " creatures, "
              << max_population * (max_population - 1) << " weak edges)\n";
}
std::shared_ptr<Game> genome_demo() {
    auto game = memory::make_shared<Game>();
    game->level = memory::make_shared<Level>(8, 8);
    game->level->title = "Genome experiment";
    game->level->grazer_start = 1;
    game->level->hunter_start = 0;
    game->level->hunter_limit = 0;
    game->level->ambient_food = 1;
    game->landmark = place<Spring>(*game->level, 1, 1);
    place<Food>(*game->level, 6, 6);
    game->baseline = *clone_level(*game->level);
    auto founder = memory::make_shared<GeneticCreature>();
    founder->set_type(living_types().find_canonical_id("grazer"));
    founder->genome.preferences["affinity"].emplace_back(living_types().find_canonical_id("scout"));
    founder->id = game->next_id++;
    founder->x = founder->y = 3;
    founder->energy = 70;
    founder->status &= ~(1u << enabled_bit);
    game->creatures.push_back(founder);
    game->tracked = founder;
    validate(*game);
    return game;
}
#ifdef LO6RS_ALIFE_JS
std::shared_ptr<Game> species_demo(std::string_view name) {
    require(script_species_host, "species-demo requires --species SCRIPT");
    auto game = genome_demo();
    const auto& cls = script_species_host->find(name);
    auto founder = std::dynamic_pointer_cast<GeneticCreature>(create(false, &cls));
    require(bool(founder), "invalid genetic species factory");
    // Copy only the inherited native portion, keeping the authoritative runtime slots.
    static_cast<GeneticCreature&>(*founder) =
        dynamic_cast<const GeneticCreature&>(*game->creatures.front());
    founder->status |= 1u << enabled_bit;
    game->creatures.front() = founder;
    game->tracked = founder;
    validate(*game);
    return game;
}
void test_script_species() {
    require(script_species_host, "species-self-test requires --species SCRIPT");
    const auto& cls = script_species_host->find("AlertScout");
    const auto& parent = script_species_host->find("RoamingGrazer");
    require(cls.parent() == &parent && parent.parent() == &GeneticCreature::static_class_info(),
            "script class hierarchy lost");
    require(&cls.property("threshold") == &parent.property("threshold") &&
                std::any_cast<std::string>(cls.metadata("behavior_family").value) == "scout" &&
                std::any_cast<std::string>(parent.property("threshold").metadata("units").value) ==
                    "energy",
            "script property identity or metadata lost");
    auto native_parent = create(false, &parent);
    auto game = species_demo("AlertScout");
    auto founder = std::dynamic_pointer_cast<GeneticCreature>(game->creatures.front());
    // Evaluate the smart-pointer access outside the polymorphic typeid operands.
    const auto* founder_ptr = founder.get();
    const auto* native_parent_ptr = native_parent.get();
    require(&founder->class_info() == &cls && founder->permits_movement() &&
                typeid(*founder_ptr) == typeid(*native_parent_ptr),
            "script founder dispatch failed");
    require(cls.property("threshold").get<int>(*founder) == 25 &&
                cls.property("traits").get<Alleles>(*founder) == Alleles{0, 0} &&
                cls.property("alert").get<bool>(*founder),
            "script defaults lost");
    editor::Session editor;
    editor.select(*founder);
    editor.edit("threshold", 70);
    editor.edit("traits", Alleles{1, -1});
    require(!founder->permits_movement(), "script did not read reflected array");
    require(editor.undo() && founder->permits_movement(), "script array undo failed");
    require(editor.redo() && !founder->permits_movement(), "script array redo failed");
    bool rejected = false;
    try {
        editor.edit("traits", Alleles{2, 0});
    } catch (const std::exception&) {
        rejected = true;
    }
    require(rejected && cls.property("traits").get<Alleles>(*founder) == Alleles{1, -1},
            "invalid script array edit changed value");
    editor.edit("alert", false);
    founder->energy = 100;
    require(!founder->permits_movement(), "script override did not read child property");
    const auto initial = encode(*game, format<Binary>(), false, true);
    for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
        std::istringstream input(encode(*game, *f, false));
        auto restored = decode<Game>(input, *f, false);
        auto original = std::dynamic_pointer_cast<GeneticCreature>(restored->creatures.front());
        require(original && &original->class_info() == &cls && !original->permits_movement() &&
                    encode(*restored, format<Binary>(), false, true) == initial,
                "script species round trip failed");
        alife::advance(*restored, 1);
        require(restored->creatures.size() >= 2, "script species failed to reproduce");
        auto offspring = std::dynamic_pointer_cast<GeneticCreature>(restored->creatures.back());
        require(offspring && &offspring->class_info() == &cls &&
                    cls.property("threshold").get<int>(*offspring) == 25 &&
                    cls.property("traits").get<Alleles>(*offspring) == Alleles{0, 0} &&
                    cls.property("alert").get<bool>(*offspring) &&
                    offspring->genome.preferences.contains("affinity"),
                "script offspring lost class or defaults");
        std::istringstream next(encode(*restored, *f, false));
        auto resumed = decode<Game>(next, *f, false);
        alife::advance(*restored, 12);
        alife::advance(*resumed, 12);
        require(encode(*restored, format<Binary>(), false, true) ==
                    encode(*resumed, format<Binary>(), false, true),
                "script species replay diverged");
    }
    std::cout << "ALife script-defined species: PASS\n";
}
#endif
// Independent branches exercise nested reflected values, retention and history.
void test_genome_branches() {
    const auto grazer = living_types().find_canonical_id("grazer");
    const auto scout = living_types().find_canonical_id("scout");
    const auto grazer_count = living_types().count(grazer);
    const auto scout_count = living_types().count(scout);
    {
        auto game = genome_demo();
        auto parent = std::dynamic_pointer_cast<GeneticCreature>(game->creatures.front());
        require(parent && parent->genome.loci.at("thrift") == Alleles{0, 0},
                "missing founder genome");
        {
            const auto retained = living_types().count(scout);
            const auto old_retained = living_types().count(grazer);
            Genome destination;
            destination.preferences["old"].emplace_back(grazer);
            destination = parent->genome;
            require(destination.loci == parent->genome.loci &&
                        !destination.preferences.contains("old") &&
                        destination.preferences.at("affinity").front().index() == scout &&
                        living_types().count(scout) == retained + 1 &&
                        living_types().count(grazer) == old_retained,
                    "genome copy assignment failed to replace retained resources");
            const auto& same = destination;
            destination = same;
            require(living_types().count(scout) == retained + 1,
                    "genome self-assignment leaked retention");
        }
        const auto initial = encode(*game, format<Binary>(), false, true);
        for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
            std::istringstream in(encode(*game, *f, false));
            auto branch = decode<Game>(in, *f, false);
            auto founder = std::dynamic_pointer_cast<GeneticCreature>(branch->creatures.front());
            require(founder && founder.get() != parent.get(), "branch lost native class");
            require(founder->genome.loci == parent->genome.loci &&
                        founder->genome.preferences.at("affinity").front().index() == scout,
                    "nested genome values lost");
            {
                editor::Session edit;
                edit.select(*founder);
                edit.follow("genome");
                edit.set_map_entry("loci", std::string("thrift"), Alleles{1, 1});
                require(founder->genome.loci.at("thrift") == Alleles{1, 1}, "nested editor failed");
                bool rejected = false;
                try {
                    edit.set_map_entry("loci", std::string("thrift"), Alleles{2, 1});
                } catch (const std::exception&) {
                    rejected = true;
                }
                require(rejected && founder->genome.loci.at("thrift") == Alleles{1, 1},
                        "invalid allele changed genome");
                require(edit.undo() && founder->genome.loci == parent->genome.loci,
                        "nested genome undo failed");
                edit.erase_map_entry("preferences", std::string("affinity"));
                require(founder->genome.preferences.empty() && edit.undo() &&
                            founder->genome.preferences.at("affinity").front().index() == scout,
                        "nested resource map undo failed");
            }
            branch->level->mutation_rate = 0;
            advance(*branch, 1);
            require(branch->creatures.size() == 2, "genetic founder failed to reproduce");
            auto child = std::dynamic_pointer_cast<GeneticCreature>(branch->creatures.back());
            require(child && child->genome.loci == founder->genome.loci &&
                        child->genome.preferences.at("affinity").front().index() == scout,
                    "offspring lost inherited genome");
            child->genome.loci.at("thrift")[0] = 1;
            require(founder->genome.loci.at("thrift") == Alleles{0, 0},
                    "child aliases parent genome");
            require(encode(*game, format<Binary>(), false, true) == initial,
                    "branch mutation changed original world");
            for (auto next_format : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
                std::istringstream next(encode(*branch, *next_format, false));
                auto restored = decode<Game>(next, *next_format, false);
                auto restored_child =
                    std::dynamic_pointer_cast<GeneticCreature>(restored->creatures.back());
                require(restored_child && restored_child->genome.loci.at("thrift") == Alleles{1, 0},
                        "edited genotype failed cross-format reconstruction");
                advance(*restored, 4);
                std::istringstream control_input(encode(*branch, format<Binary>(), false));
                auto control = decode<Game>(control_input, format<Binary>(), false);
                advance(*control, 4);
                require(encode(*restored, format<Binary>(), false, true) ==
                            encode(*control, format<Binary>(), false, true),
                        "genome replay diverged");
            }
        }
    }
    require(living_types().count(grazer) == grazer_count &&
                living_types().count(scout) == scout_count,
            "genome branches leaked prototype retention");
    std::cout << "ALife genome branches PASS\n";
}
std::shared_ptr<Game> ecology_demo() {
    auto game = memory::make_shared<Game>();
    game->level = memory::make_shared<Level>(12, 12);
    auto& level = *game->level;
    level.title = "Color and habitat ecology";
    level.grazer_start = 2;
    level.hunter_start = 1;
    level.hunter_limit = 1;
    level.ambient_food = 1;
    auto zone = place<FertilityZone>(level, 1, 1);
    zone->vertices = {{1, 1}, {9, 1}, {9, 3}, {3, 3}, {3, 9}, {1, 9}};
    zone->bonus = 3;
    game->landmark = zone;
    game->baseline = *clone_level(level);
    auto add = [&](bool predatory, int x, int y, Rgba8 color) {
        auto creature = std::dynamic_pointer_cast<EcologicalCreature>(
            create(predatory, &EcologicalCreature::static_class_info()));
        creature->id = game->next_id++;
        creature->x = x;
        creature->y = y;
        creature->color = color;
        creature->energy = 20;
        game->creatures.push_back(creature);
        return creature;
    };
    auto red = add(false, 2, 2, {255, 0, 0, 255});
    auto blue = add(false, 8, 8, {0, 0, 255, 255});
    auto predator = add(true, 8, 7, {255, 255, 0, 255});
    predator->preferred_color = red->color;
    red->companion = blue.get();
    red->waypoint = Point2<int>{2, 2};
    game->tracked = red;
    validate(*game);
    return game;
}
// Exercise geometry, color, raw aliases and packed policies in actual behavior.
void test_ecology() {
    auto game = ecology_demo();
    auto& zone = dynamic_cast<FertilityZone&>(*game->level->terrain.front());
    auto& red = dynamic_cast<EcologicalCreature&>(*game->creatures[0]);
    auto& blue = dynamic_cast<EcologicalCreature&>(*game->creatures[1]);
    auto& predator = dynamic_cast<EcologicalCreature&>(*game->creatures[2]);
    const auto initial = encode(*game, format<Binary>(), false, true);
    require(zone.contains({2, 2}) && zone.contains({1, 1}) && !zone.contains({8, 8}) &&
                !zone.contains({0, 0}),
            "concave polygon or boundary classification failed");
    require(red.companion == &blue && red.waypoint == Point2<int>{2, 2},
            "missing ecological traits");
    // Two independent area records may overlap without occupying a cell twice.
    auto overlap = memory::make_shared<FertilityZone>(zone);
    overlap->bonus = 12;
    game->level->terrain.push_back(overlap);
    (void)grid(*game->level);
    require(fertility(*game->level)[cell(*game->level, 2, 2)] == 15,
            "overlapping fertility regions not added");
    game->level->terrain.pop_back();
    for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
        std::istringstream tree(encode(game->baseline, *f, true));
        auto original_level = decode<Level>(tree, *f, true);
        validate(*original_level);
        auto* original_zone = dynamic_cast<FertilityZone*>(original_level->terrain.front().get());
        require(original_zone && original_zone->vertices == zone.vertices,
                "fertility polygon lost in standalone level");
        std::istringstream in(encode(*game, *f, false));
        auto world = decode<Game>(in, *f, false);
        validate(*world);
        auto& region = dynamic_cast<FertilityZone&>(*world->level->terrain.front());
        auto& a = dynamic_cast<EcologicalCreature&>(*world->creatures[0]);
        auto& b = dynamic_cast<EcologicalCreature&>(*world->creatures[1]);
        auto& h = dynamic_cast<EcologicalCreature&>(*world->creatures[2]);
        require(a.companion == &b && a.companion != &blue && a.waypoint == red.waypoint &&
                    a.color == red.color && h.preferred_color == predator.preferred_color &&
                    h.senses == predator.senses && region.vertices == zone.vertices &&
                    region.bonus == zone.bonus,
                "ecological property round trip failed");
        require(encode(*world, format<Binary>(), false, true) == initial,
                "ecology reconstruction changed canonical state");
        {
            editor::Session edit;
            edit.select(region);
            edit.edit_path("vertices", {0, 0}, 0);
            require(region.vertices[0].x == 0 && edit.undo() && region.vertices == zone.vertices,
                    "polygon coordinate undo failed");
            bool rejected = false;
            try {
                edit.edit_path("vertices", {0, 0}, 64);
            } catch (const std::exception&) {
                rejected = true;
            }
            require(rejected && region.vertices == zone.vertices,
                    "invalid polygon coordinate accepted");
        }
        {
            editor::Session edit;
            edit.select(h);
            edit.edit_bitfield("senses", "color", false);
            choose_targets(h, *world, *world->level);
            require(h.creature_target.lock().get() == &b,
                    "nearest prey not selected without color");
            h.creature_target.reset();
            require(edit.undo(), "sense flag undo failed");
            choose_targets(h, *world, *world->level);
            require(h.creature_target.lock().get() == &a,
                    "color-sensitive predator ignored preferred prey");
            h.creature_target.reset();
            edit.edit_element("preferred_color", 0, std::uint8_t(0));
            require(h.preferred_color.r == 0 && edit.undo() &&
                        h.preferred_color == predator.preferred_color,
                    "color component undo failed");
        }
        {
            editor::Session edit;
            edit.select(a);
            edit.edit("waypoint", std::optional<Point2<int>>{Point2<int>{4, 4}});
            require(a.waypoint == Point2<int>{4, 4} && edit.undo() && a.waypoint == red.waypoint,
                    "point edit/undo failed");
            edit.edit("companion", static_cast<Creature*>(nullptr));
            require(!a.companion && edit.undo() && a.companion == &b,
                    "entity alias edit/undo failed");
            edit.edit_bitfield("senses", "waypoint", false);
            require(target_bias(a, a.x + 1, a.y) > 0, "companion did not attract creature");
            edit.edit_bitfield("senses", "companion", false);
            require(target_bias(a, a.x + 1, a.y) == 0,
                    "disabled companion still attracts creature");
            require(edit.undo() && edit.undo(), "packed steering flag undo failed");
            edit.edit_bitfield("senses", "companion", false);
            edit.edit("waypoint", std::optional<Point2<int>>{Point2<int>{a.x + 1, a.y}});
            require(target_bias(a, a.x + 1, a.y) > 0 && target_bias(a, a.x - 1, a.y) < 0,
                    "point did not steer creature");
            require(edit.undo() && edit.undo(), "waypoint steering undo failed");
        }
        const auto original = region.vertices;
        region.vertices = {{1, 1}, {2, 2}, {3, 3}};
        bool rejected = false;
        try {
            validate(*world);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "degenerate habitat accepted");
        region.vertices = original;
        a.companion = &blue;
        rejected = false;
        try {
            validate(*world);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "cross-world raw alias accepted");
        // A raw edge can cause a graph to contain an extra node, but that
        // node would be freed when the temporary ObjectGraph is detached.
        // Reject such a document while the graph still owns it.
        rejected = false;
        try {
            std::istringstream invalid(encode(*world, *f, false));
            (void)decode<Game>(invalid, *f, false);
        } catch (const std::exception& error) {
            rejected = std::string_view(error.what()).find("companion must belong") !=
                       std::string_view::npos;
        }
        require(rejected, "raw-only external creature not rejected on reconstruction");
        a.companion = &b;
        // Actual metabolism: the grazer inside the polygon receives extra food.
        for (auto& c : world->creatures)
            c->status &= ~(1u << enabled_bit);
        const int energy_a = a.energy, energy_b = b.energy;
        advance(*world, 1);
        require(a.energy - energy_a == region.bonus && b.energy == energy_b,
                "polygon did not affect actual food supply");
        // Death invalidates a borrowed alias before the owner leaves the population.
        auto retained = world->creatures[1];
        retained->energy = 1;
        retained->age = retained->living_type->lifespan - 1;
        // Controlled step: age is deliberately accelerated for this test.
        step(*world, *world->level, grid(*world->level));
        require(!a.companion && retained->energy == 0 &&
                    std::find(world->creatures.begin(), world->creatures.end(), retained) ==
                        world->creatures.end(),
                "dead companion alias was not cleared");
        validate(*world);
        std::istringstream seed_input(encode(*game, *f, false));
        auto breeding = decode<Game>(seed_input, *f, false);
        auto& parent = dynamic_cast<EcologicalCreature&>(*breeding->creatures.front());
        parent.energy = 40;
        for (auto& c : breeding->creatures)
            c->status &= ~(1u << enabled_bit);
        advance(*breeding, 1);
        require(breeding->creatures.size() == 4, "ecological creature did not reproduce");
        auto& child = dynamic_cast<EcologicalCreature&>(*breeding->creatures.back());
        require(child.color == parent.color && child.preferred_color == parent.preferred_color &&
                    child.waypoint == parent.waypoint && child.senses == parent.senses &&
                    !child.companion,
                "offspring lost ecological traits or inherited a live alias");
        std::istringstream next(encode(*breeding, *f, false));
        auto resumed = decode<Game>(next, *f, false);
        advance(*breeding, 20);
        advance(*resumed, 20);
        require(encode(*breeding, format<Binary>(), false, true) ==
                    encode(*resumed, format<Binary>(), false, true),
                "ecological replay diverged");
    }
    require(encode(*game, format<Binary>(), false, true) == initial,
            "ecology branch mutated original");
    std::cout << "ALife ecology properties PASS\n";
}

void initialize_trail_image(TrailGame& game) {
    auto& image = game.trails;
    image.width = static_cast<unsigned>(game.level->width);
    image.height = static_cast<unsigned>(game.level->height);
    image.format = PixelFormat::indexed8;
    image.pixels.bytes.resize(image.width * image.height);
    for (int i = 0; i < 256; ++i) {
        image.palette.bytes.push_back(0);
        image.palette.bytes.push_back(static_cast<std::uint8_t>(i));
        image.palette.bytes.push_back(0);
        image.palette.bytes.push_back(255);
    }
}
std::shared_ptr<TrailGame> trail_demo() {
    auto base = ecology_demo();
    auto game = memory::make_shared<TrailGame>();
    // Transfer the existing independent baseline and world, retaining all aliases.
    static_cast<Game&>(*game) = *base;
    initialize_trail_image(*game);
    validate(*game);
    return game;
}
enum class TrailHabitat { abundant, lean };
std::shared_ptr<TrailGame> evolving_trail_demo(std::uint32_t seed = 1,
                                               TrailHabitat habitat = TrailHabitat::abundant) {
    auto game = memory::make_shared<TrailGame>();
    game->level = memory::make_shared<Level>(24, 18);
    auto& level = *game->level;
    level.title = "Evolving scent ecology";
    level.grazer_start = 30;
    level.hunter_start = 5;
    level.hunter_limit = 10;
    level.ambient_food = 1;
    level.mutation_rate = 25;
    level.seed = seed;
    game->rng = seed;
    game->sensitivity = 0.25;
    // Existing food cells provide shelter; fertile areas outside are exposed.
    for (int y : {3, 9, 15})
        for (int x : {3, 9, 15, 21}) {
            auto food = place<Food>(level, x, y);
            food->nutrition = 4;
        }
    for (int x : {1, 13}) {
        auto area = place<FertilityZone>(level, x, 1);
        area->vertices = {{x, 1}, {x + 9, 1}, {x + 9, 16}, {x, 16}};
        area->bonus = habitat == TrailHabitat::lean ? 1 : 2;
    }
    game->landmark = level.terrain.front();
    game->baseline = *clone_level(level);
    std::vector<int> free;
    for (int i = 0; i < level.width * level.height; ++i)
        free.push_back(i);
    for (int i = 0; i < level.grazer_start + level.hunter_start; ++i) {
        const bool h = i >= level.grazer_start;
        auto c = std::dynamic_pointer_cast<EvolvingTrailCreature>(
            create(h, &EvolvingTrailCreature::static_class_info()));
        const auto n = random(game->rng, static_cast<int>(free.size()));
        const int p = free[n];
        free[n] = free.back();
        free.pop_back();
        c->id = game->next_id++;
        c->x = p % level.width;
        c->y = p / level.width;
        c->energy = 24;
        c->trail_response = random(game->rng, 7) - 3;
        c->emission = h ? 0 : random(game->rng, 4);
        c->color = h ? Rgba8{255, 255, 0, 255} : Rgba8{0, 255, 0, 255};
        c->senses = 0;
        game->creatures.push_back(c);
    }
    game->tracked = game->creatures.front();
    initialize_trail_image(*game);
    validate(*game);
    return game;
}
// The earlier scent ecology remains unchanged. Predators reproduce asexually.
template <typename World = ReproductiveGame>
std::shared_ptr<World> reproductive_demo(std::uint32_t seed = 1,
                                         ReproductionMode mode = ReproductionMode::facultative,
                                         int transition_rate = 10) {
    auto base = evolving_trail_demo(seed);
    auto game = memory::make_shared<World>();
    static_cast<TrailGame&>(*game) = *base;
    game->level->title = "Reproductive ecology";
    game->baseline.title = game->level->title;
    game->transition_per_million = transition_rate;
    game->mating_fields = {game->trails, game->trails};
    for (auto& c : game->creatures) {
        if (hunter(*c))
            continue;
        auto individual = std::dynamic_pointer_cast<ReproductiveCreature>(
            create(false, &ReproductiveCreature::static_class_info()));
        static_cast<EvolvingTrailCreature&>(*individual) =
            dynamic_cast<const EvolvingTrailCreature&>(*c);
        individual->reproduction_mode = mode;
        individual->mating_type = individual->id % 2 ? MatingType::a : MatingType::b;
        for (auto& allele : individual->mating_response)
            allele = random(game->rng, 4);
        for (auto& allele : individual->mating_emission)
            allele = random(game->rng, 4);
        c = std::move(individual);
    }
    game->tracked = game->creatures.front();
    validate(*game);
    return game;
}
void test_reproduction() {
    auto pair = [](ReproductionMode mode) {
        auto g = reproductive_demo(1, mode, 0);
        g->creatures.resize(2);
        g->generation = 4;
        g->level->mutation_rate = 0;
        g->level->hunter_limit = 0;
        for (std::size_t i = 0; i < 2; ++i) {
            auto& c = dynamic_cast<ReproductiveCreature&>(*g->creatures[i]);
            c.x = 3 + static_cast<int>(i);
            c.y = 3;
            c.energy = 80;
            c.age = 4;
            c.status &= static_cast<std::uint16_t>(~(1u << enabled_bit));
            c.mating_emission = c.mating_response = i ? MatingAlleles{3, 3} : MatingAlleles{0, 0};
        }
        return g;
    };
    {
        // Reproduction by itself transfers energy; movement/feeding does not
        // obscure conservation. The same pair cannot breed twice in a turn.
        auto g = pair(ReproductionMode::sexual);
        const auto terrain = grid(*g->level);
        std::vector<Creature*> occupied(terrain.size());
        for (const auto& member : g->creatures)
            occupied[cell(*g->level, member->x, member->y)] = member.get();
        std::size_t live = g->creatures.size();
        reproduce(*g, *g->level, terrain, occupied, 2, live);
        require(live == 3 && g->creatures[0]->energy == 60 && g->creatures[1]->energy == 60 &&
                    g->creatures[2]->energy == 40,
                "sexual reproduction failed to conserve parental energy");
        reproduce(*g, *g->level, terrain, occupied, 2, live);
        require(live == 3, "parents reproduced again during cooldown");
    }
    auto world = pair(ReproductionMode::sexual);
    auto a = world->creatures[0], b = world->creatures[1];
    const auto p = cell(*world->level, a->x, a->y), q = cell(*world->level, b->x, b->y);
    auto& first = dynamic_cast<ReproductiveCreature&>(*a);
    first.mating_response = {2, 2};
    world->mating_fields[1].pixels.bytes[q] = 80;
    require(mating_bias(*world, *a, p, q) == 20 && mating_bias(*world, *b, q, p) == 0,
            "wrong mating channel response");
    first.mating_response = {0, 0};
    record_mating_fields(*world, *world->level);
    require(world->mating_fields[0].pixels.bytes[p] == 0 &&
                world->mating_fields[1].pixels.bytes[q] == 176,
            "mating signal not deposited");
    alife::advance(*world, 1);
    require(world->creatures.size() == 3 && world->sexual_births == 1 && world->clonal_births == 0,
            "compatible mature pair did not reproduce exactly once");
    auto child = std::dynamic_pointer_cast<ReproductiveCreature>(world->creatures.back());
    require(child && child->mating_emission == MatingAlleles{0, 3} &&
                child->mating_response == MatingAlleles{0, 3} &&
                child->parent_ids == std::array<int, 2>{a->id, b->id} &&
                child->parents[0].lock() == a && child->parents[1].lock() == b,
            "recombination or parent identity lost");
    require(first.cooldown == 4 && dynamic_cast<ReproductiveCreature&>(*b).cooldown == 4 &&
                child->age == 0,
            "cooldown or newborn phase invalid");
    const auto canonical = encode(*world, format<Binary>(), false, true);
    {
        // Exercise both the unchanged default and a differently framed document
        // against embedded genomes, named resources, raster arrays and weak aliases.
        auto config = BinaryConfiguration::dictionary();
        config.revision = 2;
        config.collection_component = marked_collection('[', '+', ']');
        config.field_component = escaped_terminator_field(';', '\\');
        const CompiledBinaryFormat alternative(config);
        for (const auto* profile : {&default_binary_format(), &alternative}) {
            const auto& composed = *profile;
            std::ostringstream bytes;
            composed.write_graph(bytes, *world, context(true));
            std::istringstream input(bytes.str());
            auto graph = composed.read_graph(input, context(true));
            auto restored = std::dynamic_pointer_cast<ReproductiveGame>(graph.shared_root());
            require(restored && input.rdbuf()->sgetc() == EOF, "configured binary root mismatch");
            validate(*restored);
            validate_companions(*restored);
            require(encode(*restored, format<Binary>(), false, true) == canonical,
                    "configured binary reproductive checkpoint changed");
            const auto& offspring =
                dynamic_cast<const ReproductiveCreature&>(*restored->creatures.back());
            require(offspring.parents[0].lock() == restored->creatures[0] &&
                        offspring.parents[1].lock() == restored->creatures[1],
                    "configured binary parent alias lost");
            std::istringstream control_input(canonical);
            auto control_graph = read_graph_strict(control_input, format<Binary>(), context(true));
            auto control = std::dynamic_pointer_cast<ReproductiveGame>(control_graph.shared_root());
            require(control != nullptr, "configured binary replay control root mismatch");
            alife::advance(*restored, 40);
            alife::advance(*control, 40);
            require(encode(*restored, format<Binary>(), false, true) ==
                        encode(*control, format<Binary>(), false, true),
                    "configured binary replay diverged");
            std::ostringstream level_bytes;
            composed.write_tree(level_bytes, *world->level, context());
            std::istringstream level_input(level_bytes.str());
            auto restored_level = std::dynamic_pointer_cast<Level>(
                composed.read_tree(level_input, context(), Level::static_class_info()));
            require(restored_level && encode(*restored_level, format<Text>(), true) ==
                                          encode(*world->level, format<Text>(), true),
                    "configured binary level changed");
            std::cout << "Configured binary reproductive checkpoint (revision "
                      << composed.configuration().revision << "): " << bytes.str().size()
                      << " bytes; positional: " << canonical.size() << " bytes\n";
        }
    }
    for (const auto* profile :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::ostringstream bytes;
        profile->write_graph(bytes, *world, context(true));
        std::istringstream input(bytes.str());
        auto graph = profile->read_graph_strict(input, context(true));
        auto restored = std::dynamic_pointer_cast<ReproductiveGame>(graph.shared_root());
        require(restored && encode(*restored, format<Binary>(), false, true) == canonical,
                "default stream profile reproductive checkpoint changed");
        validate(*restored);
        validate_companions(*restored);
        const auto& offspring =
            dynamic_cast<const ReproductiveCreature&>(*restored->creatures.back());
        require(offspring.parents[0].lock() == restored->creatures[0] &&
                    offspring.parents[1].lock() == restored->creatures[1],
                "default stream profile parent alias lost");
    }
    for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
        std::istringstream in(encode(*world, *f, false));
        auto restored = decode<ReproductiveGame>(in, *f, false);
        validate(*restored);
        auto& offspring = dynamic_cast<ReproductiveCreature&>(*restored->creatures.back());
        require(offspring.parents[0].lock() == restored->creatures[0] &&
                    offspring.parents[1].lock() == restored->creatures[1],
                "parent aliases did not reconstruct");
        editor::Session edit;
        edit.select(offspring);
        edit.edit_path("mating_emission", {0}, 2);
        require(offspring.mating_emission[0] == 2 && edit.undo() &&
                    offspring.mating_emission == MatingAlleles{0, 3},
                "allele edit/undo failed");
        bool rejected = false;
        try {
            edit.edit_path("mating_emission", {0}, 4);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "invalid allele accepted");
        edit.select(*restored);
        auto image = restored->mating_fields[0];
        image.pixels.bytes[0] = 255;
        edit.edit_path("mating_fields", {0}, image);
        require(restored->mating_fields[0] == image && edit.undo(),
                "mating image edit/undo failed");
        require(encode(*restored, format<Binary>(), false, true) == canonical,
                "reproductive checkpoint changed");
    }
    {
        // Reject foreign parents while the ObjectGraph still owns even nodes
        // not belonging to the world. Do not turn an invalid alias into null.
        auto external = create(false, &ReproductiveCreature::static_class_info());
        external->id = a->id;
        child->parents[0] = external;
        for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
            bool rejected = false;
            try {
                std::istringstream in(encode(*world, *f, false));
                (void)decode<ReproductiveGame>(in, *f, false);
            } catch (const std::exception&) {
                rejected = true;
            }
            require(rejected, "foreign parent alias survived persistence");
        }
        child->parents[0] = a;
        world->mating_fields[0].width += 1;
        bool rejected = false;
        try {
            validate(*world);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "invalid mating raster dimensions accepted");
        world->mating_fields[0].width -= 1;
        validate(*world);
    }
    // An externally retained dead parent must cease to be a living reference.
    a->age = a->living_type->lifespan - 1;
    world->generation = a->age;
    alife::advance(*world, 1);
    require(a->energy == 0 && child->parents[0].expired() && child->parent_ids[0] == a->id,
            "dead parent alias was retained or historical ID lost");
    {
        auto g = pair(ReproductionMode::sexual);
        auto& x = dynamic_cast<ReproductiveCreature&>(*g->creatures[0]);
        auto& y = dynamic_cast<ReproductiveCreature&>(*g->creatures[1]);
        y.mating_type = x.mating_type;
        alife::advance(*g, 1);
        require(g->creatures.size() == 2, "same-type sexual pair reproduced");
        g->creatures.resize(1);
        alife::advance(*g, 1);
        require(g->creatures.size() == 1, "isolated sexual creature reproduced");
    }
    for (auto mode : {ReproductionMode::clonal, ReproductionMode::facultative}) {
        auto g = pair(mode);
        g->creatures.resize(1);
        g->transition_per_million = 1000000; // forced boundary, not default rate
        alife::advance(*g, 1);
        auto& c = dynamic_cast<ReproductiveCreature&>(*g->creatures.back());
        require(g->creatures.size() == 2 && g->clonal_births == 1 && g->strategy_mutations == 1 &&
                    c.reproduction_mode == (mode == ReproductionMode::clonal
                                                ? ReproductionMode::facultative
                                                : ReproductionMode::sexual) &&
                    c.parent_ids[1] == 0 && c.parents[1].expired(),
                "strategy mutation or clonal fallback failed");
    }
    {
        std::set<int> sizes;
        bool scrambled = false;
        for (std::uint32_t seed = 1; seed <= 32; ++seed) {
            auto g = memory::make_shared<FounderBroodGame>();
            static_cast<ReproductiveGame&>(*g) = *pair(ReproductionMode::clonal);
            g->creatures.resize(1);
            g->transition_per_million = 1000000;
            g->rng = seed;
            auto parent = g->creatures.front();
            auto& founder = dynamic_cast<ReproductiveCreature&>(*parent);
            const auto terrain = grid(*g->level);
            std::vector<Creature*> occupied(terrain.size());
            occupied[cell(*g->level, parent->x, parent->y)] = parent.get();
            std::size_t live = 1;
            reproduce(*g, *g->level, terrain, occupied, 1, live);
            require(live >= 3 && live <= 7 && g->creatures.size() == live &&
                        g->clonal_births == static_cast<int>(live - 1) &&
                        g->strategy_mutations == 1,
                    "founder brood must contain two to six offspring");
            sizes.insert(static_cast<int>(live - 1));
            int energy = parent->energy, types = 0;
            std::set<int> cells;
            for (std::size_t i = 1; i < live; ++i) {
                const auto& child = dynamic_cast<const ReproductiveCreature&>(*g->creatures[i]);
                energy += child.energy;
                types |= child.mating_type == MatingType::a ? 1 : 2;
                scrambled |= child.mating_emission != founder.mating_emission ||
                             child.mating_response != founder.mating_response;
                require(child.reproduction_mode == ReproductionMode::sexual && child.energy > 0 &&
                            child.age == 0 && child.parents[0].lock() == parent &&
                            child.parents[1].expired() &&
                            child.parent_ids == std::array<int, 2>{parent->id, 0} &&
                            distance(parent->x, parent->y, child) <= 2 &&
                            cells.insert(cell(*g->level, child.x, child.y)).second,
                        "invalid sexual founder or placement");
            }
            require(types == 3 && energy == 80 && parent->energy == 40 && founder.cooldown == 4 &&
                        founder.reproduction_mode == ReproductionMode::clonal &&
                        g->sexual_births == 0,
                    "founder brood mating types, energy or parent strategy invalid");
            validate(*g);
            if (seed == 1) {
                const auto canonical = encode(*g, format<Binary>(), false, true);
                for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
                    std::istringstream in(encode(*g, *f, false));
                    auto restored = decode<FounderBroodGame>(in, *f, false);
                    validate(*restored);
                    require(encode(*restored, format<Binary>(), false, true) == canonical,
                            "founder brood persistence diverged");
                }
            }
        }
        require(sizes.size() == 5 && scrambled,
                "founder broods lacked expected size or allele variation");
    }
    {
        auto g = memory::make_shared<FounderBroodGame>();
        static_cast<ReproductiveGame&>(*g) = *pair(ReproductionMode::clonal);
        g->creatures.resize(1);
        g->transition_per_million = 1000000;
        auto parent = g->creatures.front();
        const auto terrain = grid(*g->level);
        // Artificially restrict placement to a single available adjacent cell.
        std::vector<Creature*> occupied(terrain.size(), parent.get());
        occupied[cell(*g->level, parent->x + 1, parent->y)] = nullptr;
        std::size_t live = 1;
        reproduce(*g, *g->level, terrain, occupied, 1, live);
        require(live == 2 && g->strategy_mutations == 0 && g->clonal_births == 1 &&
                    dynamic_cast<ReproductiveCreature&>(*g->creatures.back()).reproduction_mode ==
                        ReproductionMode::clonal,
                "space-limited founder event did not fall back to ordinary clonal birth");
    }
    auto direct = reproductive_demo(2);
    auto resumed = reproductive_demo(2);
    alife::advance(*direct, 120);
    for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
        alife::advance(*resumed, 40);
        std::istringstream in(encode(*resumed, *f, false));
        resumed = decode<ReproductiveGame>(in, *f, false);
    }
    require(encode(*direct, format<Binary>(), false, true) ==
                encode(*resumed, format<Binary>(), false, true),
            "reproductive replay diverged");
    require(direct->clonal_births > 0 && direct->sexual_births > 0,
            "facultative ecology failed to exercise both reproductive strategies");
    std::cout << "ALife reproductive ecology PASS: clonal=" << direct->clonal_births
              << " sexual=" << direct->sexual_births
              << " strategy mutations=" << direct->strategy_mutations << '\n';
}

// Mutable raster state, nested fixed arrays, nullable labels and bounded history.
void test_trails() {
    auto game = trail_demo();
    auto& field = game->trails;
    require(field.pixels.bytes.size() == 144 && field.palette.bytes.size() == 1024,
            "missing trail raster");
    const auto original = encode(*game, format<Binary>(), false, true);
    {
        auto probe = trail_demo();
        auto& level = *probe->level;
        auto& bytes = probe->trails.pixels.bytes;
        const int p = cell(level, 5, 5), q = cell(level, 6, 5);
        bytes[p] = 80;
        diffuse(*probe, level);
        require(bytes[p] == 38 && bytes[q] == 8 && bytes[cell(level, 4, 4)] == 0,
                "diffusion or decay changed");
        auto& creature = *probe->creatures.front();
        require(trail_bias(*probe, creature, q, p) == 15, "trail attraction not applied");
        probe->policy = TrailPolicy::avoid;
        require(trail_bias(*probe, creature, q, p) == -15, "trail avoidance not applied");
        probe->policy = TrailPolicy::ignore;
        require(trail_bias(*probe, creature, q, p) == 0, "ignored trail still affects movement");
        probe->kernel = {};
        bool rejected = false;
        try {
            validate(*probe);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "all-zero diffusion kernel accepted");
        probe->kernel = game->kernel;
        probe->trails.width += 1;
        rejected = false;
        try {
            validate(*probe);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "wrong raster dimensions accepted");
    }
    for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
        std::istringstream input(encode(*game, *f, false));
        auto restored = decode<TrailGame>(input, *f, false);
        validate(*restored);
        require(encode(*restored, format<Binary>(), false, true) == original,
                "trail checkpoint changed");
        {
            editor::Session edit;
            edit.select(*restored);
            edit.edit_path("kernel", {1, 1}, 8);
            require(restored->kernel[1][1] == 8 && edit.undo() && restored->kernel == game->kernel,
                    "nested diffusion kernel edit/undo");
            edit.edit("label", CString(""));
            require(restored->label.c_str() && *restored->label.c_str() == '\0' && edit.undo() &&
                        !restored->label.c_str(),
                    "null versus empty label undo");
            edit.edit("sensitivity", 0.25);
            require(restored->sensitivity == 0.25 && edit.undo() && restored->sensitivity == 0.5,
                    "floating-point edit/undo");
            edit.edit("policy", TrailPolicy::avoid);
            require(restored->policy == TrailPolicy::avoid && edit.undo() &&
                        restored->policy == TrailPolicy::follow,
                    "enum edit/undo");
            auto changed = field;
            changed.pixels.bytes[0] = 255;
            edit.edit("trails", changed);
            require(restored->trails == changed && edit.undo() && restored->trails == field,
                    "raster snapshot undo");
            changed.palette.bytes.clear();
            bool rejected = false;
            try {
                edit.edit("trails", changed);
            } catch (const std::exception&) {
                rejected = true;
            }
            require(rejected && restored->trails == field, "invalid raster edit mutated field");
        }
        require(encode(*restored, format<Binary>(), false, true) == original,
                "editor changed checkpoint");
        alife::advance(*restored, 20);
        require(restored->trails != field && restored->history.bytes.size() == 20 &&
                    restored->history.bytes.back() > 0,
                "trail simulation did not change raster");
        std::istringstream checkpoint(encode(*restored, *f, false));
        auto resumed = decode<TrailGame>(checkpoint, *f, false);
        alife::advance(*restored, 30);
        alife::advance(*resumed, 30);
        require(encode(*restored, format<Binary>(), false, true) ==
                    encode(*resumed, format<Binary>(), false, true),
                "trail replay diverged");
    }
    require(encode(*game, format<Binary>(), false, true) == original,
            "branch mutated original trail raster");
    auto long_run = trail_demo();
    alife::advance(*long_run, 300);
    require(long_run->history.bytes.size() == 256, "trail history not bounded");
    std::cout << "ALife mutable trail fields PASS\n";
}

// Verify inheritance, mutation, editing, and format-independent replay.
void test_evolving_trails() {
    auto world = evolving_trail_demo();
    auto& first = dynamic_cast<EvolvingTrailCreature&>(*world->creatures.front());
    const auto original = encode(*world, format<Binary>(), false);
    const int p = cell(*world->level, first.x, first.y);
    const int q = p == 0 ? 1 : p - 1;
    world->trails.pixels.bytes[q] = 120;
    first.trail_response = 3;
    require(trail_bias(*world, first, p, q) == 30, "inherited attraction ignored");
    first.trail_response = -3;
    require(trail_bias(*world, first, p, q) == -30, "inherited avoidance ignored");
    first.emission = 3;
    require(trail_cost(first) == 2, "strong senses and secretion have no cost");
    first.trail_response = 0;
    first.emission = 0;
    require(trail_cost(first) == 0, "neutral traits cost energy");
    {
        auto& second = dynamic_cast<EvolvingTrailCreature&>(*world->creatures[1]);
        second.emission = 3;
        const int other = cell(*world->level, second.x, second.y);
        std::fill(world->trails.pixels.bytes.begin(), world->trails.pixels.bytes.end(), 0);
        record_trails(*world, *world->level);
        require(world->trails.pixels.bytes[p] == 0 &&
                    world->trails.pixels.bytes[other] == world->deposit,
                "individual emission not reflected in image");
    }
    std::uint32_t rng = 1;
    for (int i = 0; i < 20; ++i) {
        require(mutate_trail_trait(-3, -3, 3, rng) == -2 &&
                    mutate_trail_trait(3, -3, 3, rng) == 2 &&
                    mutate_trail_trait(0, 0, 3, rng) == 1 && mutate_trail_trait(3, 0, 3, rng) == 2,
                "mutation crossed trait boundary");
    }
    for (int rate : {0, 100}) {
        auto breeding = evolving_trail_demo();
        auto parent = breeding->creatures.front();
        auto& traits = dynamic_cast<EvolvingTrailCreature&>(*parent);
        breeding->creatures = {parent};
        breeding->tracked = parent;
        parent->creature_target.reset();
        parent->energy = 90;
        parent->status &= static_cast<std::uint16_t>(~(1u << enabled_bit));
        traits.trail_response = -1;
        traits.emission = 2;
        breeding->level->mutation_rate = rate;
        alife::advance(*breeding, 1);
        require(breeding->creatures.size() == 2, "evolving parent did not reproduce");
        auto& child = dynamic_cast<EvolvingTrailCreature&>(*breeding->creatures.back());
        const int change = std::abs(child.trail_response + 1) + std::abs(child.emission - 2);
        require(change == (rate ? 1 : 0), "offspring trait inheritance or mutation failed");
        require(traits.trail_response == -1 && traits.emission == 2, "mutation changed parent");
    }
    auto direct = evolving_trail_demo();
    alife::advance(*direct, 120);
    for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
        std::istringstream input(original);
        auto restored = decode<TrailGame>(input, format<Binary>(), false);
        auto& individual = dynamic_cast<EvolvingTrailCreature&>(*restored->creatures.front());
        auto saved = individual.trail_response;
        editor::Session edit;
        edit.select(individual);
        edit.edit("trail_response", saved == 3 ? -3 : 3);
        require(edit.undo() && individual.trail_response == saved, "trait edit undo failed");
        bool rejected = false;
        try {
            edit.edit("emission", 4);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected, "invalid secretion accepted");
        alife::advance(*restored, 60);
        std::istringstream checkpoint(encode(*restored, *f, false));
        auto resumed = decode<TrailGame>(checkpoint, *f, false);
        alife::advance(*resumed, 60);
        require(encode(*resumed, format<Binary>(), false, true) ==
                    encode(*direct, format<Binary>(), false, true),
                "evolving trail replay diverged");
    }
    const auto grazers = std::count_if(direct->creatures.begin(), direct->creatures.end(),
                                       [](const auto& c) { return !hunter(*c); });
    require(grazers > 0 && direct->next_id > 36, "no surviving descendants at generation 120");
    // A lean environment allows survival but does not artificially prevent extinction.
    auto lean = evolving_trail_demo(2, TrailHabitat::lean);
    alife::advance(*lean, 600);
    require(std::any_of(lean->creatures.begin(), lean->creatures.end(),
                        [](const auto& c) { return !hunter(*c); }) &&
                std::any_of(lean->creatures.begin(), lean->creatures.end(),
                            [](const auto& c) { return hunter(*c); }),
            "lean seed 2 lost coexistence");
    auto collapse = evolving_trail_demo(1, TrailHabitat::lean);
    alife::advance(*collapse, 600);
    require(collapse->creatures.empty(), "lean seed 1 did not reproduce extinction");
    std::cout << "ALife evolving trails PASS: grazers=" << grazers
              << " hunters=" << direct->creatures.size() - grazers << '\n';
}

// Separate process: title-wide dynamic vocabulary is configured before use.
void test_learned_trails() {
    configure_dynamic_properties({{"trail-response", integer_type<int>(-2, 2)}});
    auto game = trail_demo();
    auto& founder = *game->creatures.front();
    founder.add_dynamic_property("Trail response", "trail-response", 0);
    founder.status &= static_cast<std::uint16_t>(~(1u << enabled_bit));
    founder.energy = 40; // fertile stationary founder can reproduce
    const auto original = encode(*game, format<Binary>(), false, true);
    for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
        std::istringstream input(encode(*game, *f, false));
        auto branch = decode<TrailGame>(input, *f, false);
        auto& learner = *branch->creatures.front();
        require(!learner.generic_data() &&
                    learner.dynamic_property("Trail response").value.get<int>() == 0,
                "dynamic learned trait reconstructed as unknown data");
        const int p = cell(*branch->level, learner.x, learner.y);
        const int q = p + 1;
        branch->trails.pixels.bytes[q] = 80;
        {
            editor::Session edit;
            edit.select(learner);
            edit.edit("Trail response", -2);
            require(trail_bias(*branch, learner, p, q) == -80, "learned avoidance ignored");
            edit.reset("Trail response");
            require(trail_bias(*branch, learner, p, q) == 0 && edit.undo() &&
                        trail_bias(*branch, learner, p, q) == -80,
                    "learned trait reset/undo failed");
            require(edit.undo() && trail_bias(*branch, learner, p, q) == 0,
                    "learned trait undo failed");
            bool rejected = false;
            try {
                edit.edit("Trail response", 3);
            } catch (const std::exception&) {
                rejected = true;
            }
            require(rejected && learner.dynamic_property("Trail response").value.get<int>() == 0,
                    "invalid learned response accepted");
        }
        alife::advance(*branch, 1);
        require(learner.dynamic_property("Trail response").value.get<int>() == 1,
                "fertile habitat did not teach the creature");
        require(branch->creatures.size() > game->creatures.size() &&
                    branch->creatures.back()->dynamic_properties().empty(),
                "acquired preference unexpectedly inherited");
        std::istringstream checkpoint(encode(*branch, *f, false));
        auto resumed = decode<TrailGame>(checkpoint, *f, false);
        alife::advance(*branch, 10);
        alife::advance(*resumed, 10);
        require(encode(*branch, format<Binary>(), false, true) ==
                    encode(*resumed, format<Binary>(), false, true),
                "learned behavior replay diverged");
    }
    require(encode(*game, format<Binary>(), false, true) == original,
            "learning changed founder checkpoint");
    std::cout << "ALife dynamic learned trails PASS\n";
}

std::shared_ptr<EvolutionExperiment> experiment_demo() {
    auto experiment = memory::make_shared<EvolutionExperiment>();
    auto seed = genome_demo();
    const auto checkpoint = encode(*seed, format<Binary>(), false);
    const auto& founder = dynamic_cast<const GeneticCreature&>(*seed->creatures.front());
    experiment->archive.emplace("original", founder.genome);
    for (const auto& name : {"control", "mutation", "selected"}) {
        std::istringstream input(checkpoint);
        auto world = decode<Game>(input, format<Binary>(), false);
        world->level->mutation_rate = std::string_view(name) == "mutation" ? 100 : 0;
        if (std::string_view(name) == "selected") {
            auto& genetic = dynamic_cast<GeneticCreature&>(*world->creatures.front());
            genetic.genome.loci.at("thrift") = {-1, -1};
            experiment->selected = world;
        }
        experiment->worlds.emplace(name, std::move(world));
    }
    return experiment;
}
void validate_experiment(const EvolutionExperiment& experiment) {
    std::unordered_set<const CObject*> identities;
    bool selected_found = false;
    for (const auto& [name, world] : experiment.worlds) {
        require(!name.empty() && world, "invalid experiment branch");
        validate(*world);
        require(identities.insert(world.get()).second &&
                    identities.insert(world->level.get()).second,
                "shared world state across branches");
        require(world->landmark && world->landmark == world->level->terrain.front(),
                "branch lost landmark identity");
        for (const auto& creature : world->creatures)
            require(identities.insert(creature.get()).second, "shared creature across branches");
        for (const auto& terrain : world->level->terrain)
            require(identities.insert(terrain.get()).second, "shared terrain across branches");
        for (const auto& terrain : world->baseline.terrain)
            require(identities.insert(terrain.get()).second, "shared baseline across branches");
        if (world == experiment.selected.lock())
            selected_found = true;
    }
    require(selected_found && !experiment.archive.empty(),
            "missing experiment selection or archive");
    for (const auto& [name, genome] : experiment.archive) {
        require(!name.empty() && genome.loci.contains("thrift"), "invalid archived genome");
        for (auto p : Genome::static_class_info().properties())
            p->type().validate(p->address(genome));
    }
}
void advance_experiment(EvolutionExperiment& experiment, int generations) {
    validate_experiment(experiment);
    // Validate all generation bounds before changing any branch.
    for (const auto& [name, world] : experiment.worlds)
        require(generations >= 0 && generations <= max_generation - world->generation,
                "invalid experiment generation count");
    for (auto& [name, world] : experiment.worlds)
        advance(*world, generations);
    validate_experiment(experiment);
}
void test_experiment() {
    const auto grazer = living_types().find_canonical_id("grazer");
    const auto scout = living_types().find_canonical_id("scout");
    const auto grazer_count = living_types().count(grazer);
    const auto scout_count = living_types().count(scout);
    {
        auto experiment = experiment_demo();
        validate_experiment(*experiment);
        require(living_types().count(grazer) == grazer_count + 3 &&
                    living_types().count(scout) == scout_count + 4,
                "unexpected initial retention");
        const auto expected = encode(*experiment, format<Binary>(), false, true);
        experiment->worlds.emplace("aliased", experiment->worlds.at("control"));
        bool aliased = false;
        try {
            validate_experiment(*experiment);
        } catch (const std::exception&) {
            aliased = true;
        }
        require(aliased, "experiment accepted shared branch identity");
        experiment->worlds.erase("aliased");
        bool rejected_count = false;
        try {
            advance_experiment(*experiment, -1);
        } catch (const std::exception&) {
            rejected_count = true;
        }
        require(rejected_count && encode(*experiment, format<Binary>(), false, true) == expected,
                "invalid continuation changed source");
        // Editor snapshots must retain every nested resource, even while the
        // archived entry is absent. Undo restores the exact copy, not a live alias.
        {
            editor::Session edit;
            edit.select(*experiment);
            edit.erase_map_entry("archive", std::string("original"));
            require(experiment->archive.empty(), "archive erase failed");
            require(living_types().count(scout) == scout_count + 4,
                    "archive history lost retained prototype");
            require(edit.undo() &&
                        experiment->archive.at("original").loci.at("thrift") == Alleles{0, 0},
                    "archive undo failed");
            // An embedded archive item cannot be a persistent graph identity.
            ArchiveAliasProbe probe;
            probe.experiment = experiment;
            probe.alias = &experiment->archive.at("original");
            for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
                std::ostringstream rejected;
                bool caught = false;
                auto options = context();
                auto allow = options.allow_graph_class;
                options.allow_graph_class = [allow](const CClassInfo& cls) {
                    return &cls == &ArchiveAliasProbe::static_class_info() || allow(cls);
                };
                try {
                    write_graph(rejected, probe, *f, options);
                } catch (const serialization::Error&) {
                    caught = true;
                }
                require(caught && rejected.str().empty(),
                        "embedded archive alias accepted by " + std::string(f->id));
            }
        }
        require(encode(*experiment, format<Binary>(), false, true) == expected,
                "archive edit/undo changed experiment");
        for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
            const auto bytes = encode(*experiment, *f, false);
            std::istringstream input(bytes);
            auto restored = decode<EvolutionExperiment>(input, *f, false);
            validate_experiment(*restored);
            require(restored->selected.lock() == restored->worlds.at("selected"),
                    "wrong selected world");
            require(encode(*restored, format<Binary>(), false, true) == expected,
                    "multi-world reconstruction diverged");
            advance_experiment(*restored, 1);
            auto child = [&](const char* name) -> const GeneticCreature& {
                const auto& world = *restored->worlds.at(name);
                require(world.creatures.size() == 2, "branch reproduction failed");
                return dynamic_cast<const GeneticCreature&>(*world.creatures.back());
            };
            require(child("control").genome.loci.at("thrift") == Alleles{0, 0} &&
                        child("mutation").genome.loci.at("thrift") != Alleles{0, 0} &&
                        child("selected").genome.loci.at("thrift") == Alleles{-1, -1} &&
                        child("selected").thrift == -1 && child("control").thrift == 0,
                    "branch inheritance, mutation or expression policy failed");
            auto& selected_world = *restored->worlds.at("selected");
            auto& control_world = *restored->worlds.at("control");
            require(selected_world.creatures.front()->energy + child("selected").energy + 1 ==
                        control_world.creatures.front()->energy + child("control").energy,
                    "selected genotype did not change metabolic cost");
            advance_experiment(*restored, 10);
            const auto continued = encode(*restored, format<Binary>(), false, true);
            std::istringstream control_input(encode(*experiment, format<Binary>(), false));
            auto control = decode<EvolutionExperiment>(control_input, format<Binary>(), false);
            advance_experiment(*control, 11);
            require(encode(*control, format<Binary>(), false, true) == continued,
                    "multi-world replay diverged");
            require(encode(*experiment, format<Binary>(), false, true) == expected,
                    "multi-world replay mutated source");
            std::cout << f->id << " three-world checkpoint: " << bytes.size() << " bytes\n";
            std::weak_ptr<Game> selected = restored->selected;
            restored.reset();
            require(selected.expired(), "experiment retained a destroyed world");
        }
    }
    require(living_types().count(grazer) == grazer_count &&
                living_types().count(scout) == scout_count,
            "experiment leaked resources");
    std::cout << "ALife branching experiment PASS\n";
}
void test_runtime_behavior() {
    require(behavior_host, "behavior-test requires runtime provider");
    auto& grazer = behavior_host->ensure(behavior_definitions[0]);
    auto& hunter = behavior_host->ensure(behavior_definitions[1]);
    auto a = create(false, &grazer), b = create(true, &hunter);
    const Creature& native_a = *a;
    const Creature& native_b = *b;
    require(typeid(native_a) == typeid(native_b) && &a->class_info() != &b->class_info(),
            "runtime layouts must share one compiled bridge");
    a->energy = b->energy = 25;
    require(a->permits_movement() && !b->permits_movement(), "runtime dispatch mismatch");
    require(std::any_cast<std::string>(grazer.metadata("behavior_family").value) == "graze" &&
                std::any_cast<std::string>(grazer.property("threshold").metadata("units").value) ==
                    "energy",
            "runtime metadata missing");
    editor::Session editor;
    editor.select(*a);
    editor.edit("threshold", 50);
    require(!a->permits_movement(), "runtime edit did not affect virtual behavior");
    require(editor.undo() && a->permits_movement(), "runtime edit undo failed");
    require(editor.redo() && !a->permits_movement(), "runtime edit redo failed");
    editor.reset("threshold");
    require(a->permits_movement(), "runtime reset failed");
    bool rejected = false;
    try {
        editor.edit("threshold", 101);
    } catch (const std::exception&) {
        rejected = true;
    }
    require(rejected && grazer.property("threshold").get<int>(*a) == 24 && a->permits_movement(),
            "invalid runtime edit changed behavior");
    hunter.property("patient").set(*b, false);
    b->energy = 100;
    require(!b->permits_movement(), "second runtime layout did not affect behavior");
    // An edited high threshold prevents movement; birth still uses the same
    // logical class with fresh defaults. Test the actual simulation kernel.
    Game game;
    Level level;
    level.width = level.height = 8;
    level.ambient_food = 0;
    a->id = game.next_id++;
    a->x = a->y = 3;
    a->energy = 40;
    grazer.property("threshold").set(*a, 100);
    game.creatures.push_back(a);
    step(game, level, grid(level));
    require(a->x == 3 && a->y == 3 && game.creatures.size() == 2,
            "runtime movement or reproduction failed");
    const auto& child = *game.creatures.back();
    require(&child.class_info() == &grazer && child.age == 0 &&
                grazer.property("threshold").get<int>(child) == 24,
            "newborn runtime class or default lost");
    // A UI or script may retain a shared owner of a dead creature. Its weak
    // world references must still be cleared, even before the owner releases it.
    game.tracked = a;
    a->energy = 0;
    step(game, level, grid(level));
    require(game.tracked.lock() != a, "tracked creature remained after death");
    require(std::find(game.creatures.begin(), game.creatures.end(), a) == game.creatures.end(),
            "dead runtime creature remained in population");
    // Force repeated actual kernel turnover with both logical runtime classes.
    // Holding external owners deliberately tests removal independently of death.
    Game turnover;
    Level arena;
    arena.width = arena.height = 8;
    arena.ambient_food = 10;
    const auto grazer_id = living_types().find_canonical_id("grazer");
    const auto hunter_id = living_types().find_canonical_id("hunter");
    const auto grazer_count = living_types().count(grazer_id);
    const auto hunter_count = living_types().count(hunter_id);
    const auto terrain = grid(arena);
    for (int wave = 0; wave < 128; ++wave) {
        auto parent = create(false, &grazer);
        auto predator = create(true, &hunter);
        parent->id = turnover.next_id++;
        predator->id = turnover.next_id++;
        parent->x = parent->y = 2;
        predator->x = predator->y = 6;
        parent->energy = 80;
        predator->energy = 25;
        grazer.property("threshold").set(*parent, 100);
        turnover.creatures = {parent, predator};
        turnover.tracked = parent;
        step(turnover, arena, terrain);
        require(turnover.creatures.size() >= 3, "runtime turnover did not reproduce");
        std::vector<std::weak_ptr<Creature>> observed;
        for (const auto& member : turnover.creatures) {
            observed.push_back(member);
            if (member != parent && member != predator)
                require(&member->class_info() == &grazer &&
                            grazer.property("threshold").get<int>(*member) == 24,
                        "runtime turnover lost newborn class/defaults");
            member->energy = 0;
        }
        step(turnover, arena, terrain);
        require(turnover.creatures.empty() && turnover.tracked.expired(),
                "runtime turnover left dead world members");
        parent.reset();
        predator.reset();
        for (const auto& observer : observed)
            require(observer.expired(), "runtime turnover leaked a creature");
        require(living_types().count(grazer_id) == grazer_count &&
                    living_types().count(hunter_id) == hunter_count,
                "runtime turnover leaked prototype retention");
    }
    require(turnover.generation == 256 && turnover.next_id >= 385,
            "runtime turnover did not exercise the planned population");
    std::cout << "ALife runtime behavior: PASS\n";
}
void display(const Level& level, const Game* game = nullptr) {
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
            char glyph = dynamic_cast<const CooperativeCreature*>(c.get()) ? 'C' : c->glyph();
            if (auto ecological = dynamic_cast<const EcologicalCreature*>(c.get());
                ecological && !hunter(*c)) {
                const auto& color = ecological->color;
                if (color.r > color.g && color.r > color.b)
                    glyph = 'r';
                else if (color.b > color.r && color.b > color.g)
                    glyph = 'b';
            }
            cells[cell(level, c->x, c->y)] = glyph;
            (hunter(*c) ? hunters : grazers)++;
        }
    std::cout << localization::translate(localization::LocalizedString(level.title, "level title"));
    if (game)
        std::cout << " generation=" << game->generation << " grazers=" << grazers
                  << " hunters=" << hunters
                  << " births=" << game->next_id - 1 - level.grazer_start - level.hunter_start
                  << " rng=" << game->rng;
    std::cout << '\n';
    if (game) {
        if (auto reproductive = dynamic_cast<const ReproductiveGame*>(game)) {
            std::array<int, 3> strategies{};
            for (const auto& c : game->creatures)
                if (auto individual = dynamic_cast<const ReproductiveCreature*>(c.get()))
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
            if (auto evolving = dynamic_cast<const EvolvingTrailCreature*>(c.get())) {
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
        if (auto zone = dynamic_cast<const FertilityZone*>(level.terrain[i].get()))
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
void print_metadata(const metadata::Node& node, std::ostream& out, std::size_t depth = 0) {
    std::string indent(depth * 2, ' ');
    out << indent << node.kind << ": " << node.programmatic << " (" << node.human << ")\n";
    for (const auto& detail : node.details)
        out << indent << "  " << detail << '\n';
    for (const auto* ref : node.references)
        out << indent << "  -> " << ref->programmatic << '\n';
    for (const auto* child : node.children)
        print_metadata(*child, out, depth + 1);
}
void show_metadata(const fs::path& directory, std::optional<std::string_view> name = {}) {
    discover(directory);
    std::optional<LevelRef> retained;
    if (name) {
        retained.emplace(levels().find_canonical_id(*name));
        (void)(*retained)->data; // intentionally load only this level
    }
    metadata::Snapshot snapshot;
    print_metadata(snapshot.root(), std::cout);
}
// Extraction explicitly selects the executable keys and each level asset.
// The output directory must be new, to avoid overwriting translation work.
void extract_localization(const fs::path& levels_directory, const fs::path& output) {
    using namespace localization;
    require(!fs::exists(output), "localization output directory already exists");
    discover(levels_directory);
    ExtractionCatalog extraction;
    extraction.record(LocalizedString("Running", "simulation status"));
    extraction.record(LocalizedString("Paused", "simulation status"));
    for (auto index : levels().ids()) {
        LevelRef ref(index);
        extraction.record(LocalizedString(ref->data->title, "level title"),
                          std::string(levels().item_name(index).programmatic));
    }
    extraction.write_files(output);
}
void write_language_pack(const fs::path& path) {
    using namespace localization;
    LanguagePack pack;
    pack.add(LocalizedString("Maze", "level title"), "Laberinto");
    pack.add(LocalizedString("Meadow", "level title"), "Pradera");
    pack.add(LocalizedString("Volcanic springs", "level title"), "Manantiales volcánicos");
    pack.add(LocalizedString("Running", "simulation status"), "En marcha");
    pack.add(LocalizedString("Paused", "simulation status"), "En pausa");
    std::ostringstream out(std::ios::binary);
    pack.write(out, file_format(path), context());
    write_new(path, out.str());
}
// Keep the selected pack alive until after play's worker joins. No language
// selection or pack mutation occurs while the simulation is running.
class LanguageSelection {
    localization::LanguagePack pack_;

public:
    explicit LanguageSelection(const char* path) {
        if (!path)
            return;
        std::ifstream in(path, std::ios::binary);
        require(bool(in), "cannot open language pack");
        require(fs::file_size(path) <= (8u << 20), "language pack too large");
        pack_.read(in, file_format(path), context());
        if (file_format(path).human_readable)
            in >> std::ws;
        require(in.peek() == EOF, "trailing language pack data");
        localization::select_language(&pack_);
    }
    ~LanguageSelection() {
        localization::select_language(nullptr);
    }
    LanguageSelection(const LanguageSelection&) = delete;
    LanguageSelection& operator=(const LanguageSelection&) = delete;
};
// Small controlled environments supplement the long replay acceptance tests.
// They deliberately call the kernel without a catalog to isolate its rules.
void test_mechanics() {
    auto confined = [](Level& level, int first, int last) {
        level.width = level.height = 8;
        level.ambient_food = 0;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                if (y != 3 || x < first || x > last)
                    place<Wall>(level, x, y);
    };
    auto spawn = [](Game& game, bool h, int x, int energy, int age = 0) {
        auto c = create(h);
        c->id = game.next_id++;
        c->x = x;
        c->y = 3;
        c->energy = energy;
        c->age = age;
        game.creatures.push_back(c);
    };
    {
        Level level;
        confined(level, 3, 3);
        place<Food>(level, 3, 3)->nutrition = 8;
        Game game;
        spawn(game, false, 3, 20);
        step(game, level, grid(level));
        require(game.creatures.front()->energy == 27 && game.creatures.front()->x == 3 &&
                    game.creatures.front()->y == 3 && game.generation == 1,
                "food or wall behavior");
    }
    {
        Level level;
        confined(level, 3, 3);
        place<Hazard>(level, 3, 3)->damage = 9;
        Game game;
        spawn(game, false, 3, 7);
        game.tracked = game.creatures.front();
        step(game, level, grid(level));
        require(game.creatures.empty() && game.tracked.expired(),
                "hazard or weak lifetime behavior");
    }
    {
        Level level;
        confined(level, 3, 3);
        place<Spring>(level, 3, 3)->healing = 6;
        Game game;
        spawn(game, true, 3, 20);
        step(game, level, grid(level));
        require(game.creatures.front()->energy == 25, "spring behavior");
    }
    {
        Level level;
        confined(level, 2, 4);
        Game game;
        // The first hunter consumes prey but dies of age in the same turn.
        // The second must not see the prey's stale occupancy or eat it again.
        spawn(game, true, 2, 20, 84);
        spawn(game, false, 3, 20);
        spawn(game, true, 4, 20);
        step(game, level, grid(level));
        require(game.creatures.size() == 1 && game.creatures.front()->id == 3 &&
                    game.creatures.front()->energy == 19,
                "dead prey consumed twice");
    }
    {
        Level level;
        confined(level, 2, 3);
        place<Food>(level, 3, 3);
        Game game;
        spawn(game, true, 2, 20);
        spawn(game, false, 3, 20);
        step(game, level, grid(level));
        require(game.creatures.size() == 2 && game.creatures.front()->x == 2,
                "food refuge behavior");
    }
    {
        Level level;
        confined(level, 2, 3);
        Game game;
        spawn(game, false, 2, 36);
        step(game, level, grid(level));
        require(game.creatures.size() == 2 && game.creatures.back()->age == 0 &&
                    game.creatures[0]->energy + game.creatures[1]->energy == 35 &&
                    game.creatures[0]->x != game.creatures[1]->x,
                "birth or turn ordering behavior");
    }
}
void test_prototype_retention() {
    auto gate = wall_types().find_canonical_id("gate");
    auto scout = living_types().find_canonical_id("scout");
    require(!wall_types().resident(gate) && !living_types().resident(scout),
            "prototypes initially resident");
    {
        WallRef ref(gate);
        require(wall_types().count(gate) == 1 && !wall_types().resident(gate),
                "prototype retention loaded payload");
        require(ref->passable.front().index() == scout && wall_types().resident(gate),
                "lazy wall prototype load failed");
        require(living_types().count(scout) == 1 && !living_types().resident(scout),
                "prototype dependency was not retained lazily");
        require(wall_types().purge() == 0, "retained prototype purged");
    }
    require(wall_types().purge() == 1 && !wall_types().resident(gate) &&
                living_types().count(scout) == 0,
            "prototype purge failed to release typed dependency");
}
// A separate process enables the title-wide property vocabulary. Ordinary
// ALife files and gameplay continue to use the disabled mode.
void test_dynamic_properties() {
    configure_dynamic_properties({{"wall", resource_index_type<WallRef>()},
                                  {"label", string_type()},
                                  {"priority", integer_type<int>(0, 10)}});
    auto gate = wall_types().find_canonical_id("gate");
    auto count = wall_types().count(gate);
    {
        Bookmark bookmark;
        bookmark.position = {7, 12};
        bookmark.add_dynamic_property("Suggested wall", "wall", WallRef(gate));
        bookmark.add_dynamic_property("Label", "label", std::string("North"));
        require(wall_types().count(gate) == count + 1 && !wall_types().resident(gate),
                "dynamic property must retain without loading");
        std::size_t edges = 0;
        visit_owned_resource_references(bookmark, [&](const CListBase& list, int id) {
            require(&list == &wall_types() && id == gate, "wrong dynamic resource edge");
            ++edges;
        });
        require(edges == 1, "missing dynamic resource edge");
        for (auto f : formats()) {
            std::stringstream out;
            write_object(out, bookmark, *f, context());
            Bookmark restored;
            read_object(out, restored, *f, context());
            require(restored.position.x == 7 && restored.position.y == 12 &&
                        restored.dynamic_property("Suggested wall").value.get<WallRef>().index() ==
                            gate &&
                        restored.dynamic_property("Label").value.get<std::string>() == "North" &&
                        !restored.generic_data() && wall_types().count(gate) == count + 2 &&
                        !wall_types().resident(gate),
                    "dynamic property persistence or retention");
            editor::Session edit;
            edit.select(restored);
            edit.add_dynamic("Priority", "priority", 2);
            edit.edit("Priority", 7);
            require(restored.dynamic_property("Priority").value.get<int>() == 7 && edit.undo() &&
                        restored.dynamic_property("Priority").value.get<int>() == 2,
                    "ordinary dynamic editor undo");
            edit.erase_dynamic("Suggested wall");
            require(edit.undo() &&
                        restored.dynamic_property("Suggested wall").value.get<WallRef>().index() ==
                            gate,
                    "dynamic erase/undo");
        }
        require(wall_types().count(gate) == count + 1, "dynamic editor retention leaked");
        Bookmark copy = bookmark;
        require(wall_types().count(gate) == count + 2, "dynamic copy retention");
        copy.erase_dynamic_property("Suggested wall");
        require(wall_types().count(gate) == count + 1, "dynamic erase retention");
    }
    require(wall_types().count(gate) == count && !wall_types().resident(gate),
            "dynamic object lifetime leaked resource retention");
}
// Check the intended native conventions for every concrete ALife object.
template <class... T>
constexpr bool native_object_conventions =
    ((std::is_default_constructible_v<T> && std::is_copy_constructible_v<T> &&
      std::is_copy_assignable_v<T>) &&
     ...);
static_assert(native_object_conventions<LivingType, WallType, Terrain, Wall, Food, Hazard, Spring,
                                        LevelSettings, TerrainSpec, Baseline, Level, Creature, Game,
                                        CooperativeCreature, Bookmark, TerrainPreview>);

void test_native_object_copy() {
    const auto grazer = living_types().find_canonical_id("grazer");
    const auto hunter = living_types().find_canonical_id("hunter");
    const auto scout = living_types().find_canonical_id("scout");
    const auto stone = wall_types().find_canonical_id("stone");
    const auto brittle = wall_types().find_canonical_id("brittle");
    const auto g = living_types().count(grazer), h = living_types().count(hunter);
    const auto s = living_types().count(scout), w = wall_types().count(stone);
    const auto b = wall_types().count(brittle);
    {
        auto source = memory::make_shared<Creature>();
        source->set_type(grazer);
        source->id = 7;
        source->x = 3;
        source->y = 4;
        source->energy = 34;
        source->age = 8;
        source->thrift = 1;
        auto prey = memory::make_shared<Creature>();
        auto food = memory::make_shared<Food>();
        source->creature_target = prey;
        source->food_target = food;
        {
            editor::Session editor;
            editor.select(*source);
            editor.edit_bitfield_text("status", "behavior", "\"Rest\"");
            editor.add_generic_text("Future field", "42");
        }
        ObjectView source_view(*source);
        auto copy = memory::make_shared<Creature>(*source);
        ObjectView copy_view(*copy);
        require(copy.get() != source.get() && copy->shared_from_this().get() == copy.get() &&
                    living_types().count(grazer) == g + 2,
                "copy identity or retention failed");
        auto destination = memory::make_shared<Creature>();
        destination->set_type(hunter);
        ObjectView destination_view(*destination);
        std::weak_ptr<Creature> observer = destination;
        *destination = *source;
        require(living_types().count(grazer) == g + 3 && living_types().count(hunter) == h,
                "assignment did not transfer prototype retention");
        require(destination_view.alive() && &destination_view.get() == destination.get() &&
                    observer.lock() == destination &&
                    destination->shared_from_this().get() == destination.get(),
                "assignment invalidated destination identity");
        for (const auto& value : {copy, destination}) {
            require(
                value->id == 7 && value->x == 3 && value->y == 4 && value->energy == 34 &&
                    value->age == 8 && value->thrift == 1 && value->status == source->status &&
                    value->living_type.index() == grazer && value->creature_target.lock() == prey &&
                    value->food_target.lock() == food && value->generic_properties().size() == 1 &&
                    value->generic_properties().front().value.render() == "42",
                "native copy lost state");
        }
        const auto& same = *destination;
        *destination = same;
        require(living_types().count(grazer) == g + 3 && destination_view.alive(),
                "self assignment failed");
        {
            editor::Session editor;
            editor.select(*source);
            editor.edit_generic_text("Future field", "99");
        }
        source->energy = 12;
        require(copy->energy == 34 && destination->energy == 34 &&
                    copy->generic_properties().front().value.render() == "42" &&
                    destination->generic_properties().front().value.render() == "42",
                "copied state was not independent");
        source.reset();
        require(!source_view.alive() && copy_view.alive() && destination_view.alive() &&
                    living_types().count(grazer) == g + 2,
                "source destruction affected copies");
        Creature empty;
        *destination = empty;
        require(!destination->living_type && destination->generic_properties().empty() &&
                    destination->creature_target.expired() && destination->food_target.expired() &&
                    destination_view.alive() && living_types().count(grazer) == g + 1,
                "default assignment failed");
    }
    {
        Wall source;
        source.set_type(brittle);
        source.x = 2;
        source.y = 3;
        source.hp = 1;
        Wall copy(source), destination;
        destination.set_type(stone);
        ObjectView view(destination);
        destination = source;
        require(view.alive() && copy.wall_type.index() == brittle &&
                    destination.wall_type.index() == brittle && destination.x == 2 &&
                    destination.y == 3 && destination.hp == 1 &&
                    wall_types().count(brittle) == b + 3 && wall_types().count(stone) == w,
                "wall assignment failed");
        destination.hp = 2;
        require(source.hp == 1 && copy.hp == 1, "wall instance HP was shared");
        destination = Wall{};
        require(!destination.wall_type && wall_types().count(brittle) == b + 2,
                "wall release failed");
    }
    {
        WallType source;
        source.max_hp = 20;
        source.destructible = true;
        source.passable.emplace_back(scout);
        WallType copy(source), destination;
        destination.passable.emplace_back(hunter);
        destination = source; // Instantiate the actual assignment, not just a type trait.
        require(destination.max_hp == 20 && destination.destructible &&
                    destination.passable.size() == 1 && destination.passable[0].index() == scout &&
                    copy.passable[0].index() == scout && living_types().count(scout) == s + 3 &&
                    living_types().count(hunter) == h,
                "prototype assignment failed");
        const auto& same = destination;
        destination = same;
        require(living_types().count(scout) == s + 3, "prototype self-assignment leaked retention");
        destination.passable.clear();
        require(copy.passable.size() == 1 && source.passable.size() == 1,
                "prototype collection was shared");
    }
    {
        Game source;
        source.baseline.title = "Original";
        auto original_wall = memory::make_shared<Wall>();
        original_wall->set_type(brittle);
        source.baseline.terrain.push_back(original_wall);
        source.level = memory::make_shared<Level>();
        source.landmark = memory::make_shared<Wall>();
        source.level->terrain.push_back(source.landmark);
        source.creatures.push_back(memory::make_shared<Creature>());
        source.tracked = source.creatures.front();
        Game copy(source), destination;
        destination.baseline.terrain.push_back(memory::make_shared<Wall>());
        static_cast<Wall&>(*destination.baseline.terrain.front()).set_type(stone);
        destination = source;
        require(copy.baseline.terrain.front() == original_wall &&
                    destination.baseline.terrain.front() == original_wall &&
                    wall_types().count(brittle) == b + 1 && wall_types().count(stone) == w,
                "baseline assignment failed");
        require(copy.level == source.level && destination.level == source.level &&
                    destination.landmark == source.landmark &&
                    destination.landmark == destination.level->terrain.front() &&
                    destination.creatures.front() == source.creatures.front() &&
                    destination.tracked.lock() == source.tracked.lock(),
                "native copy deep-cloned shared references");
        destination.baseline.terrain.clear();
        destination.baseline.title = "Changed";
        require(source.baseline.terrain.size() == 1 && copy.baseline.terrain.size() == 1 &&
                    copy.baseline.title == "Original" && source.baseline.title == "Original",
                "baseline container/scalar copy was not independent");
    }
    require(living_types().count(grazer) == g && living_types().count(hunter) == h &&
                living_types().count(scout) == s && wall_types().count(stone) == w &&
                wall_types().count(brittle) == b,
            "native object copy leaked prototype retention");
}
void test_packed_status() {
    Level level;
    level.width = level.height = 8;
    level.ambient_food = 0;
    Game game;
    auto c = create(false);
    c->x = 3;
    c->y = 3;
    c->energy = 20;
    c->id = game.next_id++;
    game.creatures.push_back(c);
    editor::Session edit;
    edit.select(*c);
    edit.edit_bitfield_text("status", "behavior", "\"Rest\"");
    edit.edit_bitfield_text("status", "modifier", "2");
    auto before = c->energy;
    step(game, level, grid(level));
    require(c->x == 3 && c->y == 3 && c->energy == before - 3,
            "packed rest or metabolism did not affect gameplay");
    edit.reset("status");
    require(c->behavior() == Behavior::normal && c->modifier() == 0,
            "packed reset did not restore gameplay defaults");
}
void test_prototypes() {
    Level level;
    auto a = place<Wall>(level, 1, 1);
    auto b = place<Wall>(level, 2, 1);
    a->set_type(wall_types().find_canonical_id("brittle"));
    b->set_type(a->wall_type.index());
    a->hp = 1;
    b->hp = b->wall_type->max_hp;
    require(&a->wall_type.get() == &b->wall_type.get() && a->hp != b->hp,
            "wall prototype sharing or instance HP lost");
    auto gate = place<Wall>(level, 3, 1);
    gate->set_type(wall_types().find_canonical_id("gate"));
    gate->hp = gate->wall_type->max_hp;
    auto c = create(false), d = create(false);
    d->set_type(living_types().find_canonical_id("scout"));
    require(!gate->permits(c->living_type) && gate->permits(d->living_type), "typed wall passage");
    auto another = create(false);
    c->energy = 14;
    another->energy = 40;
    require(&c->living_type.get() == &another->living_type.get() && c->energy != another->energy &&
                c->living_type->lifespan != d->living_type->lifespan,
            "living prototype sharing or independent state lost");
    // Exercise the actual movement kernel, not just the passage predicate.
    for (bool scout : {false, true}) {
        Level corridor;
        corridor.width = corridor.height = 8;
        corridor.ambient_food = 0;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                if (x == 2 && y == 3)
                    continue;
                auto barrier = place<Wall>(corridor, x, y);
                if (x == 3 && y == 3) {
                    barrier->set_type(wall_types().find_canonical_id("gate"));
                    barrier->hp = barrier->wall_type->max_hp;
                }
            }
        Game simulation;
        auto creature = create(false);
        if (scout)
            creature->set_type(living_types().find_canonical_id("scout"));
        creature->id = simulation.next_id++;
        creature->x = 2;
        creature->y = 3;
        simulation.creatures.push_back(creature);
        bool crossed = false;
        for (int i = 0; i < 10; ++i) {
            step(simulation, corridor, grid(corridor));
            crossed |= creature->x == 3;
        }
        require(crossed == scout, "selective wall traversal failed in movement kernel");
    }
    // A controlled hunter next to a one-HP wall damages it and destroys it.
    Game game;
    game.level = memory::make_shared<Level>();
    game.level->title = "test";
    game.level->grazer_start = game.level->hunter_start = 0;
    auto wall = place<Wall>(*game.level, 2, 1);
    wall->set_type(wall_types().find_canonical_id("brittle"));
    wall->hp = 1;
    game.landmark = wall;
    game.baseline = *clone_level(*game.level);
    auto h = create(true);
    h->id = game.next_id++;
    h->x = 1;
    h->y = 1;
    game.creatures.push_back(h);
    advance(game, 1);
    require(game.level->terrain.empty() && !game.landmark && game.baseline.terrain.size() == 1,
            "destroyed wall or original baseline not retained correctly");
}
// A deliberately shared target graph, independent of random ecology.
void test_target_graph() {
    Game game;
    game.level = memory::make_shared<Level>();
    game.level->title = "Target test";
    game.level->grazer_start = game.level->hunter_start = 0;
    auto food = place<Food>(*game.level, 5, 2);
    auto other_food = place<Food>(*game.level, 1, 1);
    game.baseline = *clone_level(*game.level);
    auto spawn = [&](bool predator, int x, int y) {
        auto c = create(predator);
        c->id = game.next_id++;
        c->x = x;
        c->y = y;
        game.creatures.push_back(c);
        return c;
    };
    auto a = spawn(false, 2, 2), b = spawn(false, 2, 3), h = spawn(true, 1, 2);
    a->creature_target = h;
    b->creature_target = h;
    h->creature_target = a;
    a->food_target = food;
    b->food_target = food;
    validate(game);
    choose_targets(*a, game, *game.level);
    require(a->food_target.lock() == food, "existing food intention replaced by nearer food");
    require(target_bias(*a, 3, 2) > target_bias(*a, 2, 2), "food/threat steering ignored");
    require(target_bias(*h, 2, 2) > target_bias(*h, 1, 2), "pursuit steering ignored");
    for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
        auto bytes = encode(game, *f, false);
        std::istringstream in(bytes, std::ios::binary);
        auto copy = decode<Game>(in, *f, false);
        validate(*copy);
        auto x = copy->creatures[0], y = copy->creatures[1], predator = copy->creatures[2];
        auto patch = std::dynamic_pointer_cast<Food>(copy->level->terrain[0]);
        require(x->creature_target.lock() == predator && y->creature_target.lock() == predator &&
                    predator->creature_target.lock() == x && x->food_target.lock() == patch &&
                    y->food_target.lock() == patch && patch != food && predator != h,
                "creature/food aliases did not resolve to reconstructed objects");
        patch->nutrition = 17;
        require(x->food_target.lock()->nutrition == 17 && y->food_target.lock()->nutrition == 17,
                "shared food mutation invisible through alias");
        // Use the actual LO6RS editor to select another existing object.
        editor::Session session;
        session.bind("a", *x);
        session.bind("b", *y);
        session.bind("h", *predator);
        session.bind("food", *patch);
        session.bind("other", *copy->level->terrain[1]);
        session.select(*x);
        require(session.text("food_target") == "\"food\"", "editor cannot display reference");
        session.edit_text("food_target", "\"other\"");
        require(x->food_target.lock() == copy->level->terrain[1] && y->food_target.lock() == patch,
                "editing one intention modified another");
        session.undo();
        require(x->food_target.lock() == patch, "reference undo failed");
        session.redo();
        require(x->food_target.lock() == copy->level->terrain[1], "reference redo failed");
        session.edit_text("creature_target", "\"a\"");
        bool rejected = false;
        try {
            validate(*copy);
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        require(rejected, "self target accepted");
        session.undo();
        validate(*copy);
        // Neither a mutual weak reference nor editor bindings keep a dead target alive.
        std::weak_ptr<Creature> dead = predator;
        predator.reset();
        copy->creatures.pop_back();
        require(dead.expired() && x->creature_target.expired() && y->creature_target.expired(),
                "target references prevented destruction");
    }
    (void)other_food;
}
void check_target_aliases(const Game& original, const Game& restored) {
    std::size_t creature_edges = 0, food_edges = 0;
    std::unordered_set<const CObject*> targets;
    bool shared = false;
    for (std::size_t i = 0; i < original.creatures.size(); ++i) {
        auto& a = original.creatures[i];
        auto& b = restored.creatures[i];
        if (auto target = a->creature_target.lock()) {
            auto pos = std::find(original.creatures.begin(), original.creatures.end(), target);
            require(pos != original.creatures.end() &&
                        b->creature_target.lock() == restored.creatures[static_cast<std::size_t>(
                                                         pos - original.creatures.begin())],
                    "restored creature intention points to wrong object");
            ++creature_edges;
            shared |= !targets.insert(target.get()).second;
        } else
            require(b->creature_target.expired(), "null creature intention changed");
        if (auto target = a->food_target.lock()) {
            auto pos =
                std::find(original.level->terrain.begin(), original.level->terrain.end(), target);
            require(pos != original.level->terrain.end() &&
                        b->food_target.lock() == restored.level->terrain[static_cast<std::size_t>(
                                                     pos - original.level->terrain.begin())],
                    "restored food intention points to wrong object");
            ++food_edges;
            shared |= !targets.insert(target.get()).second;
        } else
            require(b->food_target.expired(), "null food intention changed");
    }
    require(creature_edges && food_edges && shared,
            "sample does not exercise meaningful target sharing");
}
void test_allocation_profile() {
    const auto before = allocation_profile::snapshot();
    auto* p = memory::allocate(128, 64);
    auto* zero = memory::allocate(0, alignof(int));
    const auto during = allocation_profile::snapshot();
    memory::deallocate(zero, 0, alignof(int));
    memory::deallocate(p, 128, 64);
    const auto after = allocation_profile::snapshot();
    require(during.allocations == before.allocations + 2 &&
                during.live_bytes == before.live_bytes + 128,
            "provider allocation accounting mismatch");
    require(
        after.deallocations == before.deallocations + 2 && after.live_bytes == before.live_bytes &&
            after.allocated_bytes == before.allocated_bytes + 128 &&
            after.freed_bytes == before.freed_bytes + 128 && after.peak_bytes >= during.live_bytes,
        "provider deallocation accounting mismatch");
    {
        auto object = memory::make_shared<int>(42);
        std::pmr::vector<int> values(memory::resource());
        values.resize(100);
        require(allocation_profile::snapshot().live_bytes > after.live_bytes,
                "shared/PMR allocations missing");
    }
    require(allocation_profile::snapshot().live_bytes == after.live_bytes,
            "shared/PMR accounting not balanced");
}
void self_test(const fs::path& directory, const std::optional<fs::path>& checkpoints = {}) {
    test_allocation_profile();
    require(formats().front() == &format<Text>(), "revised text must be ALife's primary format");
    require(format<Text>().inline_graph && format<Text>().tree_class_read &&
                format<Text>().sequence_has_item &&
                std::count(formats().begin(), formats().end(), &format<Text>()) == 1 &&
                formats().back() == &format<LegacyText>(),
            "ALife must select revised Text once and retain explicit legacy migration");
    {
        Bookmark bookmark;
        editor::Session session;
        session.select(bookmark);
        session.add_generic_text("Future bookmark field", "42");
        require(bookmark.generic_data()->format == format<Text>().id,
                "editor created opaque data in a different format from normal saves");
        require(session.undo() && !bookmark.generic_data(), "generic field undo failed");
    }
    {
        Bookmark bookmark;
        bookmark.position = {7, 12};
        for (auto f : formats()) {
            std::istringstream in(encode(bookmark, *f, true));
            auto copy = decode<Bookmark>(in, *f, true);
            require(copy->position.x == 7 && copy->position.y == 12,
                    "custom bookmark codec round trip");
            bookmark.position = {64, 0};
            bool rejected = false;
            try {
                (void)encode(bookmark, *f, true);
            } catch (const Error&) {
                rejected = true;
            }
            require(rejected, "invalid bookmark coordinate written");
            bookmark.position = {7, 12};
        }
    }
    {
        // Recovery is an inspection-only path. An unavailable terrain class
        // retains its coordinates and original fields; do not simulate it.
        Level level;
        auto food = std::make_shared<Food>();
        food->x = 3;
        food->y = 4;
        food->nutrition = 17;
        level.terrain.push_back(food);
        auto bytes = encode(level, format<Text>(), true);
        const std::string known = "\"Food patch\"";
        const auto offset = bytes.find(known);
        require(offset != std::string::npos, "missing native terrain class header");
        bytes.replace(offset, known.size(), "\"Unavailable terrain\"");
        bool rejected = false;
        try {
            std::istringstream strict(bytes);
            (void)read_tree_strict(strict, format<Text>(), context(), Level::static_class_info());
        } catch (const Error&) {
            rejected = true;
        }
        require(rejected, "strict level load accepted missing terrain");
        auto recovery = context();
        recovery.allow_unknown_graph_class = [](std::string_view name, const CClassInfo& base) {
            return name == "Unavailable terrain" && &base == &Terrain::static_class_info();
        };
        recovery.unknown_classes = UnknownClassPolicy::preserve;
        std::istringstream input(bytes);
        auto restored = std::dynamic_pointer_cast<Level>(read_tree_permissive<Terrain>(
            input, format<Text>(), recovery, Level::static_class_info()));
        require(restored && restored->terrain.size() == 1, "missing terrain recovery failed");
        auto unknown = restored->terrain.front();
        require(unknown && unknown->x == 3 && unknown->y == 4 && unknown->generic_data() &&
                    unknown->generic_data()->unknown_class &&
                    unknown->generic_data()->unknown_class->name() == "Unavailable terrain" &&
                    unknown->generic_properties().size() == 1 &&
                    unknown->generic_properties().front().key == "Nutrition",
                "terrain recovery evidence lost");
        std::ostringstream output;
        write_tree(output, *restored, format<Text>(), recovery);
        require(output.str() == bytes, "recovered terrain changed original bytes");
    }
    {
        auto& catalog = living_types();
        auto temporary = catalog.append_named("Temporary", [] {
            auto p = std::make_unique<LivingType>();
            p->metabolism = 3;
            return p;
        });
        {
            Creature creature;
            creature.set_type(temporary);
            require(!catalog.resident(temporary) && catalog.count(temporary) == 1,
                    "temporary prototype eagerly loaded");
            require(creature.living_type->metabolism == 3, "temporary prototype value");
            bool refused = false;
            try {
                catalog.erase(temporary);
            } catch (const std::logic_error&) {
                refused = true;
            }
            require(refused, "retained prototype deletion allowed");
            Creature duplicate = creature;
            require(catalog.count(temporary) == 2, "copy did not retain temporary prototype");
        }
        require(catalog.count(temporary) == 0, "temporary prototype leaked retain");
        catalog.erase(temporary);
        auto replacement =
            catalog.append_named("Replacement", [] { return std::make_unique<LivingType>(); });
        require(replacement > temporary && !catalog.valid_id(temporary),
                "retired prototype slot reused");
        catalog.erase(replacement);
        const auto extent = catalog.extent();
        auto reinstated = catalog.append_named("Temporary", [] {
            auto p = std::make_unique<LivingType>();
            p->metabolism = 7;
            return p;
        });
        require(reinstated == temporary && catalog.extent() == extent &&
                    !catalog.resident(reinstated) && catalog.count(reinstated) == 0,
                "same-name prototype did not reinstate its original slot");
        {
            Creature creature;
            creature.set_type(reinstated);
            require(creature.living_type->metabolism == 7, "reinstated prototype loader");
        }
        catalog.erase(reinstated);
    }
    {
        Creature c;
        require(c.movement_enabled() && c.behavior() == Behavior::normal && c.modifier() == 0 &&
                    c.drive() == 2,
                "semantic status defaults mismatch");
        scripting::Session script;
        auto token = script.bind(c);
        require(std::get<double>(script.invoke(token, "heal", {})) == 30,
                "parameter default failed");
        auto& heal = c.class_info().method("heal");
        require(std::any_cast<int>(heal.parameters()[0].type->default_value()) == 5,
                "independent type default failed");
        editor::Session edit;
        edit.select(c);
        edit.reset("energy");
        require(c.energy == 20, "energy reset failed");
        edit.edit_bitfield_text("status", "behavior", "\"Rest\"");
        require(c.behavior() == Behavior::rest, "packed enum edit failed");
        edit.edit_bitfield_text("status", "modifier", "-2");
        require(c.modifier() == -2, "signed packed edit failed");
        script.set_bitfield(token, "status", "drive", 3.0);
        require(c.drive() == 3, "script packed edit failed");
        edit.reset("status");
        require(c.movement_enabled() && c.behavior() == Behavior::normal && c.modifier() == 0 &&
                    c.drive() == 2,
                "packed reset failed");
    }
    // Reference xorshift32 sequence from seed 1; test raw and bounded values.
    std::uint32_t state = 1;
    for (std::uint32_t expected : {270369u, 67634689u, 2647435461u, 307599695u, 2398689233u}) {
        require(random(state, 100) == static_cast<int>(expected % 100) && state == expected,
                "PRNG reference sequence changed");
    }
    for (auto invalid : {0u, 1u}) {
        auto value = invalid;
        bool rejected = false;
        try {
            (void)random(value, invalid ? 0 : 1);
        } catch (const std::exception&) {
            rejected = true;
        }
        require(rejected && value == invalid, "invalid PRNG arguments changed state");
    }
    test_prototype_retention();
    test_native_object_copy();
    test_mechanics();
    test_prototypes();
    test_packed_status();
    test_target_graph();
    discover(directory);
    {
        const auto index = levels().find_canonical_id(filenames[0]);
        LevelRef ref(index);
        metadata::Snapshot snapshot;
        editor::Session inspector;
        snapshot.attach(inspector);
        require(inspector.read_only() && &inspector.inspect() == &snapshot.root(),
                "metadata is not read-only");
        require(!levels().resident(index) && levels().count(index) == 1,
                "metadata inspection loaded or retained a level");
    }
    for (const auto* name : filenames) {
        auto index = levels().find_canonical_id(name);
        require(!levels().resident(index), "level should start unloaded");
        {
            LevelRef reference(index);
            require(!levels().resident(index) && levels().count(index) == 1,
                    "retaining loaded the level");
            // Associative properties retain named level resources without
            // forcing loading, regardless of the map's native iteration order.
            if (std::string_view(name) == filenames[0]) {
                using NamedLevels = std::unordered_map<std::string, LevelRef>;
                auto named_type = unordered_map_type<std::string, LevelRef>(
                    string_type(), resource_index_type<LevelRef>());
                NamedLevels named;
                named.emplace("starting level", reference);
                require(levels().count(index) == 2 && !levels().resident(index),
                        "associative retention loaded a level");
                std::size_t visited = 0;
                named_type->visit_resource_references(&named, [&](const CListBase& list, int id) {
                    require(&list == &levels() && id == index, "wrong associative resource edge");
                    ++visited;
                });
                require(visited == 1, "missing associative resource edge");
                for (auto f : formats()) {
                    std::stringstream bytes;
                    named_type->write(bytes, &named, *f, context());
                    NamedLevels restored;
                    named_type->read(bytes, &restored, *f, context());
                    require(restored.at("starting level").index() == index &&
                                levels().count(index) == 3 && !levels().resident(index),
                            "associative named resource roundtrip");
                }
            }
            require(levels().count(index) == 1 && !levels().resident(index),
                    "associative resource retention leaked");
            const auto& original = *reference->data;
            auto initial = encode(original, format<Text>(), true);
            require(levels().resident(index), "dereference did not load");
            if (std::string_view(name) == filenames[0]) {
                // Mixed-format acceptance: independent reflected level and
                // bookmark roots in a bounded text section followed by data.
                Bookmark bookmark;
                bookmark.position = {7, 12};
                const CObject* roots[] = {&original, &bookmark};
                auto section = encode_tree_section(roots, format<Text>(), context());
                const std::string tail("\0\xff", 2);
                std::istringstream stream(section + tail, std::ios::binary);
                auto restored =
                    read_tree_section_strict(stream, section.size(), format<Text>(), context());
                require(restored.size() == 2, "bounded ALife metadata root count");
                auto level = std::dynamic_pointer_cast<Level>(restored[0]);
                auto saved_bookmark = std::dynamic_pointer_cast<Bookmark>(restored[1]);
                require(level && saved_bookmark, "bounded ALife metadata root classes");
                validate(*level);
                require(encode(*level, format<Text>(), true) == initial &&
                            saved_bookmark->position.x == 7 && saved_bookmark->position.y == 12 &&
                            std::string(std::istreambuf_iterator<char>(stream), {}) == tail,
                        "bounded ALife metadata or following payload changed");
                // A missing terrain definition is a recovery-only asset,
                // not a valid simulation level. Preserve its native position
                // and opaque properties, then reread with the actual class.
                auto missing = initial;
                const auto wall_header = missing.find("\"Wall\" {");
                require(wall_header != std::string::npos, "missing terrain fixture");
                missing.replace(wall_header, 6, "\"Future wall\"");
                bool rejected_missing = false;
                try {
                    std::istringstream strict(missing);
                    (void)read_tree(strict, format<Text>(), context());
                } catch (const Error&) {
                    rejected_missing = true;
                }
                require(rejected_missing, "normal level load accepted an unknown terrain class");
                auto recovery = context();
                recovery.allow_unknown_graph_class = [](std::string_view name,
                                                        const CClassInfo& base) {
                    return name == "Future wall" && &base == &Terrain::static_class_info();
                };
                recovery.unknown_classes = UnknownClassPolicy::preserve;
                recovery.unknown_property_candidates =
                    [](const CUnknownPropertySet&, const CUnknownProperty& property,
                       const Format&) -> memory::Vector<TypePtr> {
                    if (property.name == "Current HP")
                        return {integer_type<int>(1, 100)};
                    return {};
                };
                recovery.promote_unknown_properties = true;
                std::istringstream missing_input(missing);
                auto recovered_level = std::dynamic_pointer_cast<Level>(
                    read_tree(missing_input, format<Text>(), recovery));
                require(recovered_level &&
                            recovered_level->terrain.size() == original.terrain.size(),
                        "recovered level lost terrain");
                auto placeholder =
                    std::dynamic_pointer_cast<Terrain>(recovered_level->terrain.front());
                require(placeholder && placeholder->x == original.terrain.front()->x &&
                            placeholder->y == original.terrain.front()->y &&
                            placeholder->generic_properties().size() == 2,
                        "unknown terrain lost position or opaque properties");
                auto* evidence = placeholder->generic_data();
                require(evidence && evidence->unknown_class && evidence->unknown_definitions &&
                            evidence->unknown_class->name() == "Future wall" &&
                            evidence->unknown_definitions->instance_count == 1 &&
                            evidence->unknown_class->missing_required_metadata.empty(),
                        "unknown terrain population or metadata diagnostics missing");
                auto hp = evidence->unknown_definitions->find("Current HP");
                require(hp && hp->observed_instances == 1 && hp->suggested_type,
                        "unknown terrain HP candidate missing");
                auto field = std::find_if(evidence->properties.begin(), evidence->properties.end(),
                                          [](const auto& p) { return p.key == "Current HP"; });
                require(field != evidence->properties.end() && field->promoted &&
                            field->promoted->get<int>() ==
                                dynamic_cast<const Wall&>(*original.terrain.front()).hp,
                        "unknown terrain HP promotion failed");
                editor::Session recovered_editor;
                recovered_editor.select(*placeholder);
                const auto before_hp = field->promoted->get<int>();
                auto reflected_hp = reflected_property(ObjectView(*placeholder), "Current HP");
                require(reflected_hp.inferred() &&
                            std::any_cast<int>(reflected_hp.boxed()) == before_hp,
                        "ordinary inferred terrain reflection failed");
                editor::CommandModel recovery_commands(recovered_editor);
                const auto edit_result = recovery_commands.execute("set \"Current HP\" 7");
                require(edit_result.message.empty() &&
                            std::any_cast<int>(reflected_hp.boxed()) == 7,
                        "ordinary inferred terrain command edit failed");
                require(recovered_editor.undo() &&
                            std::any_cast<int>(reflected_hp.boxed()) == before_hp,
                        "ordinary inferred terrain undo failed");
                std::ostringstream recovered_text;
                write_tree(recovered_text, *recovered_level, format<Text>(), recovery);
                require(recovered_text.str() == missing, "unknown terrain re-export changed bytes");
                auto repaired = recovered_text.str();
                repaired.replace(wall_header, std::string_view("\"Future wall\"").size(),
                                 "\"Wall\"");
                std::istringstream repaired_input(repaired);
                auto restored_level = std::dynamic_pointer_cast<Level>(
                    read_tree(repaired_input, format<Text>(), context()));
                require(restored_level && encode(*restored_level, format<Text>(), true) == initial,
                        "authoritative terrain reconstruction failed");
                validate(*restored_level);
                // Move the actual level dimensions out of its reflected body
                // and into the construction header of an independent format.
                Level asset_source = original;
                // Non-default dimensions make the constructor contract
                // observable even when the input sample has default values.
                asset_source.width = original.width + 1;
                asset_source.height = original.height + 1;
                validate(asset_source);
                auto asset_initial = encode(asset_source, format<Text>(), true);
                const CObject* asset_roots[] = {&asset_source, &bookmark};
                auto asset_context = context();
                asset_context.select(LevelSettings::static_class_info(), "asset-header");
                const auto& asset_format = format<AssetHeaderBinary>();
                auto asset = encode_tree_section(asset_roots, asset_format, asset_context);
                std::istringstream asset_stream(asset + tail, std::ios::binary);
                auto decoded_asset = read_tree_section_strict(asset_stream, asset.size(),
                                                              asset_format, asset_context);
                require(decoded_asset.size() == 2, "asset header root count");
                auto asset_level = std::dynamic_pointer_cast<Level>(decoded_asset[0]);
                auto asset_bookmark = std::dynamic_pointer_cast<Bookmark>(decoded_asset[1]);
                require(asset_level && asset_bookmark, "asset header root classes");
                validate(*asset_level);
                require(encode(*asset_level, format<Text>(), true) == asset_initial &&
                            asset_bookmark->position.x == 7 && asset_bookmark->position.y == 12 &&
                            std::string(std::istreambuf_iterator<char>(asset_stream), {}) == tail,
                        "asset header dimensions, reflected body or tail changed");
                const CObject* decoded_roots[] = {asset_level.get(), asset_bookmark.get()};
                require(encode_tree_section(decoded_roots, asset_format, asset_context) == asset,
                        "asset header round trip changed bytes");
                // The one-byte dimensions follow the ordinary Binary class name.
                auto invalid_asset = asset;
                std::istringstream class_header(asset);
                (void)Codec<std::string, Binary>::read(class_header, asset_context);
                const auto width_offset = static_cast<std::size_t>(class_header.tellg());
                require(width_offset < asset.size() &&
                            static_cast<unsigned char>(asset[width_offset]) == asset_source.width,
                        "asset width not in construction header");
                invalid_asset[width_offset] = 0;
                bool rejected = false;
                try {
                    std::istringstream invalid(invalid_asset);
                    (void)read_tree_section_strict(invalid, invalid_asset.size(), asset_format,
                                                   asset_context);
                } catch (const Error&) {
                    rejected = true;
                }
                require(rejected, "invalid asset dimensions accepted");
                // Independently locate the raw preview from the two dimensions.
                const auto preview_offset = width_offset + 2;
                const auto preview_size =
                    static_cast<std::size_t>(asset_source.width) * asset_source.height;
                require(asset.size() >= preview_offset + preview_size,
                        "missing asset body preview");
                std::string expected_preview(preview_size, '\0');
                for (const auto& terrain : asset_source.terrain)
                    expected_preview[static_cast<std::size_t>(terrain->y) * asset_source.width +
                                     terrain->x] = '\1';
                require(asset.substr(preview_offset, preview_size) == expected_preview,
                        "specialized asset preview bytes differ");
                invalid_asset = asset;
                invalid_asset[preview_offset] ^= 1;
                rejected = false;
                try {
                    std::istringstream invalid(invalid_asset);
                    (void)read_tree_section_strict(invalid, invalid_asset.size(), asset_format,
                                                   asset_context);
                } catch (const Error&) {
                    rejected = true;
                }
                require(rejected, "inconsistent asset preview accepted");
                // A separate reflected image document exercises the semantic
                // image property without changing ordinary level/save schemas.
                TerrainPreview preview;
                preview.image.width = asset_source.width;
                preview.image.height = asset_source.height;
                preview.image.format = PixelFormat::indexed8;
                preview.image.palette.bytes = {0, 0, 0, 255, 255, 255, 255, 255};
                preview.image.pixels.bytes.assign(expected_preview.begin(), expected_preview.end());
                preview.boundary = {{0, 0},
                                    {asset_source.width, 0},
                                    {asset_source.width, asset_source.height},
                                    {0, asset_source.height}};
                preview.color = {50, 80, 120, 255};
                preview.label = CString("Terrain occupancy");
                for (auto f : formats()) {
                    std::stringstream bytes;
                    std::shared_ptr<TerrainPreview> copy;
                    if (f->tree_class_read || f->tree_class_context_read) {
                        write_tree(bytes, preview, *f, context());
                        copy = std::dynamic_pointer_cast<TerrainPreview>(
                            read_tree(bytes, *f, context()));
                    } else {
                        write_object(bytes, preview, *f, context());
                        copy = std::make_shared<TerrainPreview>();
                        read_object(bytes, *copy, *f, context());
                    }
                    require(copy && copy->image == preview.image &&
                                copy->boundary == preview.boundary &&
                                copy->color == preview.color && copy->label == preview.label,
                            "terrain preview round trip changed values");
                    editor::Session image_editor;
                    image_editor.select(*copy);
                    image_editor.edit("image", Image{});
                    require(copy->image.width == 0 && image_editor.undo() &&
                                copy->image == preview.image,
                            "terrain image replacement/undo failed");
                    image_editor.edit_path("boundary", {1, 0}, asset_source.width - 1);
                    require(copy->boundary[1].x == asset_source.width - 1 && image_editor.undo() &&
                                copy->boundary == preview.boundary,
                            "terrain polygon coordinate edit/undo failed");
                }
            }
            // Round-trip each baseline through every configured illustrative codec.
            for (auto f : {&format<LegacyText>(), &format<Binary>(), &format<Wire>()}) {
                auto legacy_bytes = encode(baseline_from(original), *f, true, false, true);
                std::istringstream legacy_stream(legacy_bytes, std::ios::binary);
                auto migrated = decode<Baseline>(legacy_stream, *f, true, true);
                require(encode(*materialize(*migrated), format<Text>(), true) == initial,
                        "legacy profile changed level data");
            }
            for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
                auto bytes = encode(original, *f, true);
                std::istringstream in(bytes, std::ios::binary);
                auto copy = decode<Level>(in, *f, true);
                validate(*copy);
                require(encode(*copy, format<Text>(), true) == initial &&
                            copy->terrain.front() != original.terrain.front() &&
                            encode(*copy, *f, true) == bytes,
                        "level round trip differs or aliases original");
                editor::Session editor;
                editor.select(*copy);
                auto previous = copy->mutation_rate;
                editor.edit("mutation_rate", previous + 1);
                require(copy->mutation_rate == previous + 1, "reflection edit failed");
                editor.undo();
                require(encode(*copy, format<Text>(), true) == initial, "undo failed");
                editor.redo();
                require(copy->mutation_rate == previous + 1, "redo failed");
            }
            auto game = new_game(name);
            if (std::string_view(name) == filenames[0]) {
                // Baseline is an inline Level, the running Level is owned.
                // Recovery must aggregate both instances of the same class.
                auto future = encode(*game, format<Text>(), false, true);
                const auto title = std::string_view("\"Title\" = ");
                auto first = future.find(title);
                auto second = future.find(title, first + title.size());
                require(first != std::string::npos && second != std::string::npos,
                        "embedded level population fixture");
                auto add_rating = [&](std::size_t at, std::string_view value) {
                    auto end = future.find(';', at);
                    require(end != std::string::npos, "missing level title terminator");
                    future.insert(end + 1, " \"Future rating\" = " + std::string(value) + ";");
                };
                add_rating(second, "2.5");
                add_rating(first, "12");
                auto recovery = context(true);
                recovery.unknown_fields = UnknownFieldPolicy::preserve;
                recovery.promote_unknown_properties = true;
                recovery.unknown_property_candidates =
                    [](const CUnknownPropertySet&, const CUnknownProperty& property,
                       const Format&) -> memory::Vector<TypePtr> {
                    if (property.name == "Future rating")
                        return {integer_type<int>(), float_type<double>()};
                    return {};
                };
                std::istringstream future_input(future);
                auto graph = read_graph(future_input, format<Text>(), recovery);
                auto& restored_game = dynamic_cast<Game&>(graph.at(0));
                auto* baseline = restored_game.baseline.generic_data();
                auto* running = restored_game.level->generic_data();
                require(baseline && running && baseline->unknown_definitions &&
                            baseline->unknown_definitions == running->unknown_definitions &&
                            baseline->unknown_definitions->instance_count == 2,
                        "embedded and owning levels did not share a recovery population");
                auto* rating = baseline->unknown_definitions->find("Future rating");
                require(rating && rating->observed_instances == 2 && rating->suggested_type &&
                            rating->suggested_type->native_type() == typeid(double),
                        "whole-level population rating inference failed");
                require(baseline->properties.front().promoted->get<double>() == 12 &&
                            running->properties.front().promoted->get<double>() == 2.5,
                        "level rating promotion failed");
                // Recovery-only fixture; never simulate or replace the live game.
            }
            require(levels().count(index) == 1 && levels().purge() == 0,
                    "baseline lease was purged");
            // A weak reference to a live object must resolve to the exact
            // shared object from the population, not a duplicate allocation.
            auto before = encode(*game, format<Text>(), false);
            std::istringstream initial_stream(before);
            auto initial_copy = decode<Game>(initial_stream, format<Text>(), false);
            validate(*initial_copy);
            require(initial_copy->tracked.lock() == initial_copy->creatures.front(),
                    "weak identity lost");
            require(initial_copy->landmark == initial_copy->level->terrain.front(),
                    "DAG identity lost");
            require(encode(initial_copy->baseline, format<Text>(), true) == initial,
                    "original tree not embedded");
            auto wall = std::dynamic_pointer_cast<Wall>(initial_copy->landmark);
            editor::Session alias_editor;
            alias_editor.select(*wall);
            alias_editor.edit("hp", 99);
            require(static_cast<Wall&>(*initial_copy->level->terrain.front()).hp == 99,
                    "DAG edit did not propagate");
            alias_editor.undo();
            initial_copy.reset();
            advance(*game, 400);
            auto check_ecology = [&] {
                require(std::any_of(game->creatures.begin(), game->creatures.end(),
                                    [](const auto& c) { return hunter(*c); }) &&
                            std::any_of(game->creatures.begin(), game->creatures.end(),
                                        [](const auto& c) { return !hunter(*c); }) &&
                            game->next_id > original.grazer_start + original.hunter_start + 1,
                        "sample ecology did not sustain both species and reproduce");
            };
            check_ecology();
            // Reconstruct each codec directly from the live checkpoint, rather than
            // decoding an intermediate Binary copy three times. The CLI tests
            // consume these exact checked bytes in fresh processes.
            std::vector<std::shared_ptr<Game>> standalone_replays;
            for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
                auto bytes = encode(*game, *f, false);
                std::istringstream in(bytes, std::ios::binary);
                auto resumed = decode<Game>(in, *f, false);
                validate(*resumed);
                require(encode(*resumed, *f, false, true) == encode(*game, *f, false, true),
                        "save round trip differs");
                require(resumed->landmark == resumed->level->terrain.front(), "DAG identity lost");
                check_target_aliases(*game, *resumed);
                if (checkpoints) {
                    const char* extension = f == &format<Text>()     ? ".save"
                                            : f == &format<Binary>() ? ".bin"
                                                                     : ".wire";
                    write_new(*checkpoints / "saves" /
                                  (fs::path(name).stem().string() + "-400" + extension),
                              bytes);
                } else {
                    standalone_replays.push_back(std::move(resumed));
                }
            }
            advance(*game, 100);
            if (checkpoints)
                save(*checkpoints / (fs::path(name).stem().string() + "-direct.bin"), *game, false);
            check_ecology();
            if (!checkpoints) {
                const auto expected = encode(*game, format<Binary>(), false, true);
                for (auto& resumed : standalone_replays) {
                    advance(*resumed, 100);
                    require(encode(*resumed, format<Binary>(), false, true) == expected,
                            "resumed simulation diverged");
                }
            }
            require(encode(original, format<Text>(), true) == initial, "simulation changed level");
            display(*game->level, game.get());
        }
        require(levels().count(index) == 0 && levels().purge() == 1 && !levels().resident(index),
                "unused level was not purged");
    }
    std::cout << "ALife reflection, retention and deterministic replay PASS\n";
}
// A deliberately small reflected object inspector. Session owns undo/redo;
// application validation rejects edits that violate world-wide invariants.
void inspect_object(Game& game, CObject& object, std::istream& in, std::ostream& out) {
    editor::EditorRegistry registry;
    registry.composite(Terrain::static_class_info(), {"position", "Position"}, {"x", "y"});
    registry.composite(Creature::static_class_info(), {"position", "Position"}, {"x", "y"});
    editor::Session session(nullptr, &registry);
    // Convenient session labels, distinct from saved address32 tokens.
    for (auto& c : game.creatures)
        session.bind("creature-" + std::to_string(c->id), *c);
    for (std::size_t i = 0; i < game.level->terrain.size(); ++i) {
        auto& t = game.level->terrain[i];
        if (dynamic_cast<FertilityZone*>(t.get()))
            session.bind("zone-" + std::to_string(i), *t);
        else
            session.bind("terrain-" + std::to_string(t->x) + "-" + std::to_string(t->y), *t);
    }
    session.select(object);
    auto prototype = [&](const CObject& value) {
        editor::Session readonly;
        readonly.select(value);
        for (const auto& field : readonly.fields())
            out << "  " << field.name.programmatic << " = "
                << readonly.text(field.name.programmatic) << '\n';
    };
    auto show = [&] {
        out << "Editing " << object.class_info().name().human << '\n';
        for (const auto& field : session.fields())
            out << field.name.programmatic << " = " << session.text(field.name.programmatic)
                << (field.presentation == PropertyPresentation::non_editable ? " [non-editable]"
                                                                             : "")
                << '\n';
        for (auto& c : session.composites()) {
            out << c.name.programmatic << " =";
            for (auto& value : session.composite_text(c.name.programmatic))
                out << ' ' << value;
            out << '\n';
        }
        if (auto wall = dynamic_cast<Wall*>(&object)) {
            out << "Prototype " << wall->wall_type.name().programmatic << " (shared, read-only)\n";
            prototype(*wall->wall_type);
            out << "Wall type choices:";
            for (auto index : wall_types().ids())
                out << ' ' << wall_types().item_name(index).human;
            out << '\n';
        }
        if (auto c = dynamic_cast<Creature*>(&object)) {
            out << "Prototype " << c->living_type.name().programmatic << " (shared, read-only)\n";
            prototype(*c->living_type);
            out << "Living type choices:";
            for (auto index : living_types().ids())
                out << ' ' << living_types().item_name(index).human;
            out << '\n';
        }
        out << "set-composite position X Y | set PROPERTY VALUE | set-field PROPERTY FIELD VALUE | "
               "reset PROPERTY | undo | redo | list | back\n"
            << std::flush;
    };
    show();
    for (std::string line; std::getline(in, line);) {
        std::istringstream cmd(line);
        std::string op, name, value;
        cmd >> op;
        if (op == "back" || op == "quit")
            return;
        try {
            if (op == "set-composite") {
                require(bool(cmd >> name), "missing composite name");
                session.edit_composite_text(name, cmd, [&] { validate(game); });
            } else if (op == "set" || op == "set-field" || op == "reset") {
                require(bool(cmd >> name), "missing property");
                if (op == "set-field") {
                    std::string field;
                    require(bool(cmd >> field), "missing field");
                    std::getline(cmd >> std::ws, value);
                    session.edit_bitfield_text(name, field, value);
                } else if (op == "reset") {
                    require(!(cmd >> value), "unexpected reset argument");
                    session.reset(name);
                } else {
                    std::getline(cmd >> std::ws, value);
                    session.edit_text(name, value);
                }
                try {
                    validate(game);
                } catch (...) {
                    session.undo();
                    throw;
                }
            } else if (op == "undo")
                session.undo();
            else if (op == "redo") {
                if (session.redo()) {
                    try {
                        validate(game);
                    } catch (...) {
                        session.undo();
                        throw;
                    }
                }
            } else if (op != "list")
                throw std::runtime_error("unknown editor command");
        } catch (const std::exception& e) {
            out << "Error: " << e.what() << '\n';
        }
        show();
    }
}
void play(Game& game) {
    validate(game);
    std::mutex mutex;
    bool running = false;
    // All world, catalog, and terminal-output access occurs under this lock.
    // The worker never blocks on stdin, so EOF and quit join safely.
    std::jthread worker([&](std::stop_token stop) {
        while (!stop.stop_requested()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            std::lock_guard lock(mutex);
            if (!running || stop.stop_requested())
                continue;
            try {
                advance(game, 1);
                if (game.generation % 10 == 0)
                    display(*game.level, &game);
            } catch (const std::exception& e) {
                running = false;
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
    display(*game.level, &game);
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
                running = true;
                std::cout << localization::translate(
                                 localization::LocalizedString("Running", "simulation status"))
                          << '\n';
            } else if (op == "pause") {
                running = false;
                std::cout << localization::translate(
                                 localization::LocalizedString("Paused", "simulation status"))
                          << '\n';
                display(*game.level, &game);
            } else if (op == "show")
                display(*game.level, &game);
            else {
                require(!running, "pause before editing, stepping or saving");
                if (op == "step") {
                    std::string n;
                    cmd >> n;
                    advance(game, number(n, 0, max_generation));
                    display(*game.level, &game);
                } else if (op == "bookmark") {
                    std::string xs, ys, path, extra;
                    cmd >> xs >> ys >> path;
                    require(!path.empty() && !(cmd >> extra), "expected bookmark X Y FILE");
                    Bookmark bookmark;
                    bookmark.position = {number(xs, 0, game.level->width - 1),
                                         number(ys, 0, game.level->height - 1)};
                    save(path, bookmark, true);
                } else if (op == "edit-zone") {
                    std::string index, extra;
                    require(bool(cmd >> index) && !(cmd >> extra) && !game.level->terrain.empty(),
                            "expected edit-zone INDEX");
                    auto i = number(index, 0, static_cast<int>(game.level->terrain.size()) - 1);
                    auto* zone = dynamic_cast<FertilityZone*>(game.level->terrain[i].get());
                    require(zone, "terrain index is not a fertility zone");
                    inspect_object(game, *zone, std::cin, std::cout);
                    display(*game.level, &game);
                } else if (op == "edit" || op == "edit-bookmark") {
                    std::string kind, extra;
                    int x, y;
                    if (op == "edit-bookmark") {
                        std::string path;
                        cmd >> path >> kind;
                        require(!path.empty(), "missing bookmark path");
                        auto bookmark = load<Bookmark>(path, true);
                        x = bookmark->position.x;
                        y = bookmark->position.y;
                        require(inside(*game.level, x, y), "bookmark outside current level");
                    } else {
                        std::string xs, ys;
                        cmd >> xs >> ys >> kind;
                        x = number(xs, 0, game.level->width - 1);
                        y = number(ys, 0, game.level->height - 1);
                    }
                    require(!(cmd >> extra), "unexpected edit argument");
                    require(kind.empty() || kind == "terrain" || kind == "creature",
                            "unknown object layer");
                    CObject* target = nullptr;
                    if (kind != "terrain")
                        for (const auto& c : game.creatures)
                            if (c->x == x && c->y == y)
                                target = c.get();
                    if (!target && kind != "creature")
                        for (const auto& t : game.level->terrain)
                            if (!dynamic_cast<FertilityZone*>(t.get()) && t->x == x && t->y == y)
                                target = t.get();
                    require(target, "no object at cell");
                    inspect_object(game, *target, std::cin, std::cout);
                    display(*game.level, &game);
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

#ifdef LO6RS_ALIFE_NODE
int alife_main(int argc, char** argv) try {
#else
int main(int argc, char** argv) try {
#endif
    // Scope exit occurs after command-local game objects are destroyed, but
    // before process-wide registries are torn down. Never change saved bytes.
    struct ReportAllocations {
        ~ReportAllocations() {
            const auto* enabled = std::getenv("LO6RS_ALIFE_ALLOCATIONS");
            if (enabled && std::string_view(enabled) == "1")
                alife::allocation_profile::write(std::cerr, alife::allocation_profile::snapshot());
        }
    } report_allocations;
    using namespace alife;
    init_prototypes(std::getenv("ALIFE_SHIFT_PROTOTYPES") != nullptr);
    if (argc < 2)
        throw std::invalid_argument("expected command; see examples/alife/README.md");
    std::unique_ptr<BehaviorHost> host;
    const std::string_view option = argv[1];
    if (option == "--runtime" || option == "--js") {
        require(argc >= 3, "expected command after behavior option");
        host = std::make_unique<BehaviorHost>(option == "--js");
        behavior_host = host.get();
        --argc;
        ++argv;
    }
#ifdef LO6RS_ALIFE_JS
    std::unique_ptr<ScriptSpeciesHost> species_host;
#endif
    if (option == "--species") {
        require(argc >= 4, "expected script and command after --species");
#ifdef LO6RS_ALIFE_JS
        species_host = std::make_unique<ScriptSpeciesHost>(argv[2]);
        script_species_host = species_host.get();
        argc -= 2;
        argv += 2;
#else
        throw std::invalid_argument("JavaScript species adapter not built");
#endif
    }
    std::string_view command = argv[1];
#ifdef LO6RS_ALIFE_JS
    if (command == "species-self-test" && argc == 2) {
        test_script_species();
    } else if (command == "species-demo" && argc == 4) {
        auto game = species_demo(argv[2]);
        save(argv[3], *game, false);
        display(*game->level, game.get());
    } else
#endif
        if (command == "trail-self-test" && argc == 2) {
        test_trails();
    } else if (command == "learned-trail-self-test" && argc == 2) {
        test_learned_trails();
    } else if (command == "reproduction-demo" && argc >= 3 && argc <= 6) {
        std::string_view mode = argc >= 5 ? argv[4] : "facultative";
        require(mode == "clonal" || mode == "facultative" || mode == "sexual",
                "unknown reproductive strategy");
        auto game = reproductive_demo(argc >= 4 ? seed_number(argv[3]) : 1,
                                      mode == "clonal"   ? ReproductionMode::clonal
                                      : mode == "sexual" ? ReproductionMode::sexual
                                                         : ReproductionMode::facultative,
                                      argc >= 6 ? number(argv[5], 0, 1000000) : 10);
        save(argv[2], *game, false);
        display(*game->level, game.get());
    } else if (command == "founder-brood-demo" && argc >= 3 && argc <= 5) {
        auto game = reproductive_demo<FounderBroodGame>(
            argc >= 4 ? seed_number(argv[3]) : 1, ReproductionMode::clonal,
            argc >= 5 ? number(argv[4], 0, 1000000) : 1000);
        save(argv[2], *game, false);
        display(*game->level, game.get());
    } else if (command == "reproduction-self-test" && argc == 2) {
        test_reproduction();
    } else if (command == "evolving-trail-demo" && argc >= 3 && argc <= 5) {
        const std::string_view habitat = argc == 5 ? argv[4] : "abundant";
        require(habitat == "abundant" || habitat == "lean", "unknown evolving trail habitat");
        auto game =
            evolving_trail_demo(argc >= 4 ? seed_number(argv[3]) : 1,
                                habitat == "lean" ? TrailHabitat::lean : TrailHabitat::abundant);
        save(argv[2], *game, false);
        display(*game->level, game.get());
    } else if (command == "evolving-trail-self-test" && argc == 2) {
        test_evolving_trails();
    } else if (command == "trail-demo" && argc == 3) {
        auto game = trail_demo();
        save(argv[2], *game, false);
        display(*game->level, game.get());
    } else if (command == "ecology-self-test" && argc == 2) {
        test_ecology();
    } else if (command == "ecology-demo" && argc == 3) {
        auto game = ecology_demo();
        save(argv[2], *game, false);
        display(*game->level, game.get());
    } else if (command == "genome-self-test" && argc == 2) {
        test_genome_branches();
    } else if (command == "experiment-self-test" && argc == 2) {
        test_experiment();
    } else if (command == "experiment-demo" && argc == 3) {
        auto experiment = experiment_demo();
        validate_experiment(*experiment);
        save(argv[2], *experiment, false);
    } else if (command == "experiment-resume" && argc == 5) {
        auto experiment = load<EvolutionExperiment>(argv[2], false);
        advance_experiment(*experiment, number(argv[4], 0, max_generation));
        save(argv[3], *experiment, false);
        for (auto& [name, world] : experiment->worlds) {
            std::cout << name << ":\n";
            display(*world->level, world.get());
        }
    } else if (command == "genome-demo" && argc == 3) {
        auto game = genome_demo();
        save(argv[2], *game, false);
        display(*game->level, game.get());
    } else if (command == "cooperative-self-test" && argc == 2) {
        test_cooperative_colony();
    } else if (command == "cooperative-demo" && argc == 3) {
        auto game = cooperative_demo();
        save(argv[2], *game, false);
        display(*game->level, game.get());
    } else if (command == "dynamic-self-test" && argc == 2) {
        test_dynamic_properties();
    } else if (command == "behavior-test" && argc == 2) {
        test_runtime_behavior();
    } else if (command == "recover" && argc == 4) {
        recover_game(argv[2], argv[3]);
    } else if (command == "behavior-edit" && argc == 6) {
        require(behavior_host, "behavior-edit requires runtime provider");
        auto game = load<Game>(argv[2], false);
        validate(*game);
        const int id = number(argv[4], 1, std::numeric_limits<int>::max());
        auto it = std::find_if(game->creatures.begin(), game->creatures.end(),
                               [id](const auto& c) { return c->id == id; });
        require(it != game->creatures.end() &&
                    dynamic_cast<const CRuntimeDefinedClass*>(&(*it)->class_info()),
                "expected runtime creature ID");
        editor::Session editor;
        editor.select(**it);
        editor.edit("threshold", number(argv[5], 0, 100));
        save(argv[3], *game, false);
    } else if (command == "generate" && (argc == 3 || argc == 4)) {
        generate_files(argv[2], argc == 4
                                    ? static_cast<std::uint32_t>(number(argv[3], 1, 2147483645))
                                    : 20261126u);
    } else if (command == "metadata" && (argc == 3 || argc == 4)) {
        show_metadata(argv[2], argc == 4 ? std::optional<std::string_view>(argv[3]) : std::nullopt);
    } else if (command == "extract-localization" && argc == 4) {
        extract_localization(argv[2], argv[3]);
    } else if (command == "language-pack" && argc == 3) {
        write_language_pack(argv[2]);
    } else if ((command == "export-legacy-level" || command == "import-legacy-level") &&
               argc == 4) {
        const bool importing = command == "import-legacy-level";
        const fs::path legacy_path = importing ? argv[2] : argv[3];
        const auto& legacy_format = legacy_path.extension() == ".bin"    ? format<Binary>()
                                    : legacy_path.extension() == ".wire" ? format<Wire>()
                                                                         : format<LegacyText>();
        if (importing) {
            std::ifstream in(argv[2], std::ios::binary);
            require(bool(in), "cannot open legacy level");
            auto old = decode<Baseline>(in, legacy_format, true, true);
            save(argv[3], *materialize(*old), true);
        } else {
            auto level = load<Level>(argv[2], true);
            validate(*level);
            write_new(argv[3], encode(baseline_from(*level), legacy_format, true, false, true));
        }
    } else if (command == "migrate-legacy-level" && argc == 4) {
        std::ifstream in(argv[2], std::ios::binary);
        require(bool(in), "cannot open legacy level");
        auto old = decode<Baseline>(in, format<LegacyText>(), true);
        save(argv[3], *materialize(*old), true);
    } else if (command == "migrate-legacy-save" && argc == 4) {
        std::ifstream in(argv[2], std::ios::binary);
        require(bool(in), "cannot open legacy save");
        auto c = context();
        c.select(Game::static_class_info(), "legacy_save");
        auto graph = read_graph_strict(in, format<LegacyText>(), c);
        in >> std::ws;
        require(in.peek() == EOF, "trailing legacy data");
        auto* game = dynamic_cast<Game*>(&graph.root());
        require(game, "wrong legacy save root");
        validate(*game);
        save(argv[3], *game, false);
    } else if (command == "self-test" && (argc == 3 || argc == 4)) {
        self_test(argv[2], argc == 4 ? std::optional<fs::path>(argv[3]) : std::nullopt);
    } else if (command == "level" && argc == 4) {
        discover(argv[2]);
        LevelRef reference(levels().find_canonical_id(argv[3]));
        display(*reference->data);
    } else if (command == "tune" && argc == 6) {
        auto level = load<Level>(argv[2], true);
        validate(*level);
        std::string_view property = argv[4];
        // Limit this simple CLI to settings that have native int semantics.
        constexpr std::string_view settings[] = {"grazer_start", "hunter_start", "hunter_limit",
                                                 "ambient_food", "prey_reward",  "mutation_rate"};
        require(std::find(std::begin(settings), std::end(settings), property) != std::end(settings),
                "unknown or unsupported setting");
        editor::Session editor;
        editor.select(*level);
        editor.edit(std::string(property), number(argv[5], 0, max_population));
        validate(*level);
        save(argv[3], *level, true);
    } else if (command == "new" && (argc == 6 || argc == 7)) {
        const auto seed =
            argc == 7 ? std::optional<std::uint32_t>(seed_number(argv[6])) : std::nullopt;
        discover(argv[2]);
        auto game = new_game(argv[3], seed);
        advance(*game, number(argv[5], 0, max_generation));
        save(argv[4], *game, false);
        display(*game->level, game.get());
    } else if (command == "resume" && argc == 5) {
        auto game = load<Game>(argv[2], false);
        advance(*game, number(argv[4], 0, max_generation));
        save(argv[3], *game, false);
        display(*game->level, game.get());
    } else if (command == "inspect" && (argc == 3 || argc == 4)) {
        LanguageSelection language(argc == 4 ? argv[3] : nullptr);
        auto game = load<Game>(argv[2], false);
        validate(*game);
        display(*game->level, game.get());
    } else if (command == "extract-level" && argc == 4) {
        auto game = load<Game>(argv[2], false);
        validate(*game);
        save(argv[3], game->baseline, true);
    } else if (command == "canonical" && argc == 3) {
        auto game = load<Game>(argv[2], false);
        validate(*game);
        std::cout << encode(*game, format<Text>(), false, true);
    } else if (command == "play" && (argc == 3 || argc == 4)) {
        LanguageSelection language(argc == 4 ? argv[3] : nullptr);
        auto game = load<Game>(argv[2], false);
        play(*game);
    } else if (command == "play-new" && (argc == 4 || argc == 5)) {
        const auto seed =
            argc == 5 ? std::optional<std::uint32_t>(seed_number(argv[4])) : std::nullopt;
        discover(argv[2]);
        auto game = new_game(argv[3], seed);
        play(*game);
    } else {
        throw std::invalid_argument(
            "invalid command or argument count; see examples/alife/README.md");
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << "ALife: " << e.what() << '\n';
    return 1;
}
