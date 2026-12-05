#include "fixture.hpp"

void composition() {
    CEntry a, b;
    a.next = &b;
    b.next = &a;
    a.number = INT32_MIN;
    b.number = INT32_MAX;
    auto packed = CCompiledBinaryFormat(CBinaryConfiguration::packed());
    std::ostringstream old;
    write_graph(old, a, format<CBinary>());
    CHECK(old.str() == graph_bytes(packed, a));
    auto legacy = load_graph(packed, old.str());
    check_graph(legacy, a, b);
    for (auto order : {memory::Vector<BinarySection>{BinarySection::OBJECTS, BinarySection::STRINGS,
                                                     BinarySection::CLASSES},
                       memory::Vector<BinarySection>{BinarySection::CLASSES, BinarySection::OBJECTS,
                                                     BinarySection::STRINGS}}) {
        auto cfg = CBinaryConfiguration::dictionary();
        cfg.sections = order;
        cfg.integers = BinaryIntegerEncoding::ZIGZAG_VARUINT;
        cfg.string_offsets = BinaryOffsetEncoding::FIXED64;
        cfg.indices = BinaryIndexEncoding::FIXED32;
        cfg.collection_counts = BinaryIndexEncoding::FIXED32;
        cfg.framing = BinaryFieldFraming::POSITIONAL;
        CCompiledBinaryFormat f(cfg);
        auto bytes = graph_bytes(f, a);
        auto g = load_graph(f, bytes);
        check_graph(g, a, b);
        CHECK(inspect(f, bytes).section_offsets[binary_detail::slot(order.front())] == 44);
        CContext old_schema;
        old_schema.select(CEntry::staticClassInfo(), "old");
        old_schema.unknown_fields = UnknownFieldPolicy::IGNORE;
        THROWS(load_graph(f, bytes, old_schema)); // cannot skip unknown positional payload
    }
    for (auto mode : {StringRepresentation::LENGTH32, StringRepresentation::LENGTH_VARUINT,
                      StringRepresentation::TERMINATED}) {
        auto cfg = CBinaryConfiguration::packed();
        cfg.strings = mode;
        cfg.class_names = StringRepresentation::TERMINATED;
        CCompiledBinaryFormat f(cfg);
        if (mode == StringRepresentation::TERMINATED) {
            std::ostringstream destination;
            THROWS(f.write_graph(destination, a)); // embedded NUL isn't representable
            CHECK(destination.str().empty());
            a.words.pop_back();
            b.words.pop_back();
        }
        auto g = load_graph(f, graph_bytes(f, a));
        check_graph(g, a, b);
    }
    auto mixed_config = CBinaryConfiguration::dictionary();
    mixed_config.strings = StringRepresentation::LENGTH_VARUINT;
    mixed_config.schema_strings = StringRepresentation::TERMINATED;
    mixed_config.class_names = StringRepresentation::DICTIONARY;
    CCompiledBinaryFormat mixed(mixed_config);
    auto mixed_bytes = graph_bytes(mixed, a);
    auto mixed_info = inspect(mixed, mixed_bytes);
    CHECK(mixed_info.strings.size() == 3 && mixed_info.strings.back() == "Entry");
    auto mixed_graph = load_graph(mixed, mixed_bytes);
    check_graph(mixed_graph, a, b);
    auto version_config = CBinaryConfiguration::packed();
    version_config.schemas = BinarySchemaSource::VERSIONED_EXTERNAL;
    version_config.class_versions.emplace("Entry", 42);
    CCompiledBinaryFormat versioned(version_config);
    auto version_bytes = graph_bytes(versioned, a);
    auto version_graph = load_graph(versioned, version_bytes);
    check_graph(version_graph, a, b);
    version_config.class_versions["Entry"] = 43;
    THROWS(load_graph(CCompiledBinaryFormat(version_config), version_bytes));
    version_config.class_versions.clear();
    version_config.class_version = [](const CClassInfo&) { return 42; };
    auto supplied = load_graph(CCompiledBinaryFormat(version_config), version_bytes);
    check_graph(supplied, a, b);
    // Dictionary overhead is amortized with repeated strings.
    CEntry repetitive;
    repetitive.words.assign(1000, "Repeated persistent resource or application name");
    const auto dense = graph_bytes(default_binary_format(), repetitive);
    const auto positional = graph_bytes(packed, repetitive);
    CHECK(dense.size() < positional.size() / 4);
    auto dense_roundtrip = load_graph(default_binary_format(), dense);
    CHECK(dynamic_cast<CEntry&>(dense_roundtrip.root()).words == repetitive.words);
    std::cout << "Repeated string fixture: " << dense.size() << " bytes vs " << positional.size()
              << " packed\n";
}
