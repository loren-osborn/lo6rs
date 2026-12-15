#include "fixture.hpp"

void recover_known_tree_fields() {
    const auto& f = default_binary_format();
    CContext future;
    future.select(CEntry::GetStaticClassInfo(), "future");
    CTreeRoot root;
    root.m_embedded.m_future = "original hidden text";
    root.m_pChild = memory::make_shared<CEntry>();
    dynamic_cast<CEntry&>(*root.m_pChild).m_future = "second hidden text";
    std::stringstream original;
    f.writeTree(original, root, future);
    const auto original_bytes = original.str();
    auto original_info = inspect(f, original_bytes);
    std::istringstream strict(original_bytes);
    LO6RS_TEST_THROWS(f.readTreeStrict(strict));
    CContext preserve;
    preserve.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    auto recovered_ptr = std::dynamic_pointer_cast<CTreeRoot>(f.readTree(original, preserve));
    LO6RS_TEST_CHECK(recovered_ptr && recovered_ptr->m_embedded.genericProperties().size() == 1);
    auto& child = dynamic_cast<CEntry&>(*recovered_ptr->m_pChild);
    LO6RS_TEST_CHECK(child.genericProperties().size() == 1);
    LO6RS_TEST_CHECK(recovered_ptr->m_embedded.genericProperties()[0].m_key == "Future Value");
    const auto retained = recovered_ptr->m_embedded.genericProperties()[0];
    auto denied = recovered_ptr->m_embedded.tryEditGenericProperty(
        "Future Value", parse_generic_value("42", format<CText>()));
    LO6RS_TEST_CHECK(denied.encounteredError() &&
                     denied.getError()->code() == ErrorCode::OPAQUE_CONTEXT_RESTRICTED &&
                     recovered_ptr->m_embedded.genericProperties()[0] == retained);
    LO6RS_TEST_THROWS(lo6rs::detail::legacy_edit_generic_property(
        recovered_ptr->m_embedded, "Future Value", parse_generic_value("42", format<CText>())));
    std::istringstream facade_input(original_bytes);
    auto facade_tree_ptr =
        default_stream_binary().readTreePermissive<CEntry, CTreeRoot>(facade_input);
    std::ostringstream facade_output;
    default_stream_binary().writeTree(facade_output, *facade_tree_ptr);
    LO6RS_TEST_CHECK(facade_output.str() == original_bytes);
    // Re-export unedited data exactly, then append a newly encountered string.
    std::stringstream identical;
    f.writeTree(identical, *recovered_ptr);
    LO6RS_TEST_CHECK(identical.str() == original_bytes);
    recovered_ptr->m_embedded.m_name = "new pooled string";
    std::stringstream changed;
    f.writeTree(changed, *recovered_ptr);
    auto changed_info = inspect(f, changed.str());
    LO6RS_TEST_CHECK(changed_info.m_strings.size() == original_info.m_strings.size() + 1);
    LO6RS_TEST_CHECK(std::equal(original_info.m_strings.begin(), original_info.m_strings.end(),
                                changed_info.m_strings.begin()));
    auto authoritative_ptr =
        std::dynamic_pointer_cast<CTreeRoot>(f.readTreeStrict(changed, future));
    LO6RS_TEST_CHECK(authoritative_ptr->m_embedded.m_name == "new pooled string" &&
                     authoritative_ptr->m_embedded.m_future == root.m_embedded.m_future);
    LO6RS_TEST_CHECK(dynamic_cast<CEntry&>(*authoritative_ptr->m_pChild).m_future ==
                     dynamic_cast<CEntry&>(*root.m_pChild).m_future);
    // A newly created native instance cannot synthesize an absent opaque field.
    recovered_ptr->m_pChild = memory::make_shared<CEntry>();
    std::ostringstream missing;
    LO6RS_TEST_THROWS(f.writeTree(missing, *recovered_ptr));
    LO6RS_TEST_CHECK(missing.str().empty());
    // Mixing opaque values from independent input documents is not safe.
    std::istringstream other_input(original_bytes);
    auto other_ptr = std::dynamic_pointer_cast<CTreeRoot>(f.readTree(other_input, preserve));
    recovered_ptr->m_pChild = other_ptr->m_pChild;
    std::ostringstream mixed;
    LO6RS_TEST_THROWS(f.writeTree(mixed, *recovered_ptr));
    LO6RS_TEST_CHECK(mixed.str().empty());
    // Every truncated input must reject, rather than install partial provenance.
    for (std::size_t i = 0; i < original_bytes.size(); ++i) {
        std::istringstream truncated(original_bytes.substr(0, i));
        LO6RS_TEST_THROWS(f.readTree(truncated, preserve));
    }
    auto incompatible = CBinaryConfiguration::dictionary();
    incompatible.m_framing = BinaryFieldFraming::POSITIONAL;
    CCompiledBinaryFormat unframed(incompatible);
    std::stringstream unframed_bytes;
    unframed.writeTree(unframed_bytes, root, future);
    LO6RS_TEST_THROWS(unframed.readTree(unframed_bytes, preserve));
}
void recover_known_graph_fields() {
    auto& f = default_binary_format();
    CEntry a;
    a.m_pFutureLink = memory::make_shared<CEntry>();
    a.m_pFutureLink->m_name = "opaque-only target";
    for (auto identity : {ObjectIdentityEncoding::SEQUENTIAL, ObjectIdentityEncoding::ADDRESS32}) {
        CContext future;
        future.select(CEntry::GetStaticClassInfo(), "future-graph");
        future.identityEncoding() = identity;
        auto bytes = graph_bytes(f, a, future);
        CContext preserve;
        preserve.identityEncoding() = identity;
        preserve.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
        std::istringstream facade_input(bytes);
        auto graph = default_stream_binary().readGraphPermissive<CEntry>(facade_input, preserve);
        LO6RS_TEST_CHECK(graph.size() == 2 && graph.root().genericProperties().size() == 1);
        LO6RS_TEST_CHECK(dynamic_cast<CEntry&>(graph.at(1)).m_name == "opaque-only target");
        LO6RS_TEST_CHECK(graph.root().genericData()->m_bGraphIdentityContext);
        std::ostringstream invalid;
        LO6RS_TEST_THROWS(f.writeGraph(invalid, graph.root(), preserve));
        LO6RS_TEST_CHECK(invalid.str().empty());
        LO6RS_TEST_THROWS(f.writeTree(invalid, graph.root(), preserve));
        LO6RS_TEST_CHECK(invalid.str().empty());
        std::stringstream same;
        f.writeGraph(same, graph, preserve);
        LO6RS_TEST_CHECK(same.str() == bytes);
        dynamic_cast<CEntry&>(graph.root()).m_name = "new graph name";
        std::stringstream edited;
        f.writeGraph(edited, graph, preserve);
        auto authoritative = f.readGraphStrict(edited, future);
        auto& restored = dynamic_cast<CEntry&>(authoritative.root());
        LO6RS_TEST_CHECK(restored.m_name == "new graph name" &&
                         restored.m_pFutureLink.get() == &authoritative.at(1));
        LO6RS_TEST_CHECK(authoritative.identity(1) == graph.identity(1));
    }
}
