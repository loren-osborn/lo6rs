#include "fixture.hpp"

void tree_and_errors() {
    CTreeRoot tree;
    tree.m_pChild = memory::make_shared<CEntry>();
    dynamic_cast<CEntry&>(*tree.m_pChild).m_number = -1234;
    tree.m_embedded.m_name = "embedded";
    auto& f = default_binary_format();
    std::ostringstream out;
    f.writeTree(out, tree);
    auto bytes = out.str();
    std::istringstream in(bytes);
    auto root = std::dynamic_pointer_cast<CTreeRoot>(f.readTree(in));
    CHECK(root && root->m_embedded.m_name == "embedded" &&
          root->m_pChild->classInfo().name().m_programmatic == "Entry");
    CHECK(root->m_pChild->m_number == -1234 && !root->m_pEmpty);
    THROWS(load_graph(f, bytes)); // tree/graph mode mismatch
    tree.m_pEmpty = tree.m_pChild;
    std::ostringstream rejected;
    THROWS(f.writeTree(rejected, tree));
    CHECK(rejected.str().empty());
    tree.m_pEmpty.reset();
    tree.m_embedded.m_pNext = dynamic_cast<CEntry*>(tree.m_pChild.get());
    THROWS(f.writeTree(rejected, tree));
    CHECK(rejected.str().empty());
    tree.m_embedded.m_pNext = nullptr;
    auto packed = CCompiledBinaryFormat(CBinaryConfiguration::packed());
    std::ostringstream packed_out, old_out;
    packed.writeTree(packed_out, tree);
    write_tree(old_out, tree, format<CBinary>());
    CHECK(packed_out.str() == old_out.str());
    CEntry a;
    auto graph = graph_bytes(f, a);
    auto info = inspect(f, graph);
    for (std::size_t i = 0; i < graph.size(); ++i)
        THROWS(load_graph(f, graph.substr(0, i)));
    for (auto pos : {std::size_t(0), std::size_t(4), std::size_t(8)}) {
        auto bad = graph;
        bad.at(pos) ^= 1;
        THROWS(load_graph(f, bad));
    }
    auto bad = graph;
    patch64(bad, 12, 43);
    THROWS(load_graph(f, bad));
    bad = graph;
    patch64(bad, 20, info.m_sectionOffsets[0]);
    THROWS(load_graph(f, bad));
    bad = graph;
    patch64(bad, 36, UINT64_MAX);
    THROWS(load_graph(f, bad));
    bad = graph;
    bad.at(info.m_sectionOffsets[0] + 1) = 1;
    THROWS(load_graph(f, bad)); // first string starts at zero
    bad = graph;
    bad.at(info.m_sectionOffsets[2] + 1) = 127;
    THROWS(load_graph(f, bad)); // invalid class index
    bad = graph;
    bad.push_back('x');
    patch64(bad, 36, bad.size());
    THROWS(load_graph(f, bad));
    CContext low;
    low.m_maxGraphBytes = graph.size() - 1;
    THROWS(load_graph(f, graph, low));
    THROWS(f.writeGraph(rejected, a, low));
    CHECK(rejected.str().empty());
    low = {};
    low.m_maxString = 2;
    THROWS(load_graph(f, graph, low));
    auto invalid = CBinaryConfiguration::dictionary();
    invalid.m_sections = {BinarySection::OBJECTS};
    THROWS(CCompiledBinaryFormat(invalid));
    invalid = CBinaryConfiguration::dictionary();
    invalid.m_sections.push_back(BinarySection::STRINGS);
    THROWS(CCompiledBinaryFormat(invalid));
    invalid = CBinaryConfiguration::packed();
    invalid.m_schemas = BinarySchemaSource::VERSIONED_EXTERNAL;
    THROWS(CCompiledBinaryFormat(invalid));
    invalid = CBinaryConfiguration::packed();
    invalid.m_classNames = StringRepresentation::DICTIONARY;
    THROWS(CCompiledBinaryFormat(invalid));
}
// An independent consumer header with a different order and byte order.
