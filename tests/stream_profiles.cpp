#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const CError&) {                                                                   \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct ProfileNode : CObject {
    std::string label = "a;[b]{c}";
    std::vector<std::vector<int>> numbers{{12, 34}, {}, {-56}};
    ProfileNode* link = nullptr;
    LO6RS_DECLARE_CLASS(ProfileNode, CObject);
};
LO6RS_BEGIN_CLASS(ProfileNode, "ProfileNode")
LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_PROPERTY(numbers, "Numbers",
               sequence_type<std::vector<int>>(sequence_type<int>(integer_type<int>())));
LO6RS_PROPERTY(link, "Link", object_pointer_type<ProfileNode>());
LO6RS_END_CLASS()
struct OtherProfile : CObject {
    LO6RS_DECLARE_CLASS(OtherProfile, CObject);
};
LO6RS_BEGIN_CLASS(OtherProfile, "OtherProfile")
LO6RS_END_CLASS()
static void defaults() {
    ProfileNode a, b;
    a.link = &b;
    b.link = &a;
    for (const auto* f :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::stringstream out;
        f->write_graph(out, a);
        auto graph = f->read_graph_strict(out);
        auto& r = dynamic_cast<ProfileNode&>(graph.root());
        CHECK(r.label == a.label && r.numbers == a.numbers && r.link->link == &r);
        std::stringstream old;
        if (f == &default_stream_binary())
            default_binary_format().write_graph(old, a);
        else
            write_graph(old, a, f == &default_stream_text() ? format<CText>() : format<CWire>());
        CHECK(out.str() == old.str());
        ProfileNode tree;
        std::stringstream bytes;
        f->write_tree(bytes, tree);
        auto result = std::dynamic_pointer_cast<ProfileNode>(f->read_tree_strict(bytes));
        CHECK(result && result->numbers == tree.numbers && !result->link);
    }
    CCompiledDocumentFormat packed(CDocumentConfiguration::packed());
    std::stringstream out, old;
    packed.write_graph(out, a);
    write_graph(old, a, format<CBinary>());
    CHECK(out.str() == old.str());
}
// The public bounded API must not seek even when Binary dictionaries are present.
class NonseekableInput : public std::stringbuf {
protected:
    pos_type seekoff(off_type, std::ios_base::seekdir, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
    pos_type seekpos(pos_type, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }

public:
    explicit NonseekableInput(std::string data) : std::stringbuf(std::move(data), std::ios::in) {}
};
static void forest_sections() {
    ProfileNode a, b;
    a.label = "shared";
    b.label = a.label;
    b.numbers = {{99}};
    const CObject* roots[] = {&a, &b};
    const CObject* duplicate[] = {&a, &a};
    const CObject* null_root[] = {nullptr};
    CCompiledDocumentFormat packed(CDocumentConfiguration::packed());
    for (const auto* f : {&default_stream_text(), &default_stream_binary(), &default_stream_wire(),
                          static_cast<const CCompiledDocumentFormat*>(&packed)}) {
        auto bytes = f->encode_tree_section(roots);
        NonseekableInput source(bytes + "sentinel");
        std::istream in(&source);
        auto result = f->read_tree_section_strict(in, bytes.size());
        CHECK(result.size() == 2 && result[0] != result[1]);
        CHECK(dynamic_cast<ProfileNode&>(*result[0]).label == a.label);
        CHECK(dynamic_cast<ProfileNode&>(*result[1]).numbers == b.numbers);
        CHECK(in.peek() == 's');
        auto empty = f->encode_tree_section({});
        if (f == &default_stream_binary()) {
            std::istringstream inspect(empty);
            CHECK(default_binary_format().inspect(inspect).m_classes.empty());
        }
        std::istringstream empty_in(empty + "sentinel");
        CHECK(f->read_tree_section_strict(empty_in, empty.size()).empty());
        CHECK(empty_in.peek() == 's');
        THROWS(f->encode_tree_section(duplicate));
        THROWS(f->encode_tree_section(null_root));
        a.link = &b;
        THROWS(f->encode_tree_section(roots));
        a.link = nullptr;
        CContext limited;
        limited.m_maxGraphBytes = bytes.size() - 1;
        std::istringstream too_large(bytes);
        THROWS(f->read_tree_section_strict(too_large, bytes.size(), limited));
        std::istringstream truncated(bytes.substr(0, bytes.size() - 1));
        THROWS(f->read_tree_section_strict(truncated, bytes.size()));
        std::stringstream one;
        f->write_tree(one, a);
        const CObject* single[] = {&a};
        CHECK(f->encode_tree_section(single) == one.str());
    }
    auto text = default_stream_text().encode_tree_section(roots);
    auto at = text.find("\"Label\"");
    CHECK(at != std::string::npos);
    text.insert(at, "\"Future\" = 99;\n    ");
    std::istringstream in(text);
    auto recovered =
        default_stream_text().read_tree_section_permissive<ProfileNode>(in, text.size());
    CHECK(recovered.size() == 2 && recovered[0]->genericProperties().size() == 1);
}
static void direct_objects() {
    ProfileNode a;
    a.label = "new";
    a.numbers = {{123}};
    CCompiledDocumentFormat packed(CDocumentConfiguration::packed());
    for (const auto* f : {&default_stream_text(), &default_stream_binary(), &default_stream_wire(),
                          static_cast<const CCompiledDocumentFormat*>(&packed)}) {
        auto bytes = f->encodeObject(a);
        ProfileNode target;
        auto original = target.label;
        std::istringstream extra(bytes + "!");
        THROWS(f->read_object_strict(extra, bytes.size() + 1, target));
        CHECK(target.label == original && target.numbers != a.numbers);
        std::istringstream truncated(bytes.substr(0, bytes.size() - 1));
        THROWS(f->read_object_strict(truncated, bytes.size(), target));
        CHECK(target.label == original && target.numbers != a.numbers);
        NonseekableInput source(bytes + "sentinel");
        std::istream in(&source);
        f->read_object_strict(in, bytes.size(), target);
        CHECK(target.label == a.label && target.numbers == a.numbers && in.peek() == 's');
        if (f != &default_stream_binary()) {
            std::ostringstream legacy;
            write_object(legacy, a,
                         f == &default_stream_text()   ? format<CText>()
                         : f == &default_stream_wire() ? format<CWire>()
                                                       : format<CBinary>());
            CHECK(legacy.str() == bytes);
        } else {
            std::istringstream wrong(bytes);
            THROWS(f->read_tree_strict(wrong));
            std::stringstream tree;
            f->write_tree(tree, a);
            THROWS(f->read_object_strict(tree, tree.str().size(), target));
            OtherProfile base;
            std::istringstream mismatch(bytes);
            THROWS(f->read_object_strict(mismatch, bytes.size(), base));
            std::istringstream inspect(bytes);
            CHECK(!default_binary_format().inspect(inspect).m_classes.empty());
        }
    }
    auto text = default_stream_text().encodeObject(a);
    auto at = text.find("\"Label\"");
    CHECK(at != std::string::npos);
    text.insert(at, "\"Future\" = 99;\n    ");
    ProfileNode target;
    std::istringstream in(text);
    default_stream_text().read_object_permissive<ProfileNode>(in, text.size(), target);
    CHECK(target.label == a.label && target.genericProperties().size() == 1);
}
static void text_layout_and_recovery() {
    ProfileNode a, b;
    a.link = &b;
    b.link = &a;
    auto config = CDocumentConfiguration::text();
    auto& text = std::get<CStreamConfiguration>(config.m_profile);
    text.m_pCollections = text_collection(TextCollectionLayout::COMPACT);
    CCompiledDocumentFormat compact(config);
    std::stringstream out;
    compact.write_graph(out, a);
    CHECK(out.str().find("[[12;34;];[];[-56;];]") != std::string::npos);
    auto graph = compact.read_graph_strict(out);
    auto& r = dynamic_cast<ProfileNode&>(graph.root());
    CHECK(r.numbers == a.numbers && r.link->link == &r);
    // Different whitespace, same scanner, type grammar and opaque field semantics.
    auto bytes = out.str();
    auto pos = bytes.find("\"Label\"");
    CHECK(pos != std::string::npos);
    bytes.insert(pos, "\"Future\" = [\"a;[b]\";[12;];];\n    ");
    std::istringstream unknown(bytes);
    THROWS(compact.read_graph_strict(unknown));
    std::istringstream recover(bytes);
    auto preserved = compact.read_graph_permissive<ProfileNode>(recover);
    CHECK(preserved.root().genericProperties().size() == 1);
    std::stringstream saved;
    compact.write_graph(saved, preserved);
    auto again = default_stream_text().read_graph_permissive<ProfileNode>(saved);
    CHECK(again.root().genericProperties().size() == 1 &&
          again.root().genericProperties()[0] == preserved.root().genericProperties()[0]);
    // A missing root class can also be reconstructed under an explicit base.
    ProfileNode leaf;
    std::stringstream known;
    compact.write_graph(known, leaf);
    auto missing = known.str();
    auto label = missing.find("ProfileNode");
    CHECK(label != std::string::npos);
    missing.replace(label, std::string("ProfileNode").size(), "FutureNode");
    CContext recovery;
    recovery.m_pUnknownRootBase = &ProfileNode::staticClassInfo();
    std::istringstream absent(missing);
    auto unknown_graph = compact.read_graph_permissive<ProfileNode>(absent, recovery);
    CHECK(dynamic_cast<ProfileNode*>(&unknown_graph.root()) &&
          unknown_graph.root().genericData()->m_unknownClassName == "FutureNode");
    recovery.m_unknownClasses = UnknownClassPolicy::PRESERVE;
    std::stringstream reexport;
    compact.write_graph(reexport, unknown_graph, recovery);
    CHECK(reexport.str() == missing);
    // A custom value encoding does not inherit opaque compatibility implicitly.
    text.m_values.m_pStrings = hex_text_string(terminated_string());
    CCompiledDocumentFormat custom(config);
    std::istringstream unsafe(bytes);
    THROWS(custom.read_graph_permissive<ProfileNode>(unsafe));
    std::stringstream rejected;
    THROWS(custom.write_graph(rejected, preserved));
    text.m_pCollections = marked_collection('[', '+', ']');
    THROWS(CCompiledDocumentFormat(config));
}
static void text_syntax() {
    ProfileNode a, b;
    a.link = &b;
    b.link = &a;
    auto config = CDocumentConfiguration::text();
    auto& text = std::get<CStreamConfiguration>(config.m_profile);
    text.m_textSyntax = CTextSyntax{'[', ']', '{', '}', ':', ',', "  "};
    CCompiledDocumentFormat alternative(config);
    std::stringstream out;
    alternative.write_graph(out, a);
    auto bytes = out.str();
    CHECK(bytes.find("\"ProfileNode\" 0x00000001 [") != std::string::npos);
    CHECK(bytes.find("\"Numbers\" : {") != std::string::npos);
    CHECK(bytes.find("a;[b]{c}") != std::string::npos);
    auto graph = alternative.read_graph_strict(out);
    auto& root = dynamic_cast<ProfileNode&>(graph.root());
    CHECK(root.link->link == &root && root.numbers == a.numbers && root.label == a.label);
    std::istringstream wrong(bytes);
    THROWS(default_stream_text().read_graph_strict(wrong));
    std::istringstream opaque(bytes);
    THROWS(alternative.read_graph_permissive<ProfileNode>(opaque));
    ProfileNode leaf;
    std::stringstream tree;
    alternative.write_tree(tree, leaf);
    auto restored = std::dynamic_pointer_cast<ProfileNode>(alternative.read_tree_strict(tree));
    CHECK(restored && restored->numbers == leaf.numbers);
    auto bad = bytes;
    bad[bad.find(" : ") + 1] = '=';
    std::istringstream malformed(bad);
    THROWS(alternative.read_graph_strict(malformed));
    text.m_textSyntax->m_collectionOpen = '[';
    THROWS(CCompiledDocumentFormat(config));
    text.m_textSyntax = CTextSyntax{};
    text.m_textSyntax->m_indentation = "x";
    THROWS(CCompiledDocumentFormat(config));
    auto wire = CDocumentConfiguration::wire();
    std::get<CStreamConfiguration>(wire.m_profile).m_textSyntax = CTextSyntax{};
    THROWS(CCompiledDocumentFormat(wire));
}
static void graph_envelopes() {
    ProfileNode a, b;
    a.link = &b;
    b.link = &a;
    CHECK(table_graph_envelope()->bodyMode() == StreamGraphBodyMode::STREAMED);
    CHECK(std::get<CStreamConfiguration>(CDocumentConfiguration::wire().m_profile).m_pGraphEnvelope ==
          table_graph_envelope());
    auto envelope = framed_graph_envelope(network_index32(), length_framed_field(varuint_index()));
    auto wire = CDocumentConfiguration::wire();
    std::get<CStreamConfiguration>(wire.m_profile).m_pGraphEnvelope = envelope;
    auto binary = CDocumentConfiguration::binary();
    auto& bin = std::get<CBinaryConfiguration>(binary.m_profile);
    bin.m_pGraphEnvelope = envelope;
    THROWS(CCompiledDocumentFormat(binary)); // distinct revision for changed envelope
    bin.m_revision = 2;
    for (const auto& c : {wire, binary}) {
        CCompiledDocumentFormat custom(c);
        std::stringstream out;
        custom.write_graph(out, a);
        auto bytes = out.str();
        auto graph = custom.read_graph_strict(out);
        auto& root = dynamic_cast<ProfileNode&>(graph.root());
        CHECK(root.link && root.link->link == &root && root.numbers == a.numbers);
        for (std::size_t n = 0; n < bytes.size(); ++n) {
            std::istringstream truncated(bytes.substr(0, n));
            THROWS(custom.read_graph_strict(truncated));
        }
        CContext limited;
        limited.m_maxCollection = 1;
        std::istringstream too_many(bytes);
        THROWS(custom.read_graph_strict(too_many, limited));
        CContext address;
        address.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
        std::stringstream ids;
        custom.write_graph(ids, a, address);
        auto addressed = custom.read_graph_strict(ids, address);
        auto& addressed_root = dynamic_cast<ProfileNode&>(addressed.root());
        CHECK(addressed_root.link->link == &addressed_root);
    }
    auto text = CDocumentConfiguration::text();
    std::get<CStreamConfiguration>(text.m_profile).m_pGraphEnvelope = envelope;
    THROWS(CCompiledDocumentFormat(text));
    THROWS(framed_graph_envelope(network_index32(), positional_field()));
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
