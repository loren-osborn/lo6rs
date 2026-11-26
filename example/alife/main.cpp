// Small deterministic ALife application. All persistent state is reflected.
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/filesystem_catalog.hpp>
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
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

struct Terrain : CObject {
    int x = 0, y = 0;
    virtual char glyph() const { return '?'; }
    virtual int effect() const { return 0; }
    virtual bool solid() const { return false; }
    LO6RS_DECLARE_CLASS(Terrain, CObject);
};
struct Wall : Terrain {
    bool solid() const override { return true; }
    char glyph() const override { return '#'; }
    LO6RS_DECLARE_CLASS(Wall, Terrain);
};
struct Food : Terrain {
    int nutrition = 9;
    int effect() const override { return nutrition; }
    char glyph() const override { return '+'; }
    LO6RS_DECLARE_CLASS(Food, Terrain);
};
struct Hazard : Terrain {
    int damage = 5;
    int effect() const override { return -damage; }
    char glyph() const override { return '!'; }
    LO6RS_DECLARE_CLASS(Hazard, Terrain);
};
struct Spring : Terrain {
    int healing = 3;
    int effect() const override { return healing; }
    char glyph() const override { return '~'; }
    LO6RS_DECLARE_CLASS(Spring, Terrain);
};
struct Level : CObject {
    std::string title;
    int width = 32, height = 20;
    int grazer_start = 45, hunter_start = 9, hunter_limit = 18;
    int grazer_cost = 1, hunter_cost = 2;
    int grazer_birth = 32, hunter_birth = 45;
    int ambient_food = 2, prey_reward = 23;
    int mutation_rate = 8;
    std::uint32_t seed = 1;
    std::vector<std::shared_ptr<Terrain>> terrain;
    LO6RS_DECLARE_CLASS(Level, CObject);
};
struct LevelAsset {
    std::shared_ptr<const Level> data;
    std::uint64_t fingerprint;
};
struct LevelTag { using dependencies = Dependencies<>; };
using Levels = StaticResourceList<LevelAsset, LevelTag>;
Levels& levels() {
    static Levels catalog({"alife.levels", "ALife levels"});
    return catalog;
}
using LevelRef = ResourceIndex<levels, true>;
struct Creature : CObject {
    int id = 0, x = 0, y = 0, energy = 20, age = 0;
    int thrift = 0; // Heritable trait: lowers metabolism by one when positive.
    virtual char glyph() const { return '?'; }
    LO6RS_DECLARE_CLASS(Creature, CObject);
};
struct Grazer : Creature {
    char glyph() const override { return 'g'; }
    LO6RS_DECLARE_CLASS(Grazer, Creature);
};
struct Hunter : Creature {
    char glyph() const override { return 'H'; }
    LO6RS_DECLARE_CLASS(Hunter, Creature);
};
struct Game : CObject {
    LevelRef level;
    std::uint64_t level_fingerprint = 0;
    int generation = 0, next_id = 1;
    std::uint32_t rng = 1;
    std::vector<std::shared_ptr<Creature>> creatures;
    std::weak_ptr<Creature> tracked;
    void set_level(int index) { LO6RS_SET_RESOURCE(level, index); }
    LO6RS_DECLARE_CLASS(Game, CObject);
};
} // namespace alife

