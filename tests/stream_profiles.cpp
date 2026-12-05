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
struct CProfileNode : CObject {
    std::string label = "a;[b]{c}";
    std::vector<std::vector<int>> numbers{{12, 34}, {}, {-56}};
    CProfileNode* link = nullptr;
    LO6RS_DECLARE_CLASS(CProfileNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CProfileNode, "ProfileNode", "ProfileNode")
LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_PROPERTY(numbers, "Numbers",
               sequence_type<std::vector<int>>(sequence_type<int>(integer_type<int>())));
LO6RS_PROPERTY(link, "Link", object_pointer_type<CProfileNode>());
LO6RS_END_CLASS()
struct COtherProfile : CObject {
    LO6RS_DECLARE_CLASS(COtherProfile, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(COtherProfile, "OtherProfile", "OtherProfile")
LO6RS_END_CLASS()
static void defaults() {
    CProfileNode a, b;
    a.link = &b;
    b.link = &a;
    for (const auto* f :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::stringstream out;
        f->writeGraph(out, a);
        auto graph = f->readGraphStrict(out);
        auto& r = dynamic_cast<CProfileNode&>(graph.root());
        CHECK(r.label == a.label && r.numbers == a.numbers && r.link->link == &r);
        std::stringstream old;
        if (f == &default_stream_binary())
            default_binary_format().writeGraph(old, a);
        else
            write_graph(old, a, f == &default_stream_text() ? format<CText>() : format<CWire>());
        CHECK(out.str() == old.str());
        CProfileNode tree;
        std::stringstream bytes;
        f->writeTree(bytes, tree);
        auto result = std::dynamic_pointer_cast<CProfileNode>(f->readTreeStrict(bytes));
        CHECK(result && result->numbers == tree.numbers && !result->link);
    }
    CCompiledDocumentFormat packed(CDocumentConfiguration::packed());
    std::stringstream out, old;
    packed.writeGraph(out, a);
    write_graph(old, a, format<CBinary>());
    CHECK(out.str() == old.str());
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
    a.label = "shared";
    b.label = a.label;
    b.numbers = {{99}};
    const CObject* roots[] = {&a, &b};
    const CObject* duplicate[] = {&a, &a};
    const CObject* null_root[] = {nullptr};
    CCompiledDocumentFormat packed(CDocumentConfiguration::packed());
    for (const auto* f : {&default_stream_text(), &default_stream_binary(), &default_stream_wire(),
                          static_cast<const CCompiledDocumentFormat*>(&packed)}) {
        auto bytes = f->encodeTreeSection(roots);
        CNonseekableInput source(bytes + "sentinel");
        std::istream in(&source);
        auto result = f->readTreeSectionStrict(in, bytes.size());
        CHECK(result.size() == 2 && result[0] != result[1]);
        CHECK(dynamic_cast<CProfileNode&>(*result[0]).label == a.label);
        CHECK(dynamic_cast<CProfileNode&>(*result[1]).numbers == b.numbers);
        CHECK(in.peek() == 's');
        auto empty = f->encodeTreeSection({});
        if (f == &default_stream_binary()) {
            std::istringstream inspect(empty);
            CHECK(default_binary_format().inspect(inspect).m_classes.empty());
        }
        std::istringstream empty_in(empty + "sentinel");
        CHECK(f->readTreeSectionStrict(empty_in, empty.size()).empty());
        CHECK(empty_in.peek() == 's');
        THROWS(f->encodeTreeSection(duplicate));
        THROWS(f->encodeTreeSection(null_root));
        a.link = &b;
        THROWS(f->encodeTreeSection(roots));
        a.link = nullptr;
        CContext limited;
        limited.m_maxGraphBytes = bytes.size() - 1;
        std::istringstream too_large(bytes);
        THROWS(f->readTreeSectionStrict(too_large, bytes.size(), limited));
        std::istringstream truncated(bytes.substr(0, bytes.size() - 1));
        THROWS(f->readTreeSectionStrict(truncated, bytes.size()));
        std::stringstream one;
        f->writeTree(one, a);
        const CObject* single[] = {&a};
        CHECK(f->encodeTreeSection(single) == one.str());
    }
    auto text = default_stream_text().encodeTreeSection(roots);
    auto at = text.find("\"Label\"");
    CHECK(at != std::string::npos);
    text.insert(at, "\"Future\" = 99;\n    ");
    std::istringstream in(text);
    auto recovered =
        default_stream_text().readTreeSectionPermissive<CProfileNode>(in, text.size());
    CHECK(recovered.size() == 2 && recovered[0]->genericProperties().size() == 1);
}
static void direct_objects() {
    CProfileNode a;
    a.label = "new";
    a.numbers = {{123}};
    CCompiledDocumentFormat packed(CDocumentConfiguration::packed());
    for (const auto* f : {&default_stream_text(), &default_stream_binary(), &default_stream_wire(),
                          static_cast<const CCompiledDocumentFormat*>(&packed)}) {
        auto bytes = f->encodeObject(a);
        CProfileNode target;
        auto original = target.label;
        std::istringstream extra(bytes + "!");
        THROWS(f->readObjectStrict(extra, bytes.size() + 1, target));
        CHECK(target.label == original && target.numbers != a.numbers);
        std::istringstream truncated(bytes.substr(0, bytes.size() - 1));
        THROWS(f->readObjectStrict(truncated, bytes.size(), target));
        CHECK(target.label == original && target.numbers != a.numbers);
        CNonseekableInput source(bytes + "sentinel");
        std::istream in(&source);
        f->readObjectStrict(in, bytes.size(), target);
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
            THROWS(f->readTreeStrict(wrong));
            std::stringstream tree;
            f->writeTree(tree, a);
            THROWS(f->readObjectStrict(tree, tree.str().size(), target));
            COtherProfile base;
            std::istringstream mismatch(bytes);
            THROWS(f->readObjectStrict(mismatch, bytes.size(), base));
            std::istringstream inspect(bytes);
            CHECK(!default_binary_format().inspect(inspect).m_classes.empty());
        }
    }
    auto text = default_stream_text().encodeObject(a);
    auto at = text.find("\"Label\"");
    CHECK(at != std::string::npos);
    text.insert(at, "\"Future\" = 99;\n    ");
    CProfileNode target;
    std::istringstream in(text);
    default_stream_text().readObjectPermissive<CProfileNode>(in, text.size(), target);
    CHECK(target.label == a.label && target.genericProperties().size() == 1);
}
static void text_layout_and_recovery() {
    CProfileNode a, b;
    a.link = &b;
    b.link = &a;
    auto config = CDocumentConfiguration::text();
    auto& text = std::get<CStreamConfiguration>(config.m_profile);
    text.m_pCollections = text_collection(TextCollectionLayout::COMPACT);
    CCompiledDocumentFormat compact(config);
    std::stringstream out;
    compact.writeGraph(out, a);
    CHECK(out.str().find("[[12;34;];[];[-56;];]") != std::string::npos);
    auto graph = compact.readGraphStrict(out);
    auto& r = dynamic_cast<CProfileNode&>(graph.root());
    CHECK(r.numbers == a.numbers && r.link->link == &r);
    // Different whitespace, same scanner, type grammar and opaque field semantics.
    auto bytes = out.str();
    auto pos = bytes.find("\"Label\"");
    CHECK(pos != std::string::npos);
    bytes.insert(pos, "\"Future\" = [\"a;[b]\";[12;];];\n    ");
    std::istringstream unknown(bytes);
    THROWS(compact.readGraphStrict(unknown));
    std::istringstream recover(bytes);
    auto preserved = compact.readGraphPermissive<CProfileNode>(recover);
    CHECK(preserved.root().genericProperties().size() == 1);
    std::stringstream saved;
    compact.writeGraph(saved, preserved);
    auto again = default_stream_text().readGraphPermissive<CProfileNode>(saved);
    CHECK(again.root().genericProperties().size() == 1 &&
          again.root().genericProperties()[0] == preserved.root().genericProperties()[0]);
    // A missing root class can also be reconstructed under an explicit base.
    CProfileNode leaf;
    std::stringstream known;
    compact.writeGraph(known, leaf);
    auto missing = known.str();
    auto label = missing.find("ProfileNode");
    CHECK(label != std::string::npos);
    missing.replace(label, std::string("ProfileNode").size(), "FutureNode");
    CContext recovery;
    recovery.m_pUnknownRootBase = &CProfileNode::staticClassInfo();
    std::istringstream absent(missing);
    auto unknown_graph = compact.readGraphPermissive<CProfileNode>(absent, recovery);
    CHECK(dynamic_cast<CProfileNode*>(&unknown_graph.root()) &&
          unknown_graph.root().genericData()->m_unknownClassName == "FutureNode");
    recovery.m_unknownClasses = UnknownClassPolicy::PRESERVE;
    std::stringstream reexport;
    compact.writeGraph(reexport, unknown_graph, recovery);
    CHECK(reexport.str() == missing);
    // A custom value encoding does not inherit opaque compatibility implicitly.
    text.m_values.m_pStrings = hex_text_string(terminated_string());
    CCompiledDocumentFormat custom(config);
    std::istringstream unsafe(bytes);
    THROWS(custom.readGraphPermissive<CProfileNode>(unsafe));
    std::stringstream rejected;
    THROWS(custom.writeGraph(rejected, preserved));
    text.m_pCollections = marked_collection('[', '+', ']');
    THROWS(CCompiledDocumentFormat(config));
}
static void text_syntax() {
    CProfileNode a, b;
    a.link = &b;
    b.link = &a;
    auto config = CDocumentConfiguration::text();
    auto& text = std::get<CStreamConfiguration>(config.m_profile);
    text.m_textSyntax = CTextSyntax{'[', ']', '{', '}', ':', ',', "  "};
    CCompiledDocumentFormat alternative(config);
    std::stringstream out;
    alternative.writeGraph(out, a);
    auto bytes = out.str();
    CHECK(bytes.find("\"ProfileNode\" 0x00000001 [") != std::string::npos);
    CHECK(bytes.find("\"Numbers\" : {") != std::string::npos);
    CHECK(bytes.find("a;[b]{c}") != std::string::npos);
    auto graph = alternative.readGraphStrict(out);
    auto& root = dynamic_cast<CProfileNode&>(graph.root());
    CHECK(root.link->link == &root && root.numbers == a.numbers && root.label == a.label);
    std::istringstream wrong(bytes);
    THROWS(default_stream_text().readGraphStrict(wrong));
    std::istringstream opaque(bytes);
    THROWS(alternative.readGraphPermissive<CProfileNode>(opaque));
    CProfileNode leaf;
    std::stringstream tree;
    alternative.writeTree(tree, leaf);
    auto restored = std::dynamic_pointer_cast<CProfileNode>(alternative.readTreeStrict(tree));
    CHECK(restored && restored->numbers == leaf.numbers);
    auto bad = bytes;
    bad[bad.find(" : ") + 1] = '=';
    std::istringstream malformed(bad);
    THROWS(alternative.readGraphStrict(malformed));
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
    CProfileNode a, b;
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
        custom.writeGraph(out, a);
        auto bytes = out.str();
        auto graph = custom.readGraphStrict(out);
        auto& root = dynamic_cast<CProfileNode&>(graph.root());
        CHECK(root.link && root.link->link == &root && root.numbers == a.numbers);
        for (std::size_t n = 0; n < bytes.size(); ++n) {
            std::istringstream truncated(bytes.substr(0, n));
            THROWS(custom.readGraphStrict(truncated));
        }
        CContext limited;
        limited.m_maxCollection = 1;
        std::istringstream too_many(bytes);
        THROWS(custom.readGraphStrict(too_many, limited));
        CContext address;
        address.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
        std::stringstream ids;
        custom.writeGraph(ids, a, address);
        auto addressed = custom.readGraphStrict(ids, address);
        auto& addressed_root = dynamic_cast<CProfileNode&>(addressed.root());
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
