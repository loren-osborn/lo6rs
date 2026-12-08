#include "configured_binary/fixture.hpp"
#include <lo6rs/binary/resource_mapping_validation.hpp>

namespace {
void resource_mapping_validation() {
    using Mapping = std::vector<std::optional<std::string>>;
    const Mapping ordered{std::nullopt, "wood", "steel", ""};
    std::optional<Mapping> available = ordered;
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_revision = 2;
    cfg.m_extraSections.push_back(resource_mapping_digest_section("textures.mapping", "textures",
        crc32_digest(), [&](const CContext&) { return available; }));
    const CCompiledBinaryFormat format(cfg);
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto bytes = graph_bytes(format, a);
    const auto info = inspect(format, bytes);
    auto graph = load_graph(format, bytes);
    check_graph(graph, a, b);
    const CKnowledgeFact mapping{{KnowledgeKind::RESOURCE_MAPPING, "textures"}, KnowledgeFidelity::EXACT};
    auto report = format.readerKnowledge().analyze({});
    LO6RS_TEST_CHECK(!report.complete() && !report.has(mapping));
    report = format.readerKnowledge().analyze({mapping});
    LO6RS_TEST_CHECK(report.complete());
    LO6RS_TEST_CHECK(std::find(report.m_verifiable.begin(), report.m_verifiable.end(), mapping.m_key)
        != report.m_verifiable.end());
    std::swap(available->at(1), available->at(2));
    LO6RS_TEST_THROWS(load_graph(format, bytes));
    available.reset();
    LO6RS_TEST_THROWS(load_graph(format, bytes));
    LO6RS_TEST_THROWS(inspect(format, bytes));
    std::ostringstream out;
    LO6RS_TEST_THROWS(format.writeGraph(out, a));
    LO6RS_TEST_CHECK(out.str().empty());
    available = ordered;
    auto damaged = bytes;
    damaged.back() ^= 1;
    LO6RS_TEST_CHECK(info.m_extraSectionOffsets.at("textures.mapping") < damaged.size());
    LO6RS_TEST_THROWS(load_graph(format, damaged));
    graph = load_graph(format, bytes);
    check_graph(graph, a, b);
    LO6RS_TEST_THROWS(resource_mapping_digest_section("", "textures", crc32_digest(),
        [&](const CContext&) { return available; }));
    LO6RS_TEST_THROWS(resource_mapping_digest_section("textures.mapping", "", crc32_digest(),
        [&](const CContext&) { return available; }));
    LO6RS_TEST_THROWS(resource_mapping_digest_section("textures.mapping", "textures", nullptr,
        [&](const CContext&) { return available; }));
}
}
int main() try {
    resource_mapping_validation();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
