#include "fixture.hpp"

void graph_and_schema() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    b.m_number = -8;
    a.m_words.push_back("last");
    const auto& f = default_binary_format();
    CContext counted;
    counted.select(CEntry::staticClassInfo(), "counted");
    CEntry::sm_getterCalls = 0;
    auto bytes = graph_bytes(f, a, counted);
    CHECK(CEntry::sm_getterCalls == 2); // exactly once per object's selected property
    auto info = inspect(f, bytes);
    CHECK(info.m_classes.size() == 3);
    CHECK(info.m_classes[1].m_name == "Base" && info.m_classes[2].m_name == "Entry");
    CHECK(info.m_classes[1].m_parent == 0 && info.m_classes[2].m_parent == 1);
    CHECK(info.m_classes[1].m_properties.size() == 1 && info.m_classes[2].m_properties.size() == 3);
    CHECK(info.m_classes[2].m_properties[1].m_type.m_tag == "sequence");
    CHECK(info.m_classes[2].m_properties[1].m_type.m_children.at(0).m_tag == "string");
    CHECK(std::count(info.m_strings.begin(), info.m_strings.end(), "repeat") == 1);
    CHECK(std::count(info.m_strings.begin(), info.m_strings.end(), std::string("a\0b", 3)) == 1);
    CHECK(std::find(info.m_strings.begin(), info.m_strings.end(), "1") == info.m_strings.end());
    CHECK(info.m_sectionOffsets[0] == 44 && info.m_sectionOffsets[0] < info.m_sectionOffsets[1] &&
          info.m_sectionOffsets[1] < info.m_sectionOffsets[2]);
    CHECK(info.m_size == bytes.size());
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
    CHECK(dynamic_cast<CEntry&>(new_graph.root()).m_words ==
          CEntry{}.m_words); // new field retains default
    THROWS(load_graph(exact, old_bytes));
    THROWS(load_graph(f, bytes, old));
    old.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    THROWS(load_graph(f, bytes, old)); // this omitted-field profile is not recoverable
    old.m_unknownFields = UnknownFieldPolicy::IGNORE;
    auto ignored = load_graph(f, bytes, old);
    CHECK(dynamic_cast<CEntry&>(ignored.root()).m_words == CEntry{}.m_words);
    CContext wrong;
    wrong.select(CEntry::staticClassInfo(), "wrong");
    THROWS(load_graph(f, bytes, wrong));
    // Multiple documents on a non-seekable stream, no session state leaking.
    CNonseekable buf(bytes + old_bytes);
    std::istream stream(&buf);
    check_graph(g = f.readGraph(stream), a, b);
    CHECK(f.readGraph(stream).size() == 2 && stream.rdbuf()->sgetc() == EOF);
    CContext addresses;
    addresses.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
    auto address_bytes = graph_bytes(f, a, addresses);
    auto addressed = load_graph(f, address_bytes, addresses);
    check_graph(addressed, a, b);
    THROWS(load_graph(f, address_bytes));
    CHECK(inspect(f, address_bytes).m_classes.size() == 3); // no identity context needed to inspect
}
void independent_field_boundaries() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    a.m_words = {"semi;colon", "back\\slash", std::string("a\0b", 3)};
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
    CHECK(restored.m_words == CEntry{}.m_words && restored.m_name == a.m_name &&
          restored.m_pNext->m_pNext == &restored);
    THROWS(load_graph(default_binary_format(), bytes));
    cfg.m_revision = 1;
    THROWS(CCompiledBinaryFormat(cfg));
}
