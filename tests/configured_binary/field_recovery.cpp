#include "fixture.hpp"

void recover_known_tree_fields() {
    const auto& f = default_binary_format();
    CContext future;
    future.select(CEntry::staticClassInfo(), "future");
    TreeRoot root;
    root.embedded.future = "original hidden text";
    root.child = memory::make_shared<CEntry>();
    dynamic_cast<CEntry&>(*root.child).future = "second hidden text";
    std::stringstream original;
    f.write_tree(original, root, future);
    const auto original_bytes = original.str();
    auto original_info = inspect(f, original_bytes);
    std::istringstream strict(original_bytes);
    THROWS(f.read_tree_strict(strict));
    CContext preserve;
    preserve.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    auto recovered = std::dynamic_pointer_cast<TreeRoot>(f.read_tree(original, preserve));
    CHECK(recovered && recovered->embedded.genericProperties().size() == 1);
    auto& child = dynamic_cast<CEntry&>(*recovered->child);
    CHECK(child.genericProperties().size() == 1);
    CHECK(recovered->embedded.genericProperties()[0].m_key == "Future Value");
    THROWS(recovered->embedded.editGenericProperty("Future Value",
                                                     parse_generic_value("42", format<CText>())));
    std::istringstream facade_input(original_bytes);
    auto facade_tree = default_stream_binary().read_tree_permissive<CEntry, TreeRoot>(facade_input);
    std::ostringstream facade_output;
    default_stream_binary().write_tree(facade_output, *facade_tree);
    CHECK(facade_output.str() == original_bytes);
    // Re-export unedited data exactly, then append a newly encountered string.
    std::stringstream identical;
    f.write_tree(identical, *recovered);
    CHECK(identical.str() == original_bytes);
    recovered->embedded.name = "new pooled string";
    std::stringstream changed;
    f.write_tree(changed, *recovered);
    auto changed_info = inspect(f, changed.str());
    CHECK(changed_info.m_strings.size() == original_info.m_strings.size() + 1);
    CHECK(std::equal(original_info.m_strings.begin(), original_info.m_strings.end(),
                     changed_info.m_strings.begin()));
    auto authoritative = std::dynamic_pointer_cast<TreeRoot>(f.read_tree_strict(changed, future));
    CHECK(authoritative->embedded.name == "new pooled string" &&
          authoritative->embedded.future == root.embedded.future);
    CHECK(dynamic_cast<CEntry&>(*authoritative->child).future ==
          dynamic_cast<CEntry&>(*root.child).future);
    // A newly created native instance cannot synthesize an absent opaque field.
    recovered->child = memory::make_shared<CEntry>();
    std::ostringstream missing;
    THROWS(f.write_tree(missing, *recovered));
    CHECK(missing.str().empty());
    // Mixing opaque values from independent input documents is not safe.
    std::istringstream other_input(original_bytes);
    auto other = std::dynamic_pointer_cast<TreeRoot>(f.read_tree(other_input, preserve));
    recovered->child = other->child;
    std::ostringstream mixed;
    THROWS(f.write_tree(mixed, *recovered));
    CHECK(mixed.str().empty());
    // Every truncated input must reject, rather than install partial provenance.
    for (std::size_t i = 0; i < original_bytes.size(); ++i) {
        std::istringstream truncated(original_bytes.substr(0, i));
        THROWS(f.read_tree(truncated, preserve));
    }
    auto incompatible = CBinaryConfiguration::dictionary();
    incompatible.m_framing = BinaryFieldFraming::POSITIONAL;
    CCompiledBinaryFormat unframed(incompatible);
    std::stringstream unframed_bytes;
    unframed.write_tree(unframed_bytes, root, future);
    THROWS(unframed.read_tree(unframed_bytes, preserve));
}
void recover_known_graph_fields() {
    auto& f = default_binary_format();
    CEntry a;
    a.future_link = memory::make_shared<CEntry>();
    a.future_link->name = "opaque-only target";
    for (auto identity : {ObjectIdentityEncoding::SEQUENTIAL, ObjectIdentityEncoding::ADDRESS32}) {
        CContext future;
        future.select(CEntry::staticClassInfo(), "future-graph");
        future.m_objectIdentity = identity;
        auto bytes = graph_bytes(f, a, future);
        CContext preserve;
        preserve.m_objectIdentity = identity;
        preserve.m_unknownFields = UnknownFieldPolicy::PRESERVE;
        std::istringstream facade_input(bytes);
        auto graph = default_stream_binary().read_graph_permissive<CEntry>(facade_input, preserve);
        CHECK(graph.size() == 2 && graph.root().genericProperties().size() == 1);
        CHECK(dynamic_cast<CEntry&>(graph.at(1)).name == "opaque-only target");
        CHECK(graph.root().genericData()->m_graphIdentityContext);
        std::ostringstream invalid;
        THROWS(f.write_graph(invalid, graph.root(), preserve));
        CHECK(invalid.str().empty());
        THROWS(f.write_tree(invalid, graph.root(), preserve));
        CHECK(invalid.str().empty());
        std::stringstream same;
        f.write_graph(same, graph, preserve);
        CHECK(same.str() == bytes);
        dynamic_cast<CEntry&>(graph.root()).name = "new graph name";
        std::stringstream edited;
        f.write_graph(edited, graph, preserve);
        auto authoritative = f.read_graph_strict(edited, future);
        auto& restored = dynamic_cast<CEntry&>(authoritative.root());
        CHECK(restored.name == "new graph name" &&
              restored.future_link.get() == &authoritative.at(1));
        CHECK(authoritative.identity(1) == graph.identity(1));
    }
}
