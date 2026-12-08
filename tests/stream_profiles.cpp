#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const CError&) {                                                                  \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CProfileNode : CObject {
    std::string m_label = "a;[b]{c}";
    std::vector<std::vector<int>> m_numbers{{12, 34}, {}, {-56}};
    CProfileNode* m_pLink = nullptr;
    LO6RS_DECLARE_CLASS(CProfileNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CProfileNode, "ProfileNode", "ProfileNode")
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", string_type());
LO6RS_PROPERTY_NAMED(m_numbers, "numbers", "Numbers",
                     sequence_type<std::vector<int>>(sequence_type<int>(integer_type<int>())));
LO6RS_PROPERTY_NAMED(m_pLink, "link", "Link", object_pointer_type<CProfileNode>());
LO6RS_END_CLASS()
struct COtherProfile : CObject {
    LO6RS_DECLARE_CLASS(COtherProfile, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(COtherProfile, "OtherProfile", "OtherProfile")
LO6RS_END_CLASS()
static void defaults() {
    CProfileNode a, b;
    a.m_pLink = &b;
    b.m_pLink = &a;
    for (const auto* f_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::stringstream out;
        f_ptr->writeGraph(out, a);
        auto graph = f_ptr->readGraphStrict(out);
        auto& r = dynamic_cast<CProfileNode&>(graph.root());
        LO6RS_TEST_CHECK(r.m_label == a.m_label && r.m_numbers == a.m_numbers &&
                         r.m_pLink->m_pLink == &r);
        std::stringstream old;
        if (f_ptr == &default_stream_binary())
            default_binary_format().writeGraph(old, a);
        else
            write_graph(old, a,
                        f_ptr == &default_stream_text() ? format<CText>() : format<CWire>());
        LO6RS_TEST_CHECK(out.str() == old.str());
        CProfileNode tree;
        std::stringstream bytes;
        f_ptr->writeTree(bytes, tree);
        auto result_ptr = std::dynamic_pointer_cast<CProfileNode>(f_ptr->readTreeStrict(bytes));
        LO6RS_TEST_CHECK(result_ptr && result_ptr->m_numbers == tree.m_numbers &&
                         !result_ptr->m_pLink);
    }
    CCompiledDocumentFormat packed(CDocumentConfiguration::packed());
    std::stringstream out, old;
    packed.writeGraph(out, a);
    write_graph(old, a, format<CBinary>());
    LO6RS_TEST_CHECK(out.str() == old.str());
}
// The public bounded API must not seek even when Binary dictionaries are present.
class CNonseekableInput : public std::stringbuf {
protected:
    pos_type seekoff(off_type, std::ios_base::seekdir, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
    pos_type seekpos(pos_type, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }

public:
    explicit CNonseekableInput(std::string data) : std::stringbuf(std::move(data), std::ios::in) {}
};
static void forest_sections() {
    CProfileNode a, b;
    a.m_label = "shared";
    b.m_label = a.m_label;
    b.m_numbers = {{99}};
    const CObject* roots[] = {&a, &b};
    const CObject* duplicate[] = {&a, &a};
    const CObject* null_root[] = {nullptr};
    CCompiledDocumentFormat packed(CDocumentConfiguration::packed());
    for (const auto* f_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire(),
          static_cast<const CCompiledDocumentFormat*>(&packed)}) {
        auto bytes = f_ptr->encodeTreeSection(roots);
        CNonseekableInput source(bytes + "sentinel");
        std::istream in(&source);
        auto result = f_ptr->readTreeSectionStrict(in, bytes.size());
        LO6RS_TEST_CHECK(result.size() == 2 && result[0] != result[1]);
        LO6RS_TEST_CHECK(dynamic_cast<CProfileNode&>(*result[0]).m_label == a.m_label);
        LO6RS_TEST_CHECK(dynamic_cast<CProfileNode&>(*result[1]).m_numbers == b.m_numbers);
        LO6RS_TEST_CHECK(in.peek() == 's');
        auto empty = f_ptr->encodeTreeSection({});
        if (f_ptr == &default_stream_binary()) {
            std::istringstream inspect(empty);
            LO6RS_TEST_CHECK(default_binary_format().inspect(inspect).m_classes.empty());
        }
        std::istringstream empty_in(empty + "sentinel");
        LO6RS_TEST_CHECK(f_ptr->readTreeSectionStrict(empty_in, empty.size()).empty());
        LO6RS_TEST_CHECK(empty_in.peek() == 's');
        LO6RS_TEST_THROWS(f_ptr->encodeTreeSection(duplicate));
        LO6RS_TEST_THROWS(f_ptr->encodeTreeSection(null_root));
        a.m_pLink = &b;
        LO6RS_TEST_THROWS(f_ptr->encodeTreeSection(roots));
        a.m_pLink = nullptr;
        CContext limited;
        limited.m_maxGraphBytes = bytes.size() - 1;
        std::istringstream too_large(bytes);
        LO6RS_TEST_THROWS(f_ptr->readTreeSectionStrict(too_large, bytes.size(), limited));
        std::istringstream truncated(bytes.substr(0, bytes.size() - 1));
        LO6RS_TEST_THROWS(f_ptr->readTreeSectionStrict(truncated, bytes.size()));
        std::stringstream one;
        f_ptr->writeTree(one, a);
        const CObject* single[] = {&a};
        LO6RS_TEST_CHECK(f_ptr->encodeTreeSection(single) == one.str());
    }
    auto text = default_stream_text().encodeTreeSection(roots);
    auto at = text.find("\"Label\"");
    LO6RS_TEST_CHECK(at != std::string::npos);
    text.insert(at, "\"Future\" = 99;\n    ");
    std::istringstream in(text);
    auto recovered = default_stream_text().readTreeSectionPermissive<CProfileNode>(in, text.size());
    LO6RS_TEST_CHECK(recovered.size() == 2 && recovered[0]->genericProperties().size() == 1);
}
static void direct_objects() {
    CProfileNode a;
    a.m_label = "new";
    a.m_numbers = {{123}};
    CCompiledDocumentFormat packed(CDocumentConfiguration::packed());
    for (const auto* f_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire(),
          static_cast<const CCompiledDocumentFormat*>(&packed)}) {
        auto bytes = f_ptr->encodeObject(a);
        CProfileNode target;
        auto original = target.m_label;
        std::istringstream extra(bytes + "!");
        LO6RS_TEST_THROWS(f_ptr->readObjectStrict(extra, bytes.size() + 1, target));
        LO6RS_TEST_CHECK(target.m_label == original && target.m_numbers != a.m_numbers);
        std::istringstream truncated(bytes.substr(0, bytes.size() - 1));
        LO6RS_TEST_THROWS(f_ptr->readObjectStrict(truncated, bytes.size(), target));
        LO6RS_TEST_CHECK(target.m_label == original && target.m_numbers != a.m_numbers);
        CNonseekableInput source(bytes + "sentinel");
        std::istream in(&source);
        f_ptr->readObjectStrict(in, bytes.size(), target);
        LO6RS_TEST_CHECK(target.m_label == a.m_label && target.m_numbers == a.m_numbers &&
                         in.peek() == 's');
        if (f_ptr != &default_stream_binary()) {
            std::ostringstream legacy;
            write_object(legacy, a,
                         f_ptr == &default_stream_text()   ? format<CText>()
                         : f_ptr == &default_stream_wire() ? format<CWire>()
                                                           : format<CBinary>());
            LO6RS_TEST_CHECK(legacy.str() == bytes);
        } else {
            std::istringstream wrong(bytes);
            LO6RS_TEST_THROWS(f_ptr->readTreeStrict(wrong));
            std::stringstream tree;
            f_ptr->writeTree(tree, a);
            LO6RS_TEST_THROWS(f_ptr->readObjectStrict(tree, tree.str().size(), target));
            COtherProfile base;
            std::istringstream mismatch(bytes);
            LO6RS_TEST_THROWS(f_ptr->readObjectStrict(mismatch, bytes.size(), base));
            std::istringstream inspect(bytes);
            LO6RS_TEST_CHECK(!default_binary_format().inspect(inspect).m_classes.empty());
        }
    }
    auto text = default_stream_text().encodeObject(a);
    auto at = text.find("\"Label\"");
    LO6RS_TEST_CHECK(at != std::string::npos);
    text.insert(at, "\"Future\" = 99;\n    ");
    CProfileNode target;
    std::istringstream in(text);
    default_stream_text().readObjectPermissive<CProfileNode>(in, text.size(), target);
    LO6RS_TEST_CHECK(target.m_label == a.m_label && target.genericProperties().size() == 1);
}
static void text_layout_and_recovery() {
    CProfileNode a, b;
    a.m_pLink = &b;
    b.m_pLink = &a;
    auto config = CDocumentConfiguration::text();
    auto& text = std::get<CStreamConfiguration>(config.m_profile);
    text.m_pCollections = text_collection(TextCollectionLayout::COMPACT);
    CCompiledDocumentFormat compact(config);
    std::stringstream out;
    compact.writeGraph(out, a);
    LO6RS_TEST_CHECK(out.str().find("[[12;34;];[];[-56;];]") != std::string::npos);
    auto graph = compact.readGraphStrict(out);
    auto& r = dynamic_cast<CProfileNode&>(graph.root());
    LO6RS_TEST_CHECK(r.m_numbers == a.m_numbers && r.m_pLink->m_pLink == &r);
    // Different whitespace, same scanner, type grammar and opaque field semantics.
    auto bytes = out.str();
    auto pos = bytes.find("\"Label\"");
    LO6RS_TEST_CHECK(pos != std::string::npos);
    bytes.insert(pos, "\"Future\" = [\"a;[b]\";[12;];];\n    ");
    std::istringstream unknown(bytes);
    LO6RS_TEST_THROWS(compact.readGraphStrict(unknown));
    std::istringstream recover(bytes);
    auto preserved = compact.readGraphPermissive<CProfileNode>(recover);
    LO6RS_TEST_CHECK(preserved.root().genericProperties().size() == 1);
    std::stringstream saved;
    compact.writeGraph(saved, preserved);
    auto again = default_stream_text().readGraphPermissive<CProfileNode>(saved);
    LO6RS_TEST_CHECK(again.root().genericProperties().size() == 1 &&
                     again.root().genericProperties()[0] ==
                         preserved.root().genericProperties()[0]);
    // A missing root class can also be reconstructed under an explicit base.
    CProfileNode leaf;
    std::stringstream known;
    compact.writeGraph(known, leaf);
    auto missing = known.str();
    auto label = missing.find("ProfileNode");
    LO6RS_TEST_CHECK(label != std::string::npos);
    missing.replace(label, std::string("ProfileNode").size(), "FutureNode");
    CContext recovery;
    recovery.m_pUnknownRootBase = &CProfileNode::staticClassInfo();
    std::istringstream absent(missing);
    auto unknown_graph = compact.readGraphPermissive<CProfileNode>(absent, recovery);
    LO6RS_TEST_CHECK(dynamic_cast<CProfileNode*>(&unknown_graph.root()) &&
                     unknown_graph.root().genericData()->m_unknownClassName == "FutureNode");
    recovery.m_unknownClasses = UnknownClassPolicy::PRESERVE;
    std::stringstream reexport;
    compact.writeGraph(reexport, unknown_graph, recovery);
    LO6RS_TEST_CHECK(reexport.str() == missing);
    // A custom value encoding does not inherit opaque compatibility implicitly.
    text.m_values.m_pStrings = hex_text_string(terminated_string());
    CCompiledDocumentFormat custom(config);
    std::istringstream unsafe(bytes);
    LO6RS_TEST_THROWS(custom.readGraphPermissive<CProfileNode>(unsafe));
    std::stringstream rejected;
    LO6RS_TEST_THROWS(custom.writeGraph(rejected, preserved));
    text.m_values.m_pStrings = quoted_string();
    text.m_values.m_pBooleans = integer_boolean(decimal_integer(), 1, 7, 9);
    CCompiledDocumentFormat custom_boolean(config);
    std::istringstream unsafe_boolean(bytes);
    LO6RS_TEST_THROWS(custom_boolean.readGraphPermissive<CProfileNode>(unsafe_boolean));
    std::stringstream rejected_boolean;
    LO6RS_TEST_THROWS(custom_boolean.writeGraph(rejected_boolean, preserved));
    text.m_pCollections = marked_collection('[', '+', ']');
    LO6RS_TEST_THROWS(CCompiledDocumentFormat(config));
}
static void text_syntax() {
    CProfileNode a, b;
    a.m_pLink = &b;
    b.m_pLink = &a;
    auto config = CDocumentConfiguration::text();
    auto& text = std::get<CStreamConfiguration>(config.m_profile);
    text.m_textSyntax = CTextSyntax{'[', ']', '{', '}', ':', ',', "  "};
    CCompiledDocumentFormat alternative(config);
    std::stringstream out;
    alternative.writeGraph(out, a);
    auto bytes = out.str();
    LO6RS_TEST_CHECK(bytes.find("\"ProfileNode\" 0x00000001 [") != std::string::npos);
    LO6RS_TEST_CHECK(bytes.find("\"Numbers\" : {") != std::string::npos);
    LO6RS_TEST_CHECK(bytes.find("a;[b]{c}") != std::string::npos);
    auto graph = alternative.readGraphStrict(out);
    auto& root = dynamic_cast<CProfileNode&>(graph.root());
    LO6RS_TEST_CHECK(root.m_pLink->m_pLink == &root && root.m_numbers == a.m_numbers &&
                     root.m_label == a.m_label);
    std::istringstream wrong(bytes);
    LO6RS_TEST_THROWS(default_stream_text().readGraphStrict(wrong));
    std::istringstream opaque(bytes);
    LO6RS_TEST_THROWS(alternative.readGraphPermissive<CProfileNode>(opaque));
    CProfileNode leaf;
    std::stringstream tree;
    alternative.writeTree(tree, leaf);
    auto restored_ptr = std::dynamic_pointer_cast<CProfileNode>(alternative.readTreeStrict(tree));
    LO6RS_TEST_CHECK(restored_ptr && restored_ptr->m_numbers == leaf.m_numbers);
    auto bad = bytes;
    bad[bad.find(" : ") + 1] = '=';
    std::istringstream malformed(bad);
    LO6RS_TEST_THROWS(alternative.readGraphStrict(malformed));
    text.m_textSyntax->m_collectionOpen = '[';
    LO6RS_TEST_THROWS(CCompiledDocumentFormat(config));
    text.m_textSyntax = CTextSyntax{};
    text.m_textSyntax->m_indentation = "x";
    LO6RS_TEST_THROWS(CCompiledDocumentFormat(config));
    auto wire = CDocumentConfiguration::wire();
    std::get<CStreamConfiguration>(wire.m_profile).m_textSyntax = CTextSyntax{};
    LO6RS_TEST_THROWS(CCompiledDocumentFormat(wire));
}
static void graph_envelopes() {
    CProfileNode a, b;
    a.m_pLink = &b;
    b.m_pLink = &a;
    LO6RS_TEST_CHECK(table_graph_envelope()->bodyMode() == StreamGraphBodyMode::STREAMED);
    LO6RS_TEST_CHECK(
        std::get<CStreamConfiguration>(CDocumentConfiguration::wire().m_profile).m_pGraphEnvelope ==
        table_graph_envelope());
    auto envelope_ptr =
        framed_graph_envelope(network_index32(), length_framed_field(varuint_index()));
    auto wire = CDocumentConfiguration::wire();
    std::get<CStreamConfiguration>(wire.m_profile).m_pGraphEnvelope = envelope_ptr;
    auto binary = CDocumentConfiguration::binary();
    auto& bin = std::get<CBinaryConfiguration>(binary.m_profile);
    bin.m_pGraphEnvelope = envelope_ptr;
    LO6RS_TEST_THROWS(CCompiledDocumentFormat(binary)); // distinct revision for changed envelope
    bin.m_revision = 2;
    for (const auto& c : {wire, binary}) {
        CCompiledDocumentFormat custom(c);
        std::stringstream out;
        custom.writeGraph(out, a);
        auto bytes = out.str();
        auto graph = custom.readGraphStrict(out);
        auto& root = dynamic_cast<CProfileNode&>(graph.root());
        LO6RS_TEST_CHECK(root.m_pLink && root.m_pLink->m_pLink == &root &&
                         root.m_numbers == a.m_numbers);
        for (std::size_t n = 0; n < bytes.size(); ++n) {
            std::istringstream truncated(bytes.substr(0, n));
            LO6RS_TEST_THROWS(custom.readGraphStrict(truncated));
        }
        CContext limited;
        limited.m_maxCollection = 1;
        std::istringstream too_many(bytes);
        LO6RS_TEST_THROWS(custom.readGraphStrict(too_many, limited));
        CContext address;
        address.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
        std::stringstream ids;
        custom.writeGraph(ids, a, address);
        auto addressed = custom.readGraphStrict(ids, address);
        auto& addressed_root = dynamic_cast<CProfileNode&>(addressed.root());
        LO6RS_TEST_CHECK(addressed_root.m_pLink->m_pLink == &addressed_root);
    }
    auto text = CDocumentConfiguration::text();
    std::get<CStreamConfiguration>(text.m_profile).m_pGraphEnvelope = envelope_ptr;
    LO6RS_TEST_THROWS(CCompiledDocumentFormat(text));
    LO6RS_TEST_THROWS(framed_graph_envelope(network_index32(), positional_field()));
}
int main() {
    try {
        defaults();
        forest_sections();
        direct_objects();
        text_layout_and_recovery();
        text_syntax();
        graph_envelopes();
        std::cout << "stream profile tests passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