using namespace lo6rs;
LO6RS_DEFINE_UNKNOWN_OBJECT(alife::Terrain, UnknownALifeTerrain, "Unknown ALife terrain")
LO6RS_DEFINE_UNKNOWN_OBJECT(alife::Creature, UnknownALifeCreature, "Unknown ALife creature")
LO6RS_BEGIN_CLASS(alife::Terrain, "ALife terrain")
    LO6RS_PROPERTY(x, "X", integer_type<int>(0, 63));
    LO6RS_PROPERTY(y, "Y", integer_type<int>(0, 63));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Wall, "Wall") LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Food, "Food patch")
    LO6RS_PROPERTY(nutrition, "Nutrition", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Hazard, "Hazard")
    LO6RS_PROPERTY(damage, "Damage", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Spring, "Spring")
    LO6RS_PROPERTY(healing, "Healing", integer_type<int>(1, 30));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Level, "ALife level")
    LO6RS_PROPERTY(title, "Title", string_type());
    LO6RS_PROPERTY(width, "Width", integer_type<int>(8, 64));
    LO6RS_PROPERTY(height, "Height", integer_type<int>(8, 64));
    LO6RS_PROPERTY(grazer_start, "Initial grazers", integer_type<int>(0, alife::max_population));
    LO6RS_PROPERTY(hunter_start, "Initial hunters", integer_type<int>(0, alife::max_population));
    LO6RS_PROPERTY(hunter_limit, "Hunter population limit", integer_type<int>(0, alife::max_population));
    LO6RS_PROPERTY(grazer_cost, "Grazer metabolism", integer_type<int>(1, 20));
    LO6RS_PROPERTY(hunter_cost, "Hunter metabolism", integer_type<int>(1, 20));
    LO6RS_PROPERTY(grazer_birth, "Grazer reproduction threshold", integer_type<int>(12, 80));
    LO6RS_PROPERTY(hunter_birth, "Hunter reproduction threshold", integer_type<int>(12, 80));
    LO6RS_PROPERTY(ambient_food, "Ambient food", integer_type<int>(0, 8));
    LO6RS_PROPERTY(prey_reward, "Prey energy", integer_type<int>(1, 50));
    LO6RS_PROPERTY(mutation_rate, "Mutation percent", integer_type<int>(0, 100));
    LO6RS_PROPERTY(seed, "Seed", integer_type<std::uint32_t>(1));
    LO6RS_PROPERTY(terrain, "Terrain", sequence_type<std::shared_ptr<alife::Terrain>>(shared_object_type<alife::Terrain>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Creature, "ALife creature")
    LO6RS_PROPERTY(id, "ID", integer_type<int>(1));
    LO6RS_PROPERTY(x, "X", integer_type<int>(0, 63));
    LO6RS_PROPERTY(y, "Y", integer_type<int>(0, 63));
    LO6RS_PROPERTY(energy, "Energy", integer_type<int>(1, 100));
    LO6RS_PROPERTY(age, "Age", integer_type<int>(0, alife::max_generation));
    LO6RS_PROPERTY(thrift, "Thrift", integer_type<int>(-1, 1));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Grazer, "Grazer") LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Hunter, "Hunter") LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(alife::Game, "ALife save")
    LO6RS_RESOURCE_PROPERTY(level, "Level");
    LO6RS_PROPERTY(level_fingerprint, "Level fingerprint", integer_type<std::uint64_t>());
    LO6RS_PROPERTY(generation, "Generation", integer_type<int>(0, alife::max_generation));
    LO6RS_PROPERTY(next_id, "Next ID", integer_type<int>(1));
    LO6RS_PROPERTY(rng, "Random state", integer_type<std::uint32_t>(1));
    LO6RS_PROPERTY(creatures, "Creatures", sequence_type<std::shared_ptr<alife::Creature>>(shared_object_type<alife::Creature>()));
    LO6RS_PROPERTY(tracked, "Tracked creature", weak_object_type<alife::Creature>());
LO6RS_END_CLASS()

