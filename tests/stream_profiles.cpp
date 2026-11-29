#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...) do { if (!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while (false)
#define THROWS(...) do { bool caught = false; try { (void)(__VA_ARGS__); } catch (const Error&) { caught = true; } CHECK(caught); } while (false)
struct ProfileNode : CObject {
    std::string label = "a;[b]{c}";
    std::vector<std::vector<int>> numbers{{12,34}, {}, {-56}};
    ProfileNode* link = nullptr;
    LO6RS_DECLARE_CLASS(ProfileNode, CObject);
};
LO6RS_BEGIN_CLASS(ProfileNode, "ProfileNode")
LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_PROPERTY(numbers, "Numbers", sequence_type<std::vector<int>>(sequence_type<int>(integer_type<int>())));
LO6RS_PROPERTY(link, "Link", object_pointer_type<ProfileNode>());
LO6RS_END_CLASS()
static void defaults() {
    ProfileNode a,b; a.link=&b; b.link=&a;
    for (const auto* f : {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::stringstream out;
        f->write_graph(out,a);
        auto graph = f->read_graph_strict(out);
        auto& r = dynamic_cast<ProfileNode&>(graph.root());
        CHECK(r.label == a.label && r.numbers == a.numbers && r.link->link == &r);
        std::stringstream old;
        if (f == &default_stream_binary()) default_binary_format().write_graph(old,a);
        else write_graph(old,a,f == &default_stream_text() ? format<Text>() : format<Wire>());
        CHECK(out.str() == old.str());
        ProfileNode tree;
        std::stringstream bytes;
        f->write_tree(bytes,tree);
        auto result = std::dynamic_pointer_cast<ProfileNode>(f->read_tree_strict(bytes));
        CHECK(result && result->numbers == tree.numbers && !result->link);
    }
    CompiledDocumentFormat packed(DocumentConfiguration::packed());
    std::stringstream out, old;
    packed.write_graph(out,a); write_graph(old,a,format<Binary>());
    CHECK(out.str() == old.str());
}
static void text_layout_and_recovery() {
    ProfileNode a,b; a.link=&b; b.link=&a;
    auto config = DocumentConfiguration::text();
    auto& text = std::get<StreamConfiguration>(config.profile);
    text.collections = text_collection(TextCollectionLayout::compact);
    CompiledDocumentFormat compact(config);
    std::stringstream out;
    compact.write_graph(out,a);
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
    CHECK(preserved.root().generic_properties().size() == 1);
    std::stringstream saved;
    compact.write_graph(saved,preserved);
    auto again = default_stream_text().read_graph_permissive<ProfileNode>(saved);
    CHECK(again.root().generic_properties().size() == 1 && again.root().generic_properties()[0] == preserved.root().generic_properties()[0]);
    // A missing root class can also be reconstructed under an explicit base.
    ProfileNode leaf;
    std::stringstream known;
    compact.write_graph(known,leaf);
    auto missing = known.str();
    auto label = missing.find("ProfileNode");
    CHECK(label != std::string::npos);
    missing.replace(label, std::string("ProfileNode").size(), "FutureNode");
    Context recovery; recovery.unknown_root_base = &ProfileNode::static_class_info();
    std::istringstream absent(missing);
    auto unknown_graph = compact.read_graph_permissive<ProfileNode>(absent,recovery);
    CHECK(dynamic_cast<ProfileNode*>(&unknown_graph.root()) && unknown_graph.root().generic_data()->unknown_class_name == "FutureNode");
    recovery.unknown_classes = UnknownClassPolicy::preserve;
    std::stringstream reexport;
    compact.write_graph(reexport,unknown_graph,recovery);
    CHECK(reexport.str() == missing);
    // A custom value encoding does not inherit opaque compatibility implicitly.
    text.values.strings = hex_text_string(terminated_string());
    CompiledDocumentFormat custom(config);
    std::istringstream unsafe(bytes);
    THROWS(custom.read_graph_permissive<ProfileNode>(unsafe));
    std::stringstream rejected;
    THROWS(custom.write_graph(rejected,preserved));
    text.collections = marked_collection('[','+',']');
    THROWS(CompiledDocumentFormat(config));
}
static void text_syntax() {
    ProfileNode a,b; a.link=&b; b.link=&a;
    auto config = DocumentConfiguration::text();
    auto& text = std::get<StreamConfiguration>(config.profile);
    text.text_syntax = TextSyntax{'[',']','{','}',':',',',"  "};
    CompiledDocumentFormat alternative(config);
    std::stringstream out;
    alternative.write_graph(out,a);
    auto bytes = out.str();
    CHECK(bytes.find("\"ProfileNode\" 0x00000001 [") != std::string::npos);
    CHECK(bytes.find("\"Numbers\" : {") != std::string::npos);
    CHECK(bytes.find("a;[b]{c}") != std::string::npos);
    auto graph = alternative.read_graph_strict(out);
    auto& root = dynamic_cast<ProfileNode&>(graph.root());
    CHECK(root.link->link == &root && root.numbers == a.numbers && root.label == a.label);
    std::istringstream wrong(bytes); THROWS(default_stream_text().read_graph_strict(wrong));
    std::istringstream opaque(bytes); THROWS(alternative.read_graph_permissive<ProfileNode>(opaque));
    ProfileNode leaf;
    std::stringstream tree;
    alternative.write_tree(tree,leaf);
    auto restored=std::dynamic_pointer_cast<ProfileNode>(alternative.read_tree_strict(tree));
    CHECK(restored && restored->numbers == leaf.numbers);
    auto bad=bytes;
    bad[bad.find(" : ")+1]='=';
    std::istringstream malformed(bad); THROWS(alternative.read_graph_strict(malformed));
    text.text_syntax->collection_open='[';
    THROWS(CompiledDocumentFormat(config));
    text.text_syntax=TextSyntax{}; text.text_syntax->indentation="x";
    THROWS(CompiledDocumentFormat(config));
    auto wire=DocumentConfiguration::wire();
    std::get<StreamConfiguration>(wire.profile).text_syntax=TextSyntax{};
    THROWS(CompiledDocumentFormat(wire));
}
static void graph_envelopes() {
    ProfileNode a,b; a.link=&b; b.link=&a;
    CHECK(table_graph_envelope()->body_mode() == StreamGraphBodyMode::streamed);
    CHECK(std::get<StreamConfiguration>(DocumentConfiguration::wire().profile).graph_envelope == table_graph_envelope());
    auto envelope = framed_graph_envelope(network_index32(), length_framed_field(varuint_index()));
    auto wire = DocumentConfiguration::wire();
    std::get<StreamConfiguration>(wire.profile).graph_envelope = envelope;
    auto binary = DocumentConfiguration::binary();
    auto& bin = std::get<BinaryConfiguration>(binary.profile);
    bin.graph_envelope = envelope;
    THROWS(CompiledDocumentFormat(binary)); // distinct revision for changed envelope
    bin.revision = 2;
    for (const auto& c : {wire,binary}) {
        CompiledDocumentFormat custom(c);
        std::stringstream out;
        custom.write_graph(out,a);
        auto bytes = out.str();
        auto graph = custom.read_graph_strict(out);
        auto& root = dynamic_cast<ProfileNode&>(graph.root());
        CHECK(root.link && root.link->link == &root && root.numbers == a.numbers);
        for (std::size_t n=0; n<bytes.size(); ++n) {
            std::istringstream truncated(bytes.substr(0,n));
            THROWS(custom.read_graph_strict(truncated));
        }
        Context limited; limited.max_collection=1;
        std::istringstream too_many(bytes);
        THROWS(custom.read_graph_strict(too_many,limited));
        Context address; address.object_identity=ObjectIdentityEncoding::address32;
        std::stringstream ids;
        custom.write_graph(ids,a,address);
        auto addressed = custom.read_graph_strict(ids,address);
        auto& addressed_root = dynamic_cast<ProfileNode&>(addressed.root());
        CHECK(addressed_root.link->link == &addressed_root);
    }
    auto text = DocumentConfiguration::text();
    std::get<StreamConfiguration>(text.profile).graph_envelope = envelope;
    THROWS(CompiledDocumentFormat(text));
    THROWS(framed_graph_envelope(network_index32(), positional_field()));
}
int main() { try { defaults(); text_layout_and_recovery(); text_syntax(); graph_envelopes(); std::cout << "stream profile tests passed\n"; }
catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; } }
