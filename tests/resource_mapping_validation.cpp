#include "configured_binary/fixture.hpp"
#include <lo6rs/binary/resource_mapping_validation.hpp>
#include <lo6rs/catalogs.hpp>
#include <lo6rs/stream/wire_reconciliation_dictionaries.hpp>
#include <lo6rs/lists/item_type.hpp>

struct CMappingTestTag {
    using Dependencies = resources::CDependencies<>;
};
using CMappingTestCatalog = resources::DynamicResourceList<int, CMappingTestTag>;
CMappingTestCatalog& mapped_textures() {
    static CMappingTestCatalog catalog({"textures", "Textures"});
    return catalog;
}
using CMappedTexture = resources::CResourceIndex<mapped_textures, true>;
struct CMappingTestObject : CObject {
    CMappedTexture m_texture;
    void setTexture(std::int32_t i) {
        LO6RS_SET_RESOURCE(m_texture, i);
    }
    LO6RS_DECLARE_CLASS(CMappingTestObject, CObject);
};
LO6RS_BEGIN_CLASS(CMappingTestObject, "Mapping Test Object")
LO6RS_RESOURCE_PROPERTY_NAMED(m_texture, "texture", "Texture");
LO6RS_END_CLASS()

struct CMappingListTag {};
CList<int, CMappingListTag>& mapped_list() {
    static CList<int, CMappingListTag> list({"numbers", "Numbers"});
    return list;
}
struct CMappingListObject : CObject {
    CListIndex<CMappingListTag> m_item;
    LO6RS_DECLARE_CLASS(CMappingListObject, CObject);
};
LO6RS_BEGIN_CLASS(CMappingListObject, "Mapping List Object")
LO6RS_PROPERTY_NAMED(m_item, "item", "Item", list_item_type(mapped_list));
LO6RS_END_CLASS()