namespace alife {
void require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}
// Explicit PRNG: no implementation-dependent standard distributions or hidden
// state. Unsigned arithmetic and modulo define the reproducible demo sequence.
int random(std::uint32_t& state, int limit) {
    require(state != 0 && limit > 0, "invalid random state or bound");
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return static_cast<int>(state % static_cast<std::uint32_t>(limit));
}
Context context(bool level) {
    Context c;
    c.max_collection = 8192;
    c.max_graph_bytes = 8u << 20;
    c.allow_graph_class = [level](const CClassInfo& t) {
        if (level) return &t == &Level::static_class_info() || &t == &Wall::static_class_info() ||
            &t == &Food::static_class_info() || &t == &Hazard::static_class_info() || &t == &Spring::static_class_info();
        return &t == &Game::static_class_info() || &t == &Grazer::static_class_info() || &t == &Hunter::static_class_info();
    };
    return c;
}
const Format& file_format(const fs::path& path) {
    if (path.extension() == ".bin") return format<Binary>();
    if (path.extension() == ".wire") return format<Wire>();
    return format<Text>();
}
std::string encode(const CObject& object, const Format& f, bool level) {
    std::ostringstream out(std::ios::binary);
    write_graph(out, object, f, context(level));
    return out.str();
}
template<class T> std::shared_ptr<T> decode(std::istream& in, const Format& f, bool level) {
    auto graph = read_graph(in, f, context(level));
    if (&f == &format<Text>()) in >> std::ws;
    require(in.peek() == EOF, "trailing file data");
    auto root = std::dynamic_pointer_cast<T>(graph.shared_root());
    require(root != nullptr, "wrong document root");
    // No borrowed raw pointers in ALife; keep the root, not ObjectGraph's
    // additional ownership of every node. Dead creatures can then expire.
    return root;
}
template<class T> std::shared_ptr<T> load(const fs::path& path, bool level) {
    std::ifstream in(path, std::ios::binary);
    require(bool(in), "cannot open input: " + path.string());
    return decode<T>(in, file_format(path), level);
}
void save(const fs::path& path, const CObject& object, bool level) {
    auto bytes = encode(object, file_format(path), level);
    // Never overwrite even an earlier save or a baseline level. This demo
    // intentionally uses new output paths instead of atomic replacement.
    require(!fs::exists(path) && !fs::is_symlink(path), "output already exists: " + path.string());
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    require(bool(out), "cannot write output: " + path.string());
}
int cell(const Level& level, int x, int y) { return y * level.width + x; }
bool inside(const Level& level, int x, int y) {
    return x >= 0 && x < level.width && y >= 0 && y < level.height;
}
using Grid = std::vector<const Terrain*>;
Grid grid(const Level& level) {
    require(level.width >= 8 && level.width <= 64 && level.height >= 8 && level.height <= 64,
        "invalid level dimensions");
    Grid result(static_cast<std::size_t>(level.width * level.height));
    for (const auto& t : level.terrain) {
        require(t && inside(level, t->x, t->y), "invalid terrain coordinate");
        auto& slot = result[cell(level, t->x, t->y)];
        require(!slot, "duplicate terrain cell");
        slot = t.get();
    }
    return result;
}
bool open(const Grid& terrain, int index) { return !terrain[index] || !terrain[index]->solid(); }
void validate(const Level& level) {
    auto terrain = grid(level);
    int capacity = 0;
    for (int i = 0; i < static_cast<int>(terrain.size()); ++i) capacity += open(terrain, i);
    require(!level.title.empty() && level.seed != 0 && level.grazer_start >= 0 && level.hunter_start >= 0 &&
        level.hunter_start <= level.hunter_limit && level.grazer_start + level.hunter_start <= std::min(capacity, max_population), "invalid initial population or level settings");
}
std::uint64_t fingerprint(const Level& level) {
    // FNV-1a over canonical binary reflection data. Detects accidentally
    // modified baselines; not a cryptographic authenticity guarantee.
    std::uint64_t hash = 14695981039346656037ull;
    for (unsigned char byte : encode(level, format<Binary>(), true)) {
        hash ^= byte;
        hash *= 1099511628211ull;
    }
    return hash;
}
void discover(const fs::path& directory) {
    discover_directory(levels(), directory,
        [](const fs::path& path) -> std::optional<Name> {
            if (path.extension() != ".level") return {};
            auto name = path.filename().generic_string();
            return Name{name, name};
        },
        [](const fs::path& path) {
            auto level = load<Level>(path, true);
            validate(*level);
            return std::make_unique<LevelAsset>(LevelAsset{level, fingerprint(*level)});
        });
    levels().seal();
}
template<class T> std::shared_ptr<T> place(Level& level, int x, int y) {
    auto t = memory::make_shared<T>();
    t->x = x;
    t->y = y;
    level.terrain.push_back(t);
    return t;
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
    level->hunter_cost = 1;
    // Alternating openings in vertical walls make a connected maze.
    for (int x = 0; x < level->width; ++x) {
        if (x == 0 || x == level->width - 1) {
            for (int y = 0; y < level->height; ++y) place<Wall>(*level, x, y);
        } else {
            place<Wall>(*level, x, 0);
            place<Wall>(*level, x, level->height - 1);
            if (kind == 0 && x % 5 == 0) {
                int gap = (x / 5 % 2 ? 2 : level->height - 5) + random(rng, 2);
                for (int y = 1; y < level->height - 1; ++y)
                    if (y < gap || y >= gap + 3) place<Wall>(*level, x, y);
            }
        }
    }
    auto terrain = grid(*level);
    for (int y = 1; y < level->height - 1; ++y) {
        for (int x = 1; x < level->width - 1; ++x) {
            if (terrain[cell(*level, x, y)]) continue;
            int roll = random(rng, 100);
            if (roll < (kind == 1 ? 30 : 19)) place<Food>(*level, x, y)->nutrition = 5 + random(rng, 10);
            else if (roll < (kind == 2 ? 42 : 34)) place<Hazard>(*level, x, y)->damage = 2 + random(rng, 6);
            else if (roll < (kind == 2 ? 60 : 40)) place<Spring>(*level, x, y)->healing = 2 + random(rng, 5);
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
std::shared_ptr<Creature> create(bool hunter) {
    if (hunter) return memory::make_shared<Hunter>();
    return memory::make_shared<Grazer>();
}
bool hunter(const Creature& creature) { return dynamic_cast<const Hunter*>(&creature) != nullptr; }
std::shared_ptr<Game> new_game(std::string_view name) {
    auto game = memory::make_shared<Game>();
    game->set_level(levels().find_id(name));
    const auto& asset = *game->level;
    const auto& level = *asset.data;
    game->level_fingerprint = asset.fingerprint;
    game->rng = level.seed;
    auto terrain = grid(level);
    std::vector<int> free;
    for (int i = 0; i < static_cast<int>(terrain.size()); ++i) if (open(terrain, i)) free.push_back(i);
    for (int i = 0; i < level.grazer_start + level.hunter_start; ++i) {
        auto c = create(i >= level.grazer_start);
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
    if (!game->creatures.empty()) game->tracked = game->creatures.front();
    return game;
}
void validate(const Game& game) {
    require(bool(game.level), "save has no level");
    const auto& asset = *game.level;
    require(game.level_fingerprint == asset.fingerprint, "baseline level fingerprint mismatch");
    const auto& level = *asset.data;
    auto terrain = grid(level);
    require(game.rng != 0 && game.generation >= 0 && game.generation <= max_generation &&
        game.next_id > 0 && game.creatures.size() <= max_population, "invalid game settings");
    std::unordered_set<int> ids, positions;
    auto tracked = game.tracked.lock();
    bool found = !tracked;
    int hunters = 0;
    for (const auto& c : game.creatures) {
        require(c && c->id > 0 && c->id < game.next_id && c->energy > 0 && c->energy <= 100 &&
            c->age >= 0 && c->age <= game.generation && c->thrift >= -1 && c->thrift <= 1 &&
            inside(level, c->x, c->y), "invalid creature");
        int p = cell(level, c->x, c->y);
        require(open(terrain, p) && ids.insert(c->id).second && positions.insert(p).second,
            "duplicate or blocked creature");
        if (c == tracked) found = true;
        if (hunter(*c)) ++hunters;
    }
    require(found, "tracked creature not in population");
    require(hunters <= level.hunter_limit, "hunter population exceeds level limit");
}
// Sequential turns with a deterministic randomized direction tie-break.
// Newborns act next generation; dead creatures are removed after this turn.
void step(Game& game, const Level& level, const Grid& terrain) {
    std::vector<Creature*> occupied(terrain.size());
    for (auto& c : game.creatures) occupied[cell(level, c->x, c->y)] = c.get();
    auto initial = game.creatures.size();
    std::size_t live = initial;
    int hunters = static_cast<int>(std::count_if(game.creatures.begin(), game.creatures.end(),
        [](const auto& c) { return hunter(*c); }));
    constexpr int dx[] = {0, 1, 0, -1, 0};
    constexpr int dy[] = {0, 0, 1, 0, -1};
    for (std::size_t i = 0; i < initial; ++i) {
        auto c = game.creatures[i]; // vector may grow
        if (c->energy <= 0) continue;
        bool h = hunter(*c);
        int old = cell(level, c->x, c->y), best = old, best_score = -10000;
        int rotation = random(game.rng, 5);
        for (int j = 0; j < 5; ++j) {
            int d = (j + rotation) % 5, x = c->x + dx[d], y = c->y + dy[d];
            if (!inside(level, x, y)) continue;
            int p = cell(level, x, y);
            if (!open(terrain, p)) continue;
            auto other = occupied[p];
            // Food patches shelter grazers from predation. Hunters may
            // cross an unoccupied patch but cannot attack a grazer there.
            bool prey = other && other != c.get() && h && !hunter(*other) &&
                !dynamic_cast<const Food*>(terrain[p]);
            if (other && other != c.get() && !prey) continue;
            int effect = terrain[p] ? terrain[p]->effect() : 0;
            if (h && dynamic_cast<const Food*>(terrain[p])) effect = 0;
            // Small exploration term avoids completely stationary agents.
            int score = effect + (prey ? 20 : 0) + random(game.rng, 13) - (p == old ? 2 : 0);
            if (score > best_score) { best = p; best_score = score; }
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
        if (h && dynamic_cast<const Food*>(t)) effect = 0;
        c->energy = std::min(100, c->energy + effect + (h ? 0 : level.ambient_food) -
            std::max(1, (h ? level.hunter_cost : level.grazer_cost) - c->thrift));
        ++c->age;
        // Finite lifespan ensures turnover, including in abundant environments.
        if (c->age >= (h ? 85 : 65)) c->energy = 0;
        if (c->energy <= 0) {
            --live;
            if (h) --hunters;
            continue;
        }
        occupied[best] = c.get();
        if (c->energy < (h ? level.hunter_birth : level.grazer_birth) || live >= max_population ||
            (h && hunters >= level.hunter_limit)) continue;
        int start = random(game.rng, 4);
        for (int j = 0; j < 4; ++j) {
            int d = 1 + (j + start) % 4, x = c->x + dx[d], y = c->y + dy[d];
            if (!inside(level, x, y)) continue;
            int p = cell(level, x, y);
            if (!open(terrain, p) || occupied[p]) continue;
            auto child = create(h);
            require(game.next_id < std::numeric_limits<int>::max(), "creature ID exhausted");
            child->id = game.next_id++;
            child->x = x;
            child->y = y;
            child->energy = c->energy / 2;
            c->energy -= child->energy;
            child->thrift = c->thrift;
            if (random(game.rng, 100) < level.mutation_rate) child->thrift = random(game.rng, 3) - 1;
            game.creatures.push_back(child);
            occupied[p] = child.get();
            ++live;
            if (h) ++hunters;
            break;
        }
    }
    std::erase_if(game.creatures, [](const auto& c) { return c->energy <= 0; });
    if (game.tracked.expired() && !game.creatures.empty()) game.tracked = game.creatures.front();
    ++game.generation;
}
void advance(Game& game, int count) {
    validate(game);
    require(count >= 0 && count <= max_generation - game.generation, "invalid generation count");
    const auto& level = *game.level->data;
    const auto terrain = grid(level);
    for (int i = 0; i < count; ++i) step(game, level, terrain);
    validate(game);
}
void display(const Level& level, const Game* game = nullptr) {
    auto terrain = grid(level);
    std::string cells(terrain.size(), '.');
    for (std::size_t i = 0; i < terrain.size(); ++i) if (terrain[i]) cells[i] = terrain[i]->glyph();
    int grazers = 0, hunters = 0;
    if (game) for (const auto& c : game->creatures) {
        cells[cell(level, c->x, c->y)] = c->glyph();
        (hunter(*c) ? hunters : grazers)++;
    }
    std::cout << level.title;
    if (game) std::cout << " generation=" << game->generation << " grazers=" << grazers << " hunters=" << hunters
        << " births=" << game->next_id - 1 - level.grazer_start - level.hunter_start << " rng=" << game->rng;
    std::cout << '\n';
    for (int y = 0; y < level.height; ++y) std::cout << cells.substr(y * level.width, level.width) << '\n';
}
int number(std::string_view value, int min, int max) {
    int result = 0;
    auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), result);
    require(error == std::errc{} && end == value.data() + value.size() && result >= min && result <= max,
        "invalid integer argument");
    return result;
}
// Small controlled environments supplement the long replay acceptance tests.
// They deliberately call the kernel without a catalog to isolate its rules.
void test_mechanics() {
    auto confined = [](Level& level, int first, int last) {
        level.width = level.height = 8;
        level.ambient_food = 0;
        level.grazer_birth = level.hunter_birth = 80;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                if (y != 3 || x < first || x > last) place<Wall>(level, x, y);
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
            game.creatures.front()->y == 3 && game.generation == 1, "food or wall behavior");
    }
    {
        Level level;
        confined(level, 3, 3);
        place<Hazard>(level, 3, 3)->damage = 9;
        Game game;
        spawn(game, false, 3, 7);
        game.tracked = game.creatures.front();
        step(game, level, grid(level));
        require(game.creatures.empty() && game.tracked.expired(), "hazard or weak lifetime behavior");
    }
    {
        Level level;
        confined(level, 3, 3);
        place<Spring>(level, 3, 3)->healing = 6;
        Game game;
        spawn(game, true, 3, 20);
        step(game, level, grid(level));
        require(game.creatures.front()->energy == 24, "spring behavior");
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
            game.creatures.front()->energy == 18, "dead prey consumed twice");
    }
    {
        Level level;
        confined(level, 2, 3);
        place<Food>(level, 3, 3);
        Game game;
        spawn(game, true, 2, 20);
        spawn(game, false, 3, 20);
        step(game, level, grid(level));
        require(game.creatures.size() == 2 && game.creatures.front()->x == 2, "food refuge behavior");
    }
    {
        Level level;
        confined(level, 2, 3);
        level.grazer_birth = 12;
        Game game;
        spawn(game, false, 2, 30);
        step(game, level, grid(level));
        require(game.creatures.size() == 2 && game.creatures.back()->age == 0 &&
            game.creatures[0]->energy + game.creatures[1]->energy == 29 &&
            game.creatures[0]->x != game.creatures[1]->x, "birth or turn ordering behavior");
    }
}
void self_test(const fs::path& directory) {
    test_mechanics();
    discover(directory);
    for (const auto* name : filenames) {
        auto index = levels().find_id(name);
        require(!levels().resident(index), "level should start unloaded");
        {
            LevelRef reference(index);
            require(!levels().resident(index) && levels().count(index) == 1, "retaining loaded the level");
            const auto& original = *reference->data;
            auto initial = fingerprint(original);
            require(levels().resident(index), "dereference did not load");
            // Round-trip each baseline through every configured illustrative codec.
            for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
                auto bytes = encode(original, *f, true);
                std::istringstream in(bytes, std::ios::binary);
                auto copy = decode<Level>(in, *f, true);
                validate(*copy);
                require(fingerprint(*copy) == initial && encode(*copy, *f, true) == bytes, "level round trip differs");
                editor::Session editor;
                editor.select(*copy);
                auto previous = copy->mutation_rate;
                editor.edit("mutation_rate", previous + 1);
                require(copy->mutation_rate == previous + 1, "reflection edit failed");
                editor.undo();
                require(fingerprint(*copy) == initial, "undo failed");
                editor.redo();
                require(copy->mutation_rate == previous + 1, "redo failed");
            }
            auto game = new_game(name);
            require(levels().count(index) == 2 && levels().purge() == 0, "retained level was purged");
            // A weak reference to a live object must resolve to the exact
            // shared object from the population, not a duplicate allocation.
            auto before = encode(*game, format<Text>(), false);
            std::istringstream initial_stream(before);
            auto initial_copy = decode<Game>(initial_stream, format<Text>(), false);
            validate(*initial_copy);
            require(initial_copy->tracked.lock() == initial_copy->creatures.front(), "weak identity lost");
            initial_copy.reset();
            advance(*game, 400);
            auto check_ecology = [&] {
                require(std::any_of(game->creatures.begin(), game->creatures.end(), [](const auto& c) { return hunter(*c); }) &&
                    std::any_of(game->creatures.begin(), game->creatures.end(), [](const auto& c) { return !hunter(*c); }) &&
                    game->next_id > original.grazer_start + original.hunter_start + 1,
                    "sample ecology did not sustain both species and reproduce");
            };
            check_ecology();
            auto at400 = encode(*game, format<Binary>(), false);
            advance(*game, 100);
            check_ecology();
            const auto expected = encode(*game, format<Binary>(), false);
            for (auto f : {&format<Text>(), &format<Binary>(), &format<Wire>()}) {
                std::istringstream snapshot(at400, std::ios::binary);
                auto checkpoint = decode<Game>(snapshot, format<Binary>(), false);
                auto bytes = encode(*checkpoint, *f, false);
                std::istringstream in(bytes, std::ios::binary);
                auto resumed = decode<Game>(in, *f, false);
                validate(*resumed);
                require(encode(*resumed, *f, false) == bytes, "save round trip differs");
                advance(*resumed, 100);
                require(encode(*resumed, format<Binary>(), false) == expected, "resumed simulation diverged");
            }
            require(fingerprint(original) == initial, "simulation changed level");
            display(original, game.get());
        }
        require(levels().count(index) == 0 && levels().purge() == 1 && !levels().resident(index), "unused level was not purged");
    }
    std::cout << "ALife reflection, retention and deterministic replay PASS\n";
}
} // namespace alife

