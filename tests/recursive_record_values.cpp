#include <lo6rs/serialization/asset_context.hpp>
#include <lo6rs/serialization/binary_object_values.hpp>
#include <lo6rs/stream/recursive_record_values.hpp>
#include <iostream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("recursive record check failed at line " +
                                 std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CError&) {
        return;
    } catch (const std::out_of_range&) {
        return;
    }
    throw std::runtime_error("expected recursive record rejection");
}
class CNonseekableInput final : public std::streambuf {
    std::string m_data;

public:
    explicit CNonseekableInput(std::string data) : m_data(std::move(data)) {
        setg(m_data.data(), m_data.data(), m_data.data() + m_data.size());
    }
};
int g_live = 0;
struct CLeaf : CObject {
    std::uint8_t m_value = 0, m_hidden = 99;
    CLeaf() {
        ++g_live;
    }
    ~CLeaf() override {
        --g_live;
    }
    LO6RS_DECLARE_CLASS(CLeaf, CObject);
};
LO6RS_BEGIN_CLASS(CLeaf, "Leaf")
LO6RS_PROPERTY(m_value, "Value", integer_type<std::uint8_t>(0, 100));
LO6RS_PROPERTY(m_hidden, "Hidden", integer_type<std::uint8_t>());
LO6RS_PROFILE("short", "Short", {{"m_value", "Number"}});
LO6RS_END_CLASS()
struct CMarker : CObject {
    std::uint8_t m_value{};
    LO6RS_DECLARE_CLASS(CMarker, CObject);
};
LO6RS_BEGIN_CLASS(CMarker, "Marker")
LO6RS_PROPERTY(m_value, "Value", integer_type<std::uint8_t>());
LO6RS_PROFILE("renamed", "Renamed", {{"m_value", "MarkerValue"}});
LO6RS_END_CLASS()
struct CNode {
    std::unique_ptr<CObject> m_leaf;
    std::vector<CNode> m_children;
    std::uint8_t m_tail = 0;
};
struct CDocument {
    CNode m_root;
};
std::string bytes(std::initializer_list<unsigned char> data) {
    std::string result;
    for (auto byte : data)
        result.push_back(static_cast<char>(byte));
    return result;
}
void collection_description() {
    const auto element = record_scalar<std::uint8_t, CBinary>();
    auto count_ptr = counted_collection(little_endian_index32());
    check(count_ptr->countCodec() == little_endian_index32());
    auto counted = record_sequence<std::vector<std::uint8_t>>(count_ptr, element);
    check(counted.binaryDescription() &&
          counted.binaryDescription()->m_tag == "record-counted-sequence");
    auto marker_ptr = marked_collection('[', '+', ']');
    check(!marker_ptr->countCodec());
    auto marked = record_sequence<std::vector<std::uint8_t>>(marker_ptr, element);
    check(!marked.binaryDescription());
    auto undescribed = record_sequence<std::vector<std::uint8_t>>(
        count_ptr, record_integer<std::uint8_t>(little_endian_integer()));
    check(!undescribed.binaryDescription());
}
CStreamRecordValue<CNode> recursive_node(const CContext& c) {
    const auto byte = record_integer<std::uint8_t>(little_endian_integer());
    CReflectedRecordLayout leaf(CLeaf::staticClassInfo(), c);
    leaf.value("Number", byte);
    auto object = record_binary_object(length_prefixed_terminated_string(little_endian_index32()),
                                       CObject::staticClassInfo(), {{"L", leaf.prepare()}}, true);
    CRecursiveRecordValues definitions;
    auto child = definitions.declare<CNode>("node");
    CStreamRecordLayout<CNode> node;
    node.value("leaf", &CNode::m_leaf, object)
        .value("children", &CNode::m_children,
               record_sequence<std::vector<CNode>>(counted_collection(little_endian_index32()),
                                                   child))
        .value("tail", &CNode::m_tail, byte);
    definitions.define("node", node.asValue());
    // Only the root owns the complete definition set. The builder may die.
    return definitions.prepare<CNode>("node");
}
void exercise_tree(bool asset) {
    CContext c;
    if (asset)
        c.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    c.select(CLeaf::staticClassInfo(), "short");
    auto root = recursive_node(c);
    check(!root.binaryDescription());
    CStreamRecordLayout<CDocument> document;
    document.value("root", &CDocument::m_root, root);
    auto read = [&](std::istream& in, const CContext& options, bool exact) {
        return read_asset_document(in, options, [&](auto& bounded, const auto& active) {
            auto result = document.readPrefix(bounded, active);
            if (exact && bounded.rdbuf()->sgetc() != EOF)
                throw CError("extra recursive record bytes");
            return result;
        });
    };
    auto decode = [&](const std::string& data, const CContext& options) {
        // The outer wrapper is a byte budget, not an assertion that all source
        // bytes are present. For the exact-buffer API, check the total extent.
        if (data.size() > options.limits().m_maxGraphBytes)
            throw CError("recursive record exceeds byte budget");
        std::istringstream input(data);
        return read(input, options, true);
    };
    CDocument value;
    auto* node_ptr = &value.m_root;
    std::string expected;
    constexpr unsigned DEPTH = 50;
    for (unsigned i = 0; i < DEPTH; ++i) {
        auto leaf_ptr = std::make_unique<CLeaf>();
        leaf_ptr->m_value = static_cast<std::uint8_t>(i);
        leaf_ptr->m_hidden = 42;
        node_ptr->m_leaf = std::move(leaf_ptr);
        node_ptr->m_tail = static_cast<std::uint8_t>(i + 100);
        // Independent wire oracle: uint32 length, alias, NUL, value, uint32 count.
        expected += bytes({1, 0, 0, 0, 'L', 0, static_cast<unsigned char>(i),
                           static_cast<unsigned char>(i + 1 < DEPTH), 0, 0, 0});
        if (i + 1 < DEPTH) {
            node_ptr->m_children.resize(1);
            node_ptr = &node_ptr->m_children.front();
        }
    }
    for (unsigned i = DEPTH; i > 0; --i)
        expected.push_back(static_cast<char>(i + 99));
    check(document.encode(value, c) == expected);
    CNonseekableInput source(expected + "!");
    std::istream stream(&source);
    auto restored = read(stream, c, false);
    check(stream.get() == '!');
    node_ptr = &restored.m_root;
    for (unsigned i = 0; i < DEPTH; ++i) {
        check(node_ptr->m_leaf && &node_ptr->m_leaf->classInfo() == &CLeaf::staticClassInfo());
        auto& leaf = static_cast<CLeaf&>(*node_ptr->m_leaf);
        check(leaf.m_value == i && leaf.m_hidden == 99 && node_ptr->m_tail == i + 100);
        check(node_ptr->m_children.size() == static_cast<std::size_t>(i + 1 < DEPTH));
        if (i + 1 < DEPTH)
            node_ptr = &node_ptr->m_children.front();
    }
    check(document.encode(restored, c) == expected);
    static_cast<CLeaf&>(*node_ptr->m_leaf).m_value = 80;
    auto edited = expected;
    edited[(DEPTH - 1) * 11 + 6] = 80;
    check(document.encode(restored, c) == edited);
    const int previous = g_live;
    for (std::size_t n = 0; n < expected.size(); ++n) {
        rejects([&] { (void)decode(expected.substr(0, n), c); });
        check(g_live == previous);
    }
    auto malformed = expected;
    malformed[(DEPTH - 1) * 11 + 6] = static_cast<char>(101);
    rejects([&] { (void)decode(malformed, c); });
    check(g_live == previous);
    auto limited = c;
    limited.limits().m_maxDepth = DEPTH * 2 + 2;
    check(document.encode(value, limited) == expected);
    check(document.encode(decode(expected, limited), limited) == expected);
    --limited.limits().m_maxDepth;
    rejects([&] { (void)decode(expected, limited); });
    rejects([&] { (void)document.encode(value, limited); });
    check(g_live == previous);
    limited = c;
    limited.limits().m_maxGraphBytes = expected.size() - 1;
    rejects([&] { (void)decode(expected, limited); });
    rejects([&] { (void)document.encode(value, limited); });
    check(g_live == previous);
    rejects([&] { (void)decode(expected, CContext{}); });
    check(g_live == previous);
    if (asset) {
        rejects([&] { (void)document.decode(expected, c); });
        auto staged = c;
        staged.policy().m_prepareAssetRead = [](const CContext& active) {
            active.selectCompatibility(CMarker::staticClassInfo(), "renamed");
        };
        // All leaves have been constructed when the last outer tail is missing.
        rejects([&] { (void)decode(expected.substr(0, expected.size() - 1), staged); });
        check(g_live == previous && !c.selectedProfile(CMarker::staticClassInfo()));
        check(c.compatibilityMode() == CompatibilityMode::PERMISSIVE);
        check(document.encode(decode(expected, staged), staged) == expected);
        check(c.selectedProfile(CMarker::staticClassInfo()) && g_live == previous);
    }
    // Nullable leaf and sibling slots use the same recursive grammar.
    CDocument siblings;
    siblings.m_root.m_children.resize(2);
    const auto empty = bytes({0, 0, 0, 0, 0, 2, 0, 0, 0,
                              0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                              0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    check(document.encode(siblings, c) == empty);
    check(decode(empty, c).m_root.m_children.size() == 2);
    limited = c;
    limited.limits().m_maxCollection = 1;
    rejects([&] { (void)decode(empty, limited); });
    rejects([&] { (void)document.encode(siblings, limited); });
}
struct CB;
struct CA {
    std::uint8_t m_tag{};
    std::vector<CB> m_children;
};
struct CB {
    std::vector<CA> m_children;
};
struct CMutual {
    CA m_root;
};
void exercise_mutual() {
    CRecursiveRecordValues definitions;
    auto a = definitions.declare<CA>("a");
    auto b = definitions.declare<CB>("b");
    const auto count = counted_collection(little_endian_index32());
    CStreamRecordLayout<CA> first;
    first.value("tag", &CA::m_tag, record_integer<std::uint8_t>(little_endian_integer()))
        .value("children", &CA::m_children, record_sequence<std::vector<CB>>(count, b));
    CStreamRecordLayout<CB> second;
    second.value("children", &CB::m_children, record_sequence<std::vector<CA>>(count, a));
    definitions.define("a", first.asValue());
    rejects([&] { (void)definitions.prepare<CA>("a"); });
    definitions.define("b", second.asValue());
    CStreamRecordLayout<CMutual> layout;
    layout.value("root", &CMutual::m_root, definitions.prepare<CA>("a"));
    CMutual value;
    value.m_root.m_tag = 7;
    value.m_root.m_children.resize(1);
    value.m_root.m_children[0].m_children.resize(1);
    value.m_root.m_children[0].m_children[0].m_tag = 9;
    const auto expected = bytes({7, 1, 0, 0, 0, 1, 0, 0, 0, 9, 0, 0, 0, 0});
    check(layout.encode(value) == expected);
    auto decoded = layout.decode(expected);
    check(decoded.m_root.m_children[0].m_children[0].m_tag == 9);
    check(layout.encode(decoded) == expected);
    rejects([&] { definitions.define("a", first.asValue()); });
    rejects([&] { (void)definitions.declare<CA>("another"); });
}
struct CByte {
    std::uint8_t m_value{};
};
void exercise_lifetime() {
    const auto byte = record_integer<std::uint8_t>(little_endian_integer());
    CStreamRecordLayout<CByte> orphan;
    std::weak_ptr<int> observed;
    {
        CRecursiveRecordValues definitions;
        rejects([&] { (void)definitions.declare<std::uint8_t>(""); });
        auto ref = definitions.declare<std::uint8_t>("byte");
        orphan.value("byte", &CByte::m_value, ref);
        rejects([&] { (void)definitions.declare<std::uint8_t>("byte"); });
        rejects([&] { definitions.define("missing", byte); });
        rejects([&] { (void)definitions.prepare<std::uint16_t>("byte"); });
        rejects([&] {
            definitions.define("byte", record_integer<std::uint16_t>(little_endian_integer()));
        });
        rejects([&] { (void)orphan.decode(bytes({4})); });
        auto retained_ptr = std::make_shared<int>(1);
        observed = retained_ptr;
        CStreamRecordValue<std::uint8_t> retained{
            [byte, retained_ptr](auto& in, auto& value, const auto& c) {
                check(*retained_ptr == 1);
                byte.read(in, value, c);
            },
            [byte, retained_ptr](auto& out, const auto& value, const auto& c) {
                check(*retained_ptr == 1);
                byte.write(out, value, c);
            }};
        definitions.define("byte", retained);
        rejects([&] { definitions.define("byte", byte); });
        rejects([&] { (void)orphan.encode(CByte{4}); });
        auto owner = definitions.prepare<std::uint8_t>("byte");
        CStreamRecordLayout<CByte> owned;
        owned.value("byte", &CByte::m_value, owner);
        check(owned.decode(bytes({3})).m_value == 3);
        check(owned.encode(CByte{3}) == bytes({3}));
        check(orphan.decode(bytes({4})).m_value == 4);
        check(orphan.encode(CByte{4}) == bytes({4}));
        check(!observed.expired());
    }
    check(observed.expired());
    rejects([&] { (void)orphan.decode(bytes({4})); });
    rejects([&] { (void)orphan.encode(CByte{4}); });
    // Even a nonproductive recursive grammar is bounded on both paths.
    CRecursiveRecordValues definitions;
    auto self = definitions.declare<std::uint8_t>("loop");
    definitions.define("loop", self);
    CStreamRecordLayout<CByte> loop;
    loop.value("loop", &CByte::m_value, definitions.prepare<std::uint8_t>("loop"));
    CContext limited;
    limited.limits().m_maxDepth = 5;
    rejects([&] { (void)loop.decode("", limited); });
    rejects([&] { (void)loop.encode(CByte{}, limited); });
}
} // namespace
int main() {
    try {
        collection_description();
        exercise_tree(false);
        check(g_live == 0);
        exercise_tree(true);
        check(g_live == 0);
        exercise_mutual();
        exercise_lifetime();
        std::cout << "recursive record values passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
