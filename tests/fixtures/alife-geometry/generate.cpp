// Compile against the pre-migration ALife model, not the modern model.
#include "model/bookmark.hpp"
#include "model/world.hpp"
#include <lo6rs/configured_stream.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace alife;
namespace {
void save_fixture(const std::filesystem::path& path, std::string_view bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!out)
        throw std::runtime_error("cannot write fixture");
}
void freeze(const std::filesystem::path& directory, std::string_view name, const CObject& value) {
    const std::array plans{std::pair{"text", CDocumentConfiguration::text()},
                           std::pair{"packed", CDocumentConfiguration::packed()},
                           std::pair{"wire", CDocumentConfiguration::wire()},
                           std::pair{"dictionary", CDocumentConfiguration::binary()}};
    for (const auto& [encoding, configuration] : plans) {
        CCompiledDocumentFormat plan(configuration);
        const auto prefix = std::string(name) + "-" + encoding;
        save_fixture(directory / (prefix + "-object.fixture"), plan.encodeObject(value));
        std::ostringstream tree, graph;
        plan.writeTree(tree, value);
        save_fixture(directory / (prefix + "-tree.fixture"), tree.str());
        plan.writeGraph(graph, value);
        save_fixture(directory / (prefix + "-graph.fixture"), graph.str());
    }
}
} // namespace
int main(int argc, char** argv) try {
    if (argc != 2)
        throw std::invalid_argument("expected fixture output directory");
    init_prototypes();
    CFertilityZone zone;
    zone.m_x = 2;
    zone.m_y = 3;
    zone.m_bonus = 7;
    zone.m_vertices = {{1, 1}, {9, 1}, {9, 3}, {3, 3}, {3, 9}, {1, 9}};
    freeze(argv[1], "fertility", zone);
    CTerrainPreview preview;
    preview.m_boundary = {{0, 0}, {64, 0}, {64, 32}, {0, 32}};
    preview.m_color = {50, 80, 120, 127};
    preview.m_label = CString("Historical preview");
    freeze(argv[1], "preview", preview);
    CEcologicalCreature creature;
    creature.m_id = 42;
    creature.m_x = 2;
    creature.m_y = 3;
    creature.m_color = {1, 2, 3, 4};
    creature.m_preferredColor = {12, 34, 56, 78};
    creature.m_waypoint = CPoint<int>{7, 12};
    creature.setType(living_types().findCanonicalId("scout"));
    freeze(argv[1], "ecological", creature);
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