int main(int argc, char** argv) try {
    using namespace alife;
    if (argc < 2) throw std::invalid_argument("expected command; see example/alife/README.md");
    std::string_view command = argv[1];
    if (command == "generate" && (argc == 3 || argc == 4)) {
        generate_files(argv[2], argc == 4 ? static_cast<std::uint32_t>(number(argv[3], 1, 2147483645)) : 20261126u);
    } else if (command == "self-test" && argc == 3) {
        self_test(argv[2]);
    } else if (command == "level" && argc == 4) {
        discover(argv[2]);
        LevelRef reference(levels().find_id(argv[3]));
        display(*reference->data);
    } else if (command == "tune" && argc == 6) {
        auto level = load<Level>(argv[2], true);
        validate(*level);
        std::string_view property = argv[4];
        // Limit this simple CLI to settings that have native int semantics.
        constexpr std::string_view settings[] = {"grazer_start", "hunter_start", "hunter_limit",
            "grazer_cost", "hunter_cost", "grazer_birth", "hunter_birth", "ambient_food",
            "prey_reward", "mutation_rate"};
        require(std::find(std::begin(settings), std::end(settings), property) != std::end(settings),
            "unknown or unsupported setting");
        editor::Session editor;
        editor.select(*level);
        editor.edit(std::string(property), number(argv[5], 0, max_population));
        validate(*level);
        save(argv[3], *level, true);
    } else if (command == "new" && argc == 6) {
        discover(argv[2]);
        auto game = new_game(argv[3]);
        advance(*game, number(argv[5], 0, max_generation));
        save(argv[4], *game, false);
        display(*game->level->data, game.get());
    } else if (command == "resume" && argc == 6) {
        discover(argv[2]);
        auto game = load<Game>(argv[3], false);
        advance(*game, number(argv[5], 0, max_generation));
        save(argv[4], *game, false);
        display(*game->level->data, game.get());
    } else if (command == "inspect" && argc == 4) {
        discover(argv[2]);
        auto game = load<Game>(argv[3], false);
        validate(*game);
        display(*game->level->data, game.get());
    } else {
        throw std::invalid_argument("invalid command or argument count; see example/alife/README.md");
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << "ALife: " << e.what() << '\n';
    return 1;
}
