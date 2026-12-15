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
        } catch (const CLegacyException&) {                                                                  \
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
    CPreparedSerializationPlan packed(CDocumentConfiguration::packed());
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
    CPreparedSerializationPlan packed(CDocumentConfiguration::packed());
    for (const auto* f_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire(),
          static_cast<const CPreparedSerializationPlan*>(&packed)}) {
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
        limited.limits().m_maxGraphBytes = bytes.size() - 1;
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
    CPreparedSerializationPlan packed(CDocumentConfiguration::packed());
    for (const auto* f_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire(),
          static_cast<const CPreparedSerializationPlan*>(&packed)}) {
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
    CPreparedSerializationPlan compact(config);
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
    recovery.policy().m_unknownRootBase = CClassReference(&CProfileNode::GetStaticClassInfo);
    std::istringstream absent(missing);
    auto unknown_graph = compact.readGraphPermissive<CProfileNode>(absent, recovery);
    LO6RS_TEST_CHECK(dynamic_cast<CProfileNode*>(&unknown_graph.root()) &&
                     unknown_graph.root().genericData()->m_unknownClassName == "FutureNode");
    recovery.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    std::stringstream reexport;
    compact.writeGraph(reexport, unknown_graph, recovery);
    LO6RS_TEST_CHECK(reexport.str() == missing);
    // A custom value encoding does not inherit opaque compatibility implicitly.
    text.m_values.m_pStrings = hex_text_string(terminated_string());
    CPreparedSerializationPlan custom(config);
    std::istringstream unsafe(bytes);
    LO6RS_TEST_THROWS(custom.readGraphPermissive<CProfileNode>(unsafe));
    std::stringstream rejected;
    LO6RS_TEST_THROWS(custom.writeGraph(rejected, preserved));
    text.m_values.m_pStrings = quoted_string();
    text.m_values.m_pBooleans = integer_boolean(decimal_integer(), 1, 7, 9);
    CPreparedSerializationPlan custom_boolean(config);
    std::istringstream unsafe_boolean(bytes);
    LO6RS_TEST_THROWS(custom_boolean.readGraphPermissive<CProfileNode>(unsafe_boolean));
    std::stringstream rejected_boolean;
    LO6RS_TEST_THROWS(custom_boolean.writeGraph(rejected_boolean, preserved));
    text.m_pCollections = marked_collection('[', '+', ']');
    LO6RS_TEST_THROWS(CPreparedSerializationPlan(config));
}
static void text_syntax() {
    CProfileNode a, b;
    a.m_pLink = &b;
    b.m_pLink = &a;
    auto config = CDocumentConfiguration::text();
    auto& text = std::get<CStreamConfiguration>(config.m_profile);
    text.m_textSyntax = CTextSyntax{'[', ']', '{', '}', ':', ',', "  "};
    CPreparedSerializationPlan alternative(config);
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
    LO6RS_TEST_THROWS(CPreparedSerializationPlan(config));
    text.m_textSyntax = CTextSyntax{};
    text.m_textSyntax->m_indentation = "x";
    LO6RS_TEST_THROWS(CPreparedSerializationPlan(config));
    auto wire = CDocumentConfiguration::wire();
    std::get<CStreamConfiguration>(wire.m_profile).m_textSyntax = CTextSyntax{};
    LO6RS_TEST_THROWS(CPreparedSerializationPlan(wire));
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
    LO6RS_TEST_THROWS(CPreparedSerializationPlan(binary)); // distinct revision for changed envelope
    bin.m_revision = 2;
    for (const auto& c : {wire, binary}) {
        CPreparedSerializationPlan custom(c);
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
        limited.limits().m_maxCollection = 1;
        std::istringstream too_many(bytes);
        LO6RS_TEST_THROWS(custom.readGraphStrict(too_many, limited));
        CContext address;
        address.identityEncoding() = ObjectIdentityEncoding::ADDRESS32;
        std::stringstream ids;
        custom.writeGraph(ids, a, address);
        auto addressed = custom.readGraphStrict(ids, address);
        auto& addressed_root = dynamic_cast<CProfileNode&>(addressed.root());
        LO6RS_TEST_CHECK(addressed_root.m_pLink->m_pLink == &addressed_root);
    }
    auto text = CDocumentConfiguration::text();
    std::get<CStreamConfiguration>(text.m_profile).m_pGraphEnvelope = envelope_ptr;
    LO6RS_TEST_THROWS(CPreparedSerializationPlan(text));
    LO6RS_TEST_THROWS(framed_graph_envelope(network_index32(), positional_field()));
}
struct CMixedFixture : CObject {
    bool m_first = true;
    bool m_second = false;
    std::uint16_t m_number = 0x1234;
    bool m_last = true;
    LO6RS_DECLARE_CLASS(CMixedFixture, CObject);
};
LO6RS_BEGIN_CLASS(CMixedFixture, "Mixed Fixture")
LO6RS_PROPERTY_NAMED(m_first, "first", "First", boolean_type());
LO6RS_PROPERTY_NAMED(m_second, "second", "Second", boolean_type());
LO6RS_PROPERTY_NAMED(m_number, "number", "Number", integer_type<std::uint16_t>());
LO6RS_PROPERTY_NAMED(m_last, "last", "Last", boolean_type());
LO6RS_END_CLASS()
static void mixed_direct_objects() {
    CMixedFixture source, target;
    auto config = CStreamConfiguration::native(StreamGrammar::WIRE);
    config.m_values.m_pIntegers = fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER);
    config.m_bitObject = CStreamBitObjectConfiguration{
        CBitBooleanCodec(2, StreamValueBitOrder::MOST_SIGNIFICANT_FIRST, 1, 2),
        StreamBitOrder::MOST_SIGNIFICANT_FIRST, StreamPaddingBit::ZERO, StreamPaddingBit::ONE};
    CCompiledStreamFormat plan(config);
    const auto bytes = plan.encodeObject(source);
    // 2+2 bits, four internal alignment bits, 16 integer bits, 2 final bits.
    LO6RS_TEST_CHECK(bytes == std::string("\x1a\x90\x12\x34\xbf", 5));
    auto reset = [&] {
        target.m_first = false;
        target.m_second = true;
        target.m_number = 17;
        target.m_last = false;
    };
    auto unchanged = [&] {
        return !target.m_first && target.m_second && target.m_number == 17 && !target.m_last;
    };
    reset();
    CNonseekableInput input(bytes + bytes);
    std::istream in(&input);
    plan.readObjectStrict(in, bytes.size(), target);
    LO6RS_TEST_CHECK(target.m_first && !target.m_second && target.m_number == source.m_number &&
                     target.m_last);
    reset();
    plan.readObjectStrict(in, bytes.size(), target);
    LO6RS_TEST_CHECK(target.m_last && target.m_number == 0x1234);
    for (std::size_t size = 0; size < bytes.size(); ++size) {
        reset();
        std::istringstream truncated(bytes.substr(0, size));
        LO6RS_TEST_THROWS(plan.readObjectStrict(truncated, bytes.size(), target));
        LO6RS_TEST_CHECK(unchanged());
    }
    for (auto [index, value] : {std::pair{1u, '\x10'}, std::pair{1u, '\x91'}, std::pair{4u, '\xbe'},
                                std::pair{0u, '\x1b'}}) {
        auto bad = bytes;
        bad[index] = value;
        reset();
        std::istringstream corrupt(bad);
        LO6RS_TEST_THROWS(plan.readObjectStrict(corrupt, bad.size(), target));
        LO6RS_TEST_CHECK(unchanged());
    }
    reset();
    std::istringstream extra(bytes + "x");
    LO6RS_TEST_THROWS(plan.readObjectStrict(extra, bytes.size() + 1, target));
    LO6RS_TEST_CHECK(unchanged());
    CContext limited;
    limited.limits().m_maxGraphBytes = bytes.size() - 1;
    LO6RS_TEST_THROWS(plan.encodeObject(source, limited));
    std::ostringstream graph;
    LO6RS_TEST_THROWS(plan.writeGraph(graph, source));
    LO6RS_TEST_CHECK(graph.str().empty());
    auto invalid = config;
    invalid.m_grammar = StreamGrammar::TEXT;
    LO6RS_TEST_THROWS(CCompiledStreamFormat(invalid));
    invalid = config;
    invalid.m_values.m_pBooleans = integer_boolean(little_endian_integer(), 1, 0, 1);
    LO6RS_TEST_THROWS(CCompiledStreamFormat(invalid));
    invalid = config;
    invalid.m_bitObject->m_alignment = static_cast<StreamPaddingBit>(99);
    LO6RS_TEST_THROWS(CCompiledStreamFormat(invalid));
    invalid = config;
    invalid.m_bitObject->m_pLength.reset();
    LO6RS_TEST_THROWS(CCompiledStreamFormat(invalid));
    auto alternate = config;
    alternate.m_values.m_pIntegers = zigzag_integer();
    alternate.m_bitObject = CStreamBitObjectConfiguration{
        CBitBooleanCodec(2, StreamValueBitOrder::LEAST_SIGNIFICANT_FIRST, 1, 2),
        StreamBitOrder::LEAST_SIGNIFICANT_FIRST, StreamPaddingBit::ONE, StreamPaddingBit::ZERO,
        network_index32()};
    const CPreparedSerializationPlan document(CDocumentConfiguration{alternate});
    const auto alternate_bytes = document.encodeObject(source);
    LO6RS_TEST_CHECK(alternate_bytes == std::string("\0\0\0\x1a\xf6\xb4\x24\x02", 8));
    reset();
    std::istringstream alternate_input(alternate_bytes);
    document.readObjectStrict(alternate_input, alternate_bytes.size(), target);
    LO6RS_TEST_CHECK(target.m_first && !target.m_second && target.m_number == 0x1234 &&
                     target.m_last);
    config.m_bitObject.reset();
    LO6RS_TEST_CHECK(CCompiledStreamFormat(config).encodeObject(source) ==
                     std::string("\x01\x00\x12\x34\x01", 5));
    LO6RS_TEST_CHECK(plan.encodeObject(source) == bytes);
}
int main() {
    try {
        mixed_direct_objects();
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