namespace {
void indexed_ordinary_list() {
    auto& list = mapped_list();
    const auto a = list.insert({"a", "A"}, 1);
    const auto b = list.insert({"b", "B"}, 2);
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_revision = 4;
    cfg.m_extraSections.push_back(
        indexed_resource_mapping_section("numbers.mapping", "numbers", crc32_digest(),
                                         [](const CContext&) -> std::optional<ResourceMapping> {
                                             return ResourceMapping{"b", "a"};
                                         }));
    const CCompiledBinaryFormat format(cfg);
    CMappingListObject source, destination;
    source.m_item = a;
    destination.m_item = b;
    auto bytes = format.encodeObject(source);
    auto info = inspect(format, bytes);
    const auto body = static_cast<std::size_t>(info.m_sectionOffsets[2]);
    LO6RS_TEST_CHECK(bytes.substr(body, 3) == std::string("\2\1\2", 3));
    std::istringstream in(bytes);
    format.readObject(in, bytes.size(), destination);
    LO6RS_TEST_CHECK(destination.m_item == a);
}
void indexed_document_mapping() {
    auto& catalog = mapped_textures();
    const auto wood = catalog.append({"wood", "Wood"}, [] { return std::make_unique<int>(1); });
    const auto steel = catalog.append({"steel", "Steel"}, [] { return std::make_unique<int>(2); });
    const ResourceMapping ordered{std::nullopt, "Steel", "Wood"};
    std::optional<ResourceMapping> available = ordered;
    unsigned calls = 0;
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_revision = 4;
    cfg.m_extraSections.push_back(indexed_resource_mapping_section(
        "textures.mapping", "textures", crc32_digest(), [&](const CContext&) {
            ++calls;
            return available;
        }));
    const CCompiledBinaryFormat format(cfg);
    const CKnowledgeFact mapping{{KnowledgeKind::RESOURCE_MAPPING, "textures"},
                                 KnowledgeFidelity::EXACT};
    LO6RS_TEST_CHECK(!format.readerKnowledge().analyze({}).complete());
    LO6RS_TEST_CHECK(format.readerKnowledge().analyze({mapping}).complete());
    LO6RS_TEST_CHECK(calls == 0);
    CMappingTestObject object;
    object.setTexture(wood);
    const auto bytes = format.encodeObject(object);
    LO6RS_TEST_CHECK(calls == 1);
    CMappingTestObject restored;
    restored.setTexture(steel);
    auto restore = [&](const std::string& data) {
        std::istringstream in(data);
        format.readObject(in, data.size(), restored);
    };
    restore(bytes);
    LO6RS_TEST_CHECK(calls == 2 && restored.m_texture.index() == wood);
    const auto info = inspect(format, bytes);
    LO6RS_TEST_CHECK(calls == 3 && std::find(info.m_strings.begin(), info.m_strings.end(),
                                             "Wood") == info.m_strings.end());
    const auto body = static_cast<std::size_t>(info.m_sectionOffsets[2]);
    const auto end = static_cast<std::size_t>(info.m_extraSectionOffsets.at("textures.mapping"));
    // Class index, field length, and mapping code (slot two + one).
    LO6RS_TEST_CHECK(bytes.substr(body, end - body) == std::string("\2\1\3", 3));
    auto hole = bytes;
    hole.at(body + 2) = 1;
    restored.setTexture(steel);
    LO6RS_TEST_THROWS(restore(hole));
    LO6RS_TEST_CHECK(restored.m_texture.index() == steel);
    LO6RS_TEST_CHECK(calls == 4);
    auto older = cfg;
    older.m_revision = 3;
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(older));
    std::swap(available->at(1), available->at(2));
    restored.setTexture(steel);
    LO6RS_TEST_THROWS(restore(bytes));
    LO6RS_TEST_CHECK(calls == 5 && restored.m_texture.index() == steel);
    available.reset();
    LO6RS_TEST_THROWS(restore(bytes));
    LO6RS_TEST_CHECK(calls == 6);
    available = ResourceMapping{"Steel"};
    LO6RS_TEST_THROWS(format.encodeObject(object));
    LO6RS_TEST_CHECK(calls == 7);
    available = ordered;
    object.setTexture(resources::NULL_RESOURCE_INDEX);
    restore(format.encodeObject(object));
    LO6RS_TEST_CHECK(calls == 9 && !restored.m_texture);
    auto duplicate = cfg;
    duplicate.m_extraSections.push_back(indexed_resource_mapping_section(
        "other.mapping", "textures", crc32_digest(), [&](const CContext&) { return available; }));
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(duplicate));
    // Named references remain usable in profiles without an indexed mapping.
    const CCompiledBinaryFormat legacy(CBinaryConfiguration::dictionary());
    object.setTexture(wood);
    const auto old_bytes = legacy.encodeObject(object);
    std::istringstream old_in(old_bytes);
    legacy.readObject(old_in, old_bytes.size(), restored);
    LO6RS_TEST_CHECK(restored.m_texture.index() == wood);
}
void reconciled_resource_mapping() {
    auto& catalog = mapped_textures();
    const auto wood = catalog.findCanonicalId("Wood");
    const auto steel = catalog.findCanonicalId("Steel");
    const CWireReconciliationContract contract("textures", crc32_digest());
    auto sender_ptr = std::make_shared<CWireReconciliationAuthority>(
        contract, reconciliation_string_entries({"Wood", "Steel"}));
    auto receiver_ptr = std::make_shared<CWireReconciliationReceiver>(
        contract, reconciliation_string_entries({"Wood", "Surplus"}));
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_revision = 4;
    cfg.m_extraSections.push_back(
        indexed_resource_mapping_section("textures.mapping", "textures", crc32_digest(),
                                         reconciled_resource_mapping_provider(sender_ptr)));
    const CCompiledBinaryFormat writer(cfg);
    cfg.m_extraSections.clear();
    cfg.m_extraSections.push_back(
        indexed_resource_mapping_section("textures.mapping", "textures", crc32_digest(),
                                         reconciled_resource_mapping_provider(receiver_ptr)));
    const CCompiledBinaryFormat reader(cfg);
    CMappingTestObject source, destination;
    source.setTexture(wood);
    destination.setTexture(steel);
    LO6RS_TEST_THROWS(writer.encodeObject(source));
    sender_ptr->start(receiver_ptr->answer(sender_ptr->offer()));
    while (sender_ptr->hasQueries())
        sender_ptr->receive(receiver_ptr->answer(sender_ptr->nextBatch()));
    sender_ptr->confirm(receiver_ptr->accept(sender_ptr->patch()));
    const auto bytes = writer.encodeObject(source);
    std::istringstream in(bytes);
    reader.readObject(in, bytes.size(), destination);
    LO6RS_TEST_CHECK(destination.m_texture.index() == source.m_texture.index());
    const auto mapping = reconciled_resource_mapping_provider(receiver_ptr)(CContext{});
    LO6RS_TEST_CHECK(mapping && *mapping == ResourceMapping({"Steel", "Wood"}));
}
void indexed_mapping_snapshot() {
    ResourceMapping source{std::nullopt, "wood", "steel"};
    CResourceIndexMapping mapping("textures", source, {});
    source[1] = "changed";
    LO6RS_TEST_CHECK(mapping.codeFor("") == 0 && mapping.nameFor(0).empty());
    LO6RS_TEST_CHECK(mapping.codeFor("wood") == 2 && mapping.nameFor(3) == "steel");
    LO6RS_TEST_THROWS(mapping.codeFor("changed"));
    LO6RS_TEST_THROWS(mapping.nameFor(1));
    LO6RS_TEST_THROWS(mapping.nameFor(4));
    LO6RS_TEST_CHECK(
        mapping.fingerprintInput() ==
        canonical_resource_mapping("textures", ResourceMapping{std::nullopt, "wood", "steel"}));
    LO6RS_TEST_THROWS(CResourceIndexMapping("textures", ResourceMapping{"a", "a"}, {}));
    LO6RS_TEST_THROWS(CResourceIndexMapping("textures", ResourceMapping{""}, {}));
    CContext limits;
    limits.limits().m_maxCollection = 1;
    LO6RS_TEST_THROWS(CResourceIndexMapping("textures", source, limits));
    limits.limits().m_maxCollection = 3;
    limits.limits().m_maxString = 7;
    LO6RS_TEST_THROWS(CResourceIndexMapping("textures", source, limits));
    // Distinguish a catalog name at the limit from an overlong identity.
    limits.limits().m_maxString = 8;
    const CResourceIndexMapping boundary("textures", ResourceMapping{"12345678"}, limits);
    LO6RS_TEST_CHECK(boundary.codeFor("12345678") == 1 && boundary.nameFor(1) == "12345678");
    LO6RS_TEST_THROWS(CResourceIndexMapping("textures", ResourceMapping{"123456789"}, limits));
    const CResourceIndexMapping empty("textures", {}, limits);
    LO6RS_TEST_CHECK(empty.nameFor(0).empty() && empty.codeFor("") == 0);
    LO6RS_TEST_THROWS(empty.nameFor(1));
    LO6RS_TEST_THROWS(empty.codeFor("wood"));
    LO6RS_TEST_CHECK(empty.fingerprintInput() != boundary.fingerprintInput());
    limits.limits().m_maxString = 64;
    limits.limits().m_maxGraphBytes = 1;
    LO6RS_TEST_THROWS(CResourceIndexMapping("textures", source, limits));
}
// Static knowledge analysis must not call an external provider, and physical
// ordering must not override the prerequisite for a custom section's state.
void knowledge_without_io() {
    auto cfg = CBinaryConfiguration::selfDescribing();
    int calls = 0;
    cfg.m_extraSections.push_back(
        resource_mapping_digest_section("textures.mapping", "textures", crc32_digest(),
                                        [&](const CContext&) -> std::optional<ResourceMapping> {
                                            ++calls;
                                            return ResourceMapping{"wood"};
                                        }));
    cfg.m_sectionOrder = {"objects", "classes", "strings", "textures.mapping"};
    const CCompiledBinaryFormat format(cfg);
    const CKnowledgeFact mapping{{KnowledgeKind::RESOURCE_MAPPING, "textures"},
                                 KnowledgeFidelity::EXACT};
    const CKnowledgeFact section{{KnowledgeKind::SECTION_STATE, "textures.mapping"},
                                 KnowledgeFidelity::EXACT};
    const auto plan = format.readerKnowledge();
    const auto absent = plan.analyze({});
    LO6RS_TEST_CHECK(!absent.complete() &&
                     std::find(absent.m_unresolved.begin(), absent.m_unresolved.end(), mapping) !=
                         absent.m_unresolved.end() &&
                     std::find(absent.m_unresolved.begin(), absent.m_unresolved.end(), section) !=
                         absent.m_unresolved.end() &&
                     !absent.has(mapping) && !absent.has(section));
    LO6RS_TEST_CHECK(std::find(absent.m_blocked.begin(), absent.m_blocked.end(), "objects") !=
                     absent.m_blocked.end());
    const auto ready = plan.analyze({mapping});
    LO6RS_TEST_CHECK(ready.complete() && ready.has(section) && ready.has(mapping) &&
                     ready.m_executable.back() == "objects");
    LO6RS_TEST_CHECK(std::find(ready.m_verifiable.begin(), ready.m_verifiable.end(),
                               mapping.m_key) != ready.m_verifiable.end());
    LO6RS_TEST_CHECK(format.readerKnowledge().analyze({}).m_unresolved == absent.m_unresolved &&
                     calls == 0);
    CEntry entry;
    CContext options;
    const auto bytes = graph_bytes(format, entry, options);
    LO6RS_TEST_CHECK(calls == 1 && !options.hasRepresentationServices());
    LO6RS_TEST_CHECK(load_graph(format, bytes, options).size() == 1 && calls == 2 &&
                     !options.hasRepresentationServices());
    LO6RS_TEST_THROWS(load_graph(format, bytes.substr(0, bytes.size() - 1), options));
    LO6RS_TEST_CHECK(!options.hasRepresentationServices());
    const auto before = calls;
    LO6RS_TEST_CHECK(graph_bytes(format, entry, options) == bytes && calls == before + 1 &&
                     !options.hasRepresentationServices());
}
void resource_mapping_validation() {
    using Mapping = std::vector<std::optional<std::string>>;
    const Mapping ordered{std::nullopt, "wood", "steel", ""};
    std::optional<Mapping> available = ordered;
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_revision = 2;
    cfg.m_extraSections.push_back(
        resource_mapping_digest_section("textures.mapping", "textures", crc32_digest(),
                                        [&](const CContext&) { return available; }));
    const CCompiledBinaryFormat format(cfg);
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto bytes = graph_bytes(format, a);
    const auto info = inspect(format, bytes);
    auto graph = load_graph(format, bytes);
    check_graph(graph, a, b);
    const CKnowledgeFact mapping{{KnowledgeKind::RESOURCE_MAPPING, "textures"},
                                 KnowledgeFidelity::EXACT};
    auto report = format.readerKnowledge().analyze({});
    LO6RS_TEST_CHECK(!report.complete() && !report.has(mapping));
    report = format.readerKnowledge().analyze({mapping});
    LO6RS_TEST_CHECK(report.complete());
    LO6RS_TEST_CHECK(std::find(report.m_verifiable.begin(), report.m_verifiable.end(),
                               mapping.m_key) != report.m_verifiable.end());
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
} // namespace
int main() try {
    indexed_mapping_snapshot();
    indexed_document_mapping();
    indexed_ordinary_list();
    reconciled_resource_mapping();
    resource_mapping_validation();
    knowledge_without_io();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
