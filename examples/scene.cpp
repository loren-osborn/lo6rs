// A file-backed scene editor, not a Velocity file-format implementation.
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/filesystem_catalog.hpp>
#include <charconv>
#include <fstream>
#include <iostream>

namespace scene {
using namespace lo6rs;
using namespace lo6rs::resources;

struct CPoint {
    int x = 0, y = 0;
    bool operator==(const CPoint&) const = default;
};
struct CAssetTag {
    using dependencies = CDependencies<>;
};
using Assets = StaticResourceList<std::string, CAssetTag>;
Assets& assets() {
    static Assets list({"scene.assets", "Scene assets"});
    return list;
}
using AssetRef = CResourceIndex<assets, true>;
struct CActor : CObject {
    std::string label;
    CPoint position;
    std::vector<std::optional<CPoint>> waypoints;
    AssetRef asset;
    void set_asset(int index) {
        LO6RS_SET_RESOURCE(asset, index);
    }
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
struct CScene : CObject {
    std::vector<std::shared_ptr<CActor>> actors;
    std::weak_ptr<CActor> focus;
    LO6RS_DECLARE_CLASS(CScene, CObject);
};
} // namespace scene

namespace lo6rs::serialization {
template <class F> struct CCodec<scene::CPoint, F> {
    static void write(std::ostream& out, const scene::CPoint& point, const CContext& context) {
        CCodec<std::array<int, 2>, F>::write(out, {point.x, point.y}, context);
    }
    static scene::CPoint read(std::istream& in, const CContext& context) {
        auto coordinates = CCodec<std::array<int, 2>, F>::read(in, context);
        return {coordinates[0], coordinates[1]};
    }
};
} // namespace lo6rs::serialization

using namespace lo6rs;
using namespace lo6rs::serialization;
LO6RS_BEGIN_CLASS_NAMED(scene::CActor, "scene::Actor", "Scene Actor")
LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_PROPERTY(position, "Position", value_type<scene::CPoint>());
LO6RS_PROPERTY(
    waypoints, "Waypoints",
    sequence_type<std::optional<scene::CPoint>>(optional_type(value_type<scene::CPoint>())));
LO6RS_RESOURCE_PROPERTY(asset, "Asset");
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(scene::CScene, "scene::Scene", "Scene")
LO6RS_PROPERTY(actors, "Actors",
               sequence_type<std::shared_ptr<scene::CActor>>(shared_object_type<scene::CActor>()));
LO6RS_PROPERTY(focus, "Focus", weak_object_type<scene::CActor>());
LO6RS_END_CLASS()

namespace scene {
void discover(const std::filesystem::path& directory) {
    discover_directory(
        assets(), directory,
        [](const std::filesystem::path& relative) -> std::optional<std::string> {
            if (relative.extension() != ".asset")
                return {};
            auto key = relative.generic_string();
            return key;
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
CContext scene_context() {
    CContext context;
    context.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    context.m_unknownClasses = UnknownClassPolicy::PRESERVE;
    context.m_allowGraphClass = [](const CClassInfo& type) {
        return &type == &CScene::staticClassInfo() || type.isA(CActor::staticClassInfo());
    };
    context.m_allowUnknownGraphClass = [](std::string_view, const CClassInfo& base) {
        return &base == &CActor::staticClassInfo();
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
struct CMoveBackend : editor::CBackend {
    CPoint destination;
    explicit CMoveBackend(CPoint p) : destination(p) {}
    void present(editor::CSession&) override {}
};
void move_actor(CActor& actor, CPoint destination) {
    CMoveBackend backend(destination);
    editor::CEditorRegistry registry;
    registry.property_for<CMoveBackend>(
        CActor::staticClassInfo().property("position"),
        [](editor::CSession& session, editor::CBackend& ui, const CProperty& property) {
            session.edit(property.name().m_programmatic, static_cast<CMoveBackend&>(ui).destination);
            return true;
        });
    editor::CSession session(&backend, &registry);
    session.select(actor);
    if (!session.editInteractively("position"))
        throw std::logic_error("move declined");
}
void save(const std::filesystem::path& path, const auto& graph, const CContext& context) {
    // Serialize before opening the destination, so a codec failure cannot
    // truncate it. I/O failure is still not an atomic filesystem replacement.
    std::ostringstream staged;
    write_graph(staged, graph, format<CText>(), context);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << staged.str();
    out.close();
    if (!out)
        throw std::runtime_error("cannot write scene: " + path.string());
}
void report(const CScene& scene) {
    auto focus = scene.focus.lock();
    std::cout << "actors=" << scene.actors.size() << '\n';
    for (const auto& actor : scene.actors) {
        if (!actor)
            throw std::runtime_error("null actor in scene");
        std::cout << actor->label << " position=" << actor->position.x << ',' << actor->position.y
                  << " waypoints=" << actor->waypoints.size() << " focused=" << (actor == focus)
                  << " generic=" << actor->genericProperties().size();
        if (actor->asset) {
            std::cout << " asset=" << actor->asset.name().m_programmatic
                      << " resident-before=" << assets().resident(actor->asset.index())
                      << " payload=" << *actor->asset;
        }
        std::cout << '\n';
    }
}
} // namespace scene

int main(int argc, char** argv_ptr) try {
    using namespace scene;
    if (argc < 4)
        throw std::invalid_argument("usage: lo6rs_scene_tool new ASSETS OUTPUT ASSET | inspect "
                                    "ASSETS INPUT | move ASSETS INPUT OUTPUT X Y");
    std::string_view command = argv_ptr[1];
    if (!((command == "new" && argc == 5) || (command == "inspect" && argc == 4) ||
          (command == "move" && argc == 7)))
        throw std::invalid_argument("invalid command or arguments");
    discover(argv_ptr[2]);
    auto context = scene_context();
    if (command == "new") {
        CScene document;
        auto actor = std::make_shared<CActor>();
        actor->label = "Scout";
        actor->waypoints = {CPoint{2, 3}, std::nullopt, CPoint{5, 8}};
        actor->set_asset(assets().findCanonicalId(argv_ptr[4]));
        document.actors = {actor, actor};
        document.focus = actor;
        save(argv_ptr[3], document, context);
    } else {
        std::ifstream in(argv_ptr[3], std::ios::binary);
        auto graph = read_graph(in, format<CText>(), context);
        in >> std::ws;
        if (in.peek() != EOF)
            throw CError("trailing scene data");
        auto& document = dynamic_cast<CScene&>(graph.root());
        if (command == "inspect")
            report(document);
        else {
            auto actor = document.focus.lock();
            if (!actor)
                throw std::runtime_error("no focused actor");
            move_actor(*actor, {coordinate(argv_ptr[5]), coordinate(argv_ptr[6])});
            save(argv_ptr[4], graph, context); // Preserve opaque nodes and their identity order.
        }
    }
    auto purged = assets().purge();
    std::cout << "purged=" << purged << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
