#include "fixture.hpp"

void composition() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    a.m_number = INT32_MIN;
    b.m_number = INT32_MAX;
    auto packed = CCompiledBinaryFormat(CBinaryConfiguration::packed());
    std::ostringstream old;
    write_graph(old, a, format<CBinary>());
    LO6RS_TEST_CHECK(old.str() == graph_bytes(packed, a));
    auto legacy = load_graph(packed, old.str());
    check_graph(legacy, a, b);
    for (auto order : {memory::Vector<BinarySection>{BinarySection::OBJECTS, BinarySection::STRINGS,
                                                     BinarySection::CLASSES},
                       memory::Vector<BinarySection>{BinarySection::CLASSES, BinarySection::OBJECTS,
                                                     BinarySection::STRINGS}}) {
        auto cfg = CBinaryConfiguration::dictionary();
        cfg.m_sections = order;
        cfg.m_integers = BinaryIntegerEncoding::ZIGZAG_VARUINT;
        cfg.m_stringOffsets = BinaryOffsetEncoding::FIXED64;
        cfg.m_indices = BinaryIndexEncoding::FIXED32;
        cfg.m_collectionCounts = BinaryIndexEncoding::FIXED32;
        cfg.m_framing = BinaryFieldFraming::POSITIONAL;
        CCompiledBinaryFormat f(cfg);
        auto bytes = graph_bytes(f, a);
        auto g = load_graph(f, bytes);
        check_graph(g, a, b);
        LO6RS_TEST_CHECK(inspect(f, bytes).m_sectionOffsets[binary_detail::slot(order.front())] ==
                         44);
        CContext old_schema;
        old_schema.select(CEntry::GetStaticClassInfo(), "old");
        old_schema.policy().m_unknownFields = UnknownFieldPolicy::IGNORE;
        LO6RS_TEST_THROWS(
            load_graph(f, bytes, old_schema)); // cannot skip unknown positional payload
    }
    for (auto mode : {StringRepresentation::LENGTH32, StringRepresentation::LENGTH_VARUINT,
                      StringRepresentation::TERMINATED}) {
        auto cfg = CBinaryConfiguration::packed();
        cfg.m_strings = mode;
        cfg.m_classNames = StringRepresentation::TERMINATED;
        CCompiledBinaryFormat f(cfg);
        if (mode == StringRepresentation::TERMINATED) {
            std::ostringstream destination;
            LO6RS_TEST_THROWS(f.writeGraph(destination, a)); // embedded NUL isn't representable
            LO6RS_TEST_CHECK(destination.str().empty());
            a.m_words.pop_back();
            b.m_words.pop_back();
        }
        auto g = load_graph(f, graph_bytes(f, a));
        check_graph(g, a, b);
    }
    auto mixed_config = CBinaryConfiguration::dictionary();
    mixed_config.m_strings = StringRepresentation::LENGTH_VARUINT;
    mixed_config.m_schemaStrings = StringRepresentation::TERMINATED;
    mixed_config.m_classNames = StringRepresentation::DICTIONARY;
    CCompiledBinaryFormat mixed(mixed_config);
    auto mixed_bytes = graph_bytes(mixed, a);
    auto mixed_info = inspect(mixed, mixed_bytes);
    LO6RS_TEST_CHECK(mixed_info.m_strings.size() == 3 && mixed_info.m_strings.back() == "Entry");
    auto mixed_graph = load_graph(mixed, mixed_bytes);
    check_graph(mixed_graph, a, b);
    auto version_config = CBinaryConfiguration::packed();
    version_config.m_schemas = BinarySchemaSource::VERSIONED_EXTERNAL;
    version_config.m_classVersions.emplace("Entry", 42);
    CCompiledBinaryFormat versioned(version_config);
    auto version_bytes = graph_bytes(versioned, a);
    auto version_graph = load_graph(versioned, version_bytes);
    check_graph(version_graph, a, b);
    version_config.m_classVersions["Entry"] = 43;
    LO6RS_TEST_THROWS(load_graph(CCompiledBinaryFormat(version_config), version_bytes));
    version_config.m_classVersions.clear();
    version_config.m_classVersion = [](const CClassInfo&) { return 42; };
    auto supplied = load_graph(CCompiledBinaryFormat(version_config), version_bytes);
    check_graph(supplied, a, b);
    // Dictionary overhead is amortized with repeated strings.
    CEntry repetitive;
    repetitive.m_words.assign(1000, "Repeated persistent resource or application name");
    const auto dense = graph_bytes(default_binary_format(), repetitive);
    const auto positional = graph_bytes(packed, repetitive);
    LO6RS_TEST_CHECK(dense.size() < positional.size() / 4);
    auto dense_roundtrip = load_graph(default_binary_format(), dense);
    LO6RS_TEST_CHECK(dynamic_cast<CEntry&>(dense_roundtrip.root()).m_words == repetitive.m_words);
    std::cout << "Repeated string fixture: " << dense.size() << " bytes vs " << positional.size()
              << " packed\n";
}
