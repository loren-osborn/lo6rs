#include "fixture.hpp"

void graph_and_schema() {
    CEntry a, b;
    a.next = &b;
    b.next = &a;
    b.number = -8;
    a.words.push_back("last");
    const auto& f = default_binary_format();
    CContext counted;
    counted.select(CEntry::staticClassInfo(), "counted");
    CEntry::getter_calls = 0;
    auto bytes = graph_bytes(f, a, counted);
    CHECK(CEntry::getter_calls == 2); // exactly once per object's selected property
    auto info = inspect(f, bytes);
    CHECK(info.classes.size() == 3);
    CHECK(info.classes[1].name == "Base" && info.classes[2].name == "Entry");
    CHECK(info.classes[1].parent == 0 && info.classes[2].parent == 1);
    CHECK(info.classes[1].properties.size() == 1 && info.classes[2].properties.size() == 3);
    CHECK(info.classes[2].properties[1].type.tag == "sequence");
    CHECK(info.classes[2].properties[1].type.children.at(0).tag == "string");
    CHECK(std::count(info.strings.begin(), info.strings.end(), "repeat") == 1);
    CHECK(std::count(info.strings.begin(), info.strings.end(), std::string("a\0b", 3)) == 1);
    CHECK(std::find(info.strings.begin(), info.strings.end(), "1") == info.strings.end());
    CHECK(info.m_sectionOffsets[0] == 44 && info.m_sectionOffsets[0] < info.m_sectionOffsets[1] &&
          info.m_sectionOffsets[1] < info.m_sectionOffsets[2]);
    CHECK(info.size == bytes.size());
    auto g = load_graph(f, bytes);
    check_graph(g, a, b);
    CHECK(graph_bytes(f, g.root()) == bytes);
    CContext reordered;
    reordered.select(CEntry::staticClassInfo(), "reordered");
    auto reordered_graph = load_graph(f, bytes, reordered);
    check_graph(reordered_graph, a, b);
    auto exact_config = CBinaryConfiguration::dictionary();
    exact_config.m_evolution = BinarySchemaEvolution::EXACT;
    CCompiledBinaryFormat exact(exact_config);
    THROWS(load_graph(exact, bytes, reordered));
    CContext old;
    old.select(CEntry::staticClassInfo(), "old");
    auto old_bytes = graph_bytes(f, a, old);
    auto new_graph = load_graph(f, old_bytes);
    CHECK(dynamic_cast<CEntry&>(new_graph.root()).words ==
          CEntry{}.words); // new field retains default
    THROWS(load_graph(exact, old_bytes));
    THROWS(load_graph(f, bytes, old));
    old.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    THROWS(load_graph(f, bytes, old)); // this omitted-field profile is not recoverable
    old.m_unknownFields = UnknownFieldPolicy::IGNORE;
    auto ignored = load_graph(f, bytes, old);
    CHECK(dynamic_cast<CEntry&>(ignored.root()).words == CEntry{}.words);
    CContext wrong;
    wrong.select(CEntry::staticClassInfo(), "wrong");
    THROWS(load_graph(f, bytes, wrong));
    // Multiple documents on a non-seekable stream, no session state leaking.
    Nonseekable buf(bytes + old_bytes);
    std::istream stream(&buf);
    check_graph(g = f.read_graph(stream), a, b);
    CHECK(f.read_graph(stream).size() == 2 && stream.rdbuf()->sgetc() == EOF);
    CContext addresses;
    addresses.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
    auto address_bytes = graph_bytes(f, a, addresses);
    auto addressed = load_graph(f, address_bytes, addresses);
    check_graph(addressed, a, b);
    THROWS(load_graph(f, address_bytes));
    CHECK(inspect(f, address_bytes).classes.size() == 3); // no identity context needed to inspect
}
void independent_field_boundaries() {
    CEntry a, b;
    a.next = &b;
    b.next = &a;
    a.words = {"semi;colon", "back\\slash", std::string("a\0b", 3)};
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_revision = 2;
    cfg.m_pCollectionComponent = marked_collection('[', '+', ']');
    cfg.m_pFieldComponent = escaped_terminator_field(';', '\\');
    CCompiledBinaryFormat f(cfg);
    auto bytes = graph_bytes(f, a);
    auto g = load_graph(f, bytes);
    check_graph(g, a, b);
    CContext old;
    old.select(CEntry::staticClassInfo(), "old");
    THROWS(load_graph(f, bytes, old));
    old.m_unknownFields = UnknownFieldPolicy::IGNORE;
    g = load_graph(f, bytes, old);
    auto& restored = dynamic_cast<CEntry&>(g.root());
    CHECK(restored.words == CEntry{}.words && restored.name == a.name &&
          restored.next->next == &restored);
    THROWS(load_graph(default_binary_format(), bytes));
    cfg.m_revision = 1;
    THROWS(CCompiledBinaryFormat(cfg));
}
