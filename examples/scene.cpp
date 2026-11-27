// A file-backed scene editor, not a Velocity file-format implementation.
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/filesystem_catalog.hpp>
#include <charconv>
#include <fstream>
#include <iostream>

namespace scene {
using namespace lo6rs;
using namespace lo6rs::resources;

struct Point {
    int x = 0, y = 0;
    bool operator==(const Point&) const = default;
};
struct AssetTag {
    using dependencies = Dependencies<>;
};
using Assets = StaticResourceList<std::string, AssetTag>;
Assets& assets() {
    static Assets list({"scene.assets", "Scene assets"});
    return list;
}
using AssetRef = ResourceIndex<assets, true>;
struct Actor : CObject {
    std::string label;
    Point position;
    std::vector<std::optional<Point>> waypoints;
    AssetRef asset;
    void set_asset(int index) {
        LO6RS_SET_RESOURCE(asset, index);
    }
    LO6RS_DECLARE_CLASS(Actor, CObject);
};
struct Scene : CObject {
    std::vector<std::shared_ptr<Actor>> actors;
    std::weak_ptr<Actor> focus;
    LO6RS_DECLARE_CLASS(Scene, CObject);
};
} // namespace scene

namespace lo6rs::serialization {
template <class F> struct Codec<scene::Point, F> {
    static void write(std::ostream& out, const scene::Point& point, const Context& context) {
        Codec<std::array<int, 2>, F>::write(out, {point.x, point.y}, context);
    }
    static scene::Point read(std::istream& in, const Context& context) {
        auto coordinates = Codec<std::array<int, 2>, F>::read(in, context);
        return {coordinates[0], coordinates[1]};
    }
};
} // namespace lo6rs::serialization

using namespace lo6rs;
using namespace lo6rs::serialization;
LO6RS_DEFINE_UNKNOWN_OBJECT(scene::Actor, UnknownSceneActor, "Unknown Scene Actor")
LO6RS_BEGIN_CLASS(scene::Actor, "Scene Actor")
LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_PROPERTY(position, "Position", value_type<scene::Point>());
LO6RS_PROPERTY(
    waypoints, "Waypoints",
    sequence_type<std::optional<scene::Point>>(optional_type(value_type<scene::Point>())));
LO6RS_RESOURCE_PROPERTY(asset, "Asset");
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(scene::Scene, "Scene")
LO6RS_PROPERTY(actors, "Actors",
               sequence_type<std::shared_ptr<scene::Actor>>(shared_object_type<scene::Actor>()));
LO6RS_PROPERTY(focus, "Focus", weak_object_type<scene::Actor>());
LO6RS_END_CLASS()

namespace scene {
void discover(const std::filesystem::path& directory) {
    discover_directory(
        assets(), directory,
        [](const std::filesystem::path& relative) -> std::optional<Name> {
            if (relative.extension() != ".asset")
                return {};
            auto key = relative.generic_string();
            return Name{key, key};
        },
        [](const std::filesystem::path& path) {
            std::ifstream in(path);
            std::string text;
            if (!std::getline(in, text) || text.empty())
                throw std::runtime_error("invalid asset: " + path.string());
            return std::make_unique<std::string>(std::move(text));
        });
    assets().seal();
}
Context scene_context() {
    Context context;
    context.unknown_fields = UnknownFieldPolicy::preserve;
    context.unknown_classes = UnknownClassPolicy::preserve;
    context.allow_graph_class = [](const CClassInfo& type) {
        return &type == &Scene::static_class_info() || type.is_a(Actor::static_class_info());
    };
    context.allow_unknown_graph_class = [](std::string_view, const CClassInfo& base) {
        return &base == &Actor::static_class_info();
    };
    return context;
}
int coordinate(std::string_view text) {
    int result;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), result);
    if (error != std::errc{} || end != text.data() + text.size())
        throw std::invalid_argument("coordinate must be an integer");
    return result;
}
// Command-specific backend and property override. The edit itself goes through
// the same session and undo machinery as a GUI editor.
struct MoveBackend : editor::Backend {
    Point destination;
    explicit MoveBackend(Point p) : destination(p) {}
    void present(editor::Session&) override {}
};
void move_actor(Actor& actor, Point destination) {
    MoveBackend backend(destination);
    editor::EditorRegistry registry;
    registry.property_for<MoveBackend>(
        Actor::static_class_info().property("position"),
        [](editor::Session& session, editor::Backend& ui, const CProperty& property) {
            session.edit(property.name().programmatic, static_cast<MoveBackend&>(ui).destination);
            return true;
        });
    editor::Session session(&backend, &registry);
    session.select(actor);
    if (!session.edit_interactively("position"))
        throw std::logic_error("move declined");
}
void save(const std::filesystem::path& path, const auto& graph, const Context& context) {
    // Serialize before opening the destination, so a codec failure cannot
    // truncate it. I/O failure is still not an atomic filesystem replacement.
    std::ostringstream staged;
    write_graph(staged, graph, format<Text>(), context);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << staged.str();
    out.close();
    if (!out)
        throw std::runtime_error("cannot write scene: " + path.string());
}
void report(const Scene& scene) {
    auto focus = scene.focus.lock();
    std::cout << "actors=" << scene.actors.size() << '\n';
    for (const auto& actor : scene.actors) {
        if (!actor)
            throw std::runtime_error("null actor in scene");
        std::cout << actor->label << " position=" << actor->position.x << ',' << actor->position.y
                  << " waypoints=" << actor->waypoints.size() << " focused=" << (actor == focus)
                  << " generic=" << actor->generic_properties().size();
        if (actor->asset) {
            std::cout << " asset=" << actor->asset.name().programmatic
                      << " resident-before=" << assets().resident(actor->asset.index())
                      << " payload=" << *actor->asset;
        }
        std::cout << '\n';
    }
}
} // namespace scene

int main(int argc, char** argv) try {
    using namespace scene;
    if (argc < 4)
        throw std::invalid_argument("usage: lo6rs_scene_tool new ASSETS OUTPUT ASSET | inspect "
                                    "ASSETS INPUT | move ASSETS INPUT OUTPUT X Y");
    std::string_view command = argv[1];
    if (!((command == "new" && argc == 5) || (command == "inspect" && argc == 4) ||
          (command == "move" && argc == 7)))
        throw std::invalid_argument("invalid command or arguments");
    discover(argv[2]);
    auto context = scene_context();
    if (command == "new") {
        Scene document;
        auto actor = std::make_shared<Actor>();
        actor->label = "Scout";
        actor->waypoints = {Point{2, 3}, std::nullopt, Point{5, 8}};
        actor->set_asset(assets().find_id(argv[4]));
        document.actors = {actor, actor};
        document.focus = actor;
        save(argv[3], document, context);
    } else {
        std::ifstream in(argv[3], std::ios::binary);
        auto graph = read_graph(in, format<Text>(), context);
        in >> std::ws;
        if (in.peek() != EOF)
            throw Error("trailing scene data");
        auto& document = dynamic_cast<Scene&>(graph.root());
        if (command == "inspect")
            report(document);
        else {
            auto actor = document.focus.lock();
            if (!actor)
                throw std::runtime_error("no focused actor");
            move_actor(*actor, {coordinate(argv[5]), coordinate(argv[6])});
            save(argv[4], graph, context); // Preserve opaque nodes and their identity order.
        }
    }
    auto purged = assets().purge();
    std::cout << "purged=" << purged << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
