#include "fixture.hpp"

void composition() {
    Entry a, b;
    a.next = &b;
    b.next = &a;
    a.number = INT32_MIN;
    b.number = INT32_MAX;
    auto packed = CCompiledBinaryFormat(CBinaryConfiguration::packed());
    std::ostringstream old;
    write_graph(old, a, format<Binary>());
    CHECK(old.str() == graph_bytes(packed, a));
    auto legacy = load_graph(packed, old.str());
    check_graph(legacy, a, b);
    for (auto order : {memory::Vector<BinarySection>{BinarySection::objects, BinarySection::strings,
                                                     BinarySection::classes},
                       memory::Vector<BinarySection>{BinarySection::classes, BinarySection::objects,
                                                     BinarySection::strings}}) {
        auto cfg = CBinaryConfiguration::dictionary();
        cfg.sections = order;
        cfg.integers = BinaryIntegerEncoding::zigzag_varuint;
        cfg.string_offsets = BinaryOffsetEncoding::fixed64;
        cfg.indices = BinaryIndexEncoding::fixed32;
        cfg.collection_counts = BinaryIndexEncoding::fixed32;
        cfg.framing = BinaryFieldFraming::positional;
        CCompiledBinaryFormat f(cfg);
        auto bytes = graph_bytes(f, a);
        auto g = load_graph(f, bytes);
        check_graph(g, a, b);
        CHECK(inspect(f, bytes).section_offsets[binary_detail::slot(order.front())] == 44);
        Context old_schema;
        old_schema.select(Entry::static_class_info(), "old");
        old_schema.unknown_fields = UnknownFieldPolicy::ignore;
        THROWS(load_graph(f, bytes, old_schema)); // cannot skip unknown positional payload
    }
    for (auto mode : {StringRepresentation::length32, StringRepresentation::length_varuint,
                      StringRepresentation::terminated}) {
        auto cfg = CBinaryConfiguration::packed();
        cfg.strings = mode;
        cfg.class_names = StringRepresentation::terminated;
        CCompiledBinaryFormat f(cfg);
        if (mode == StringRepresentation::terminated) {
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
    mixed_config.strings = StringRepresentation::length_varuint;
    mixed_config.schema_strings = StringRepresentation::terminated;
    mixed_config.class_names = StringRepresentation::dictionary;
    CCompiledBinaryFormat mixed(mixed_config);
    auto mixed_bytes = graph_bytes(mixed, a);
    auto mixed_info = inspect(mixed, mixed_bytes);
    CHECK(mixed_info.strings.size() == 3 && mixed_info.strings.back() == "Entry");
    auto mixed_graph = load_graph(mixed, mixed_bytes);
    check_graph(mixed_graph, a, b);
    auto version_config = CBinaryConfiguration::packed();
    version_config.schemas = BinarySchemaSource::versioned_external;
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
    Entry repetitive;
    repetitive.words.assign(1000, "Repeated persistent resource or application name");
    const auto dense = graph_bytes(default_binary_format(), repetitive);
    const auto positional = graph_bytes(packed, repetitive);
    CHECK(dense.size() < positional.size() / 4);
    auto dense_roundtrip = load_graph(default_binary_format(), dense);
    CHECK(dynamic_cast<Entry&>(dense_roundtrip.root()).words == repetitive.words);
    std::cout << "Repeated string fixture: " << dense.size() << " bytes vs " << positional.size()
              << " packed\n";
}
