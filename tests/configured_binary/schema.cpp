#include "fixture.hpp"

void graph_and_schema() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    b.m_number = -8;
    a.m_words.push_back("last");
    const auto& f = default_binary_format();
    CContext counted;
    counted.select(CEntry::GetStaticClassInfo(), "counted");
    CEntry::sm_getterCalls = 0;
    auto bytes = graph_bytes(f, a, counted);
    LO6RS_TEST_CHECK(CEntry::sm_getterCalls == 2); // exactly once per object's selected property
    auto info = inspect(f, bytes);
    LO6RS_TEST_CHECK(info.m_classes.size() == 3);
    LO6RS_TEST_CHECK(info.m_classes[1].m_name == "Base" && info.m_classes[2].m_name == "Entry");
    LO6RS_TEST_CHECK(info.m_classes[1].m_parent == 0 && info.m_classes[2].m_parent == 1);
    LO6RS_TEST_CHECK(info.m_classes[1].m_properties.size() == 1 &&
                     info.m_classes[2].m_properties.size() == 3);
    LO6RS_TEST_CHECK(info.m_classes[2].m_properties[1].m_type.m_tag == "sequence");
    LO6RS_TEST_CHECK(info.m_classes[2].m_properties[1].m_type.m_children.at(0).m_tag == "string");
    LO6RS_TEST_CHECK(std::count(info.m_strings.begin(), info.m_strings.end(), "repeat") == 1);
    LO6RS_TEST_CHECK(
        std::count(info.m_strings.begin(), info.m_strings.end(), std::string("a\0b", 3)) == 1);
    LO6RS_TEST_CHECK(std::find(info.m_strings.begin(), info.m_strings.end(), "1") ==
                     info.m_strings.end());
    LO6RS_TEST_CHECK(info.m_sectionOffsets[0] == 44 &&
                     info.m_sectionOffsets[0] < info.m_sectionOffsets[1] &&
                     info.m_sectionOffsets[1] < info.m_sectionOffsets[2]);
    LO6RS_TEST_CHECK(info.m_size == bytes.size());
    auto g = load_graph(f, bytes);
    check_graph(g, a, b);
    LO6RS_TEST_CHECK(graph_bytes(f, g.root()) == bytes);
    CContext reordered;
    reordered.select(CEntry::GetStaticClassInfo(), "reordered");
    LO6RS_TEST_THROWS(load_graph(f, bytes, reordered));
    reordered.policy().m_authorizeBinarySchemaMismatch = [](const CBinarySchemaMismatch& evidence) {
        return evidence.m_className == "Entry";
    };
    LO6RS_TEST_THROWS(load_graph(f, bytes, reordered));
    auto reordered_graph = load_graph(f, graph_bytes(f, a, reordered), reordered);
    check_graph(reordered_graph, a, b);
    auto exact_config = CBinaryConfiguration::dictionary();
    exact_config.m_evolution = BinarySchemaEvolution::EXACT;
    CCompiledBinaryFormat exact(exact_config);
    LO6RS_TEST_THROWS(load_graph(exact, bytes, reordered));
    CContext old;
    old.select(CEntry::GetStaticClassInfo(), "old");
    auto old_bytes = graph_bytes(f, a, old);
    LO6RS_TEST_THROWS(load_graph(f, old_bytes));
    CContext approved;
    approved.policy().m_authorizeBinarySchemaMismatch = [](const CBinarySchemaMismatch& evidence) {
        return evidence.m_className == "Entry";
    };
    auto new_graph = load_graph(f, old_bytes, approved);
    LO6RS_TEST_CHECK(dynamic_cast<CEntry&>(new_graph.root()).m_words ==
                     CEntry{}.m_words); // new field retains default
    LO6RS_TEST_THROWS(load_graph(exact, old_bytes));
    LO6RS_TEST_THROWS(load_graph(f, bytes, old));
    old.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    LO6RS_TEST_THROWS(load_graph(f, bytes, old)); // this omitted-field profile is not recoverable
    old.policy().m_unknownFields = UnknownFieldPolicy::IGNORE;
    LO6RS_TEST_THROWS(load_graph(f, bytes, old));
    auto ignored = load_graph(f, old_bytes, old);
    LO6RS_TEST_CHECK(dynamic_cast<CEntry&>(ignored.root()).m_words == CEntry{}.m_words);
    CContext wrong;
    wrong.select(CEntry::GetStaticClassInfo(), "wrong");
    LO6RS_TEST_THROWS(load_graph(f, bytes, wrong));
    // Multiple documents on a non-seekable stream, no session state leaking.
    CNonseekable buf(bytes + old_bytes);
    std::istream stream(&buf);
    check_graph(g = f.readGraph(stream), a, b);
    LO6RS_TEST_CHECK(f.readGraph(stream, approved).size() == 2 && stream.rdbuf()->sgetc() == EOF);
    CContext addresses;
    addresses.identityEncoding() = ObjectIdentityEncoding::ADDRESS32;
    auto address_bytes = graph_bytes(f, a, addresses);
    auto addressed = load_graph(f, address_bytes, addresses);
    check_graph(addressed, a, b);
    LO6RS_TEST_THROWS(load_graph(f, address_bytes));
    LO6RS_TEST_CHECK(inspect(f, address_bytes).m_classes.size() ==
                     3); // no identity context needed to inspect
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
    old.select(CEntry::GetStaticClassInfo(), "old");
    LO6RS_TEST_THROWS(load_graph(f, bytes, old));
    old.policy().m_unknownFields = UnknownFieldPolicy::IGNORE;
    LO6RS_TEST_THROWS(load_graph(f, bytes, old));
    g = load_graph(f, graph_bytes(f, a, old), old);
    auto& restored = dynamic_cast<CEntry&>(g.root());
    LO6RS_TEST_CHECK(restored.m_words == CEntry{}.m_words && restored.m_name == a.m_name &&
                     restored.m_pNext->m_pNext == &restored);
    LO6RS_TEST_THROWS(load_graph(default_binary_format(), bytes));
    cfg.m_revision = 1;
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(cfg));
}
