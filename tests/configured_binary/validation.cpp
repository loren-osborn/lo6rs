#include "fixture.hpp"

void tree_and_errors() {
    TreeRoot tree;
    tree.child = memory::make_shared<CEntry>();
    dynamic_cast<CEntry&>(*tree.child).number = -1234;
    tree.embedded.name = "embedded";
    auto& f = default_binary_format();
    std::ostringstream out;
    f.write_tree(out, tree);
    auto bytes = out.str();
    std::istringstream in(bytes);
    auto root = std::dynamic_pointer_cast<TreeRoot>(f.read_tree(in));
    CHECK(root && root->embedded.name == "embedded" &&
          root->child->classInfo().name().m_programmatic == "Entry");
    CHECK(root->child->number == -1234 && !root->empty);
    THROWS(load_graph(f, bytes)); // tree/graph mode mismatch
    tree.empty = tree.child;
    std::ostringstream rejected;
    THROWS(f.write_tree(rejected, tree));
    CHECK(rejected.str().empty());
    tree.empty.reset();
    tree.embedded.next = dynamic_cast<CEntry*>(tree.child.get());
    THROWS(f.write_tree(rejected, tree));
    CHECK(rejected.str().empty());
    tree.embedded.next = nullptr;
    auto packed = CCompiledBinaryFormat(CBinaryConfiguration::packed());
    std::ostringstream packed_out, old_out;
    packed.write_tree(packed_out, tree);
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
    THROWS(f.write_graph(rejected, a, low));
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
