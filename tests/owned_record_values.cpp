#include <lo6rs/serialization/asset_context.hpp>
#include <lo6rs/serialization/binary_object_values.hpp>
#include <lo6rs/stream/recursive_record_values.hpp>
#include <iostream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool ok, std::source_location where = std::source_location::current()) {
    if (!ok)
        throw std::runtime_error("owned record check at line " + std::to_string(where.line()));
}
template <class F> void rejects(F fn) {
    try {
        fn();
    } catch (const CLegacyException&) {
        return;
    } catch (const std::invalid_argument&) {
        return;
    } catch (const std::out_of_range&) {
        return;
    }
    throw std::runtime_error("expected owned record rejection");
}
int g_live = 0;
struct CNode : CObject {
    std::uint8_t m_value = 0;
    std::shared_ptr<CNode> m_pChild;
    std::vector<std::shared_ptr<CNode>> m_children;
    CNode() {
        ++g_live;
    }
    ~CNode() override {
        --g_live;
    }
    LO6RS_DECLARE_CLASS(CNode, CObject);
};
LO6RS_BEGIN_CLASS(CNode, "Owned node")
LO6RS_PROPERTY(m_value, "Value", integer_type<std::uint8_t>(0, 100));
LO6RS_PROPERTY(m_pChild, "Child", shared_object_type<CNode>());
LO6RS_PROPERTY(m_children, "Children", sequence_type(shared_object_type<CNode>()));
LO6RS_PROFILE("renamed", "Renamed",
              {{"m_value", "Number"}, {"m_pChild", "Child"}, {"m_children", "Children"}});
LO6RS_END_CLASS()
struct CBranch : CNode {
    std::uint8_t m_extra = 1, m_hidden = 99;
    LO6RS_DECLARE_CLASS(CBranch, CNode);
};
LO6RS_BEGIN_CLASS(CBranch, "Branch")
LO6RS_PROPERTY(m_extra, "Extra", integer_type<std::uint8_t>(0, 10));
LO6RS_PROPERTY(m_hidden, "Hidden", integer_type<std::uint8_t>());
LO6RS_PROFILE("short", "Short", {{"m_extra", "ExtraValue"}});
LO6RS_END_CLASS()
struct CMarker : CObject {
    std::uint8_t m_value{};
    LO6RS_DECLARE_CLASS(CMarker, CObject);
};
LO6RS_BEGIN_CLASS(CMarker, "Marker")
LO6RS_PROPERTY(m_value, "Value", integer_type<std::uint8_t>());
LO6RS_PROFILE("renamed", "Renamed", {{"m_value", "Number"}});
LO6RS_END_CLASS()
struct CDocument {
    std::shared_ptr<CNode> m_pRoot;
};
auto byte_codec() {
    return record_integer<std::uint8_t>(little_endian_integer());
}
auto nullable_child(CStreamRecordValue<std::shared_ptr<CNode>> body) {
    return record_nullable_shared(
        std::move(body), record_boolean(integer_boolean(little_endian_integer(), 1, 0, 1)));
}
void bind_node(CReflectedRecordLayout& node, CStreamRecordValue<std::shared_ptr<CNode>> child,
               bool contextual = false) {
    node.value(contextual ? "Number" : "m_value", byte_codec())
        .sharedObject(contextual ? "Child" : "m_pChild", child)
        .sharedObjects(contextual ? "Children" : "m_children",
                       record_sequence<std::vector<std::shared_ptr<CNode>>>(
                           counted_collection(little_endian_index32()), child));
}
CStreamRecordValue<std::shared_ptr<CNode>> recursive_body() {
    CRecursiveRecordValues definitions;
    auto recursive = definitions.declare<std::shared_ptr<CNode>>("node");
    CReflectedRecordLayout node(CNode::GetStaticClassInfo());
    bind_node(node, nullable_child(recursive));
    definitions.define("node", node.asSharedValue<CNode>());
    return definitions.prepare<std::shared_ptr<CNode>>("node");
}
CStreamRecordLayout<CDocument> document() {
    CStreamRecordLayout<CDocument> result;
    result.value("root", &CDocument::m_pRoot, recursive_body());
    return result;
}
void test() {
    auto plan = document();
    CDocument source{std::make_shared<CNode>()};
    source.m_pRoot->m_value = 3;
    source.m_pRoot->m_pChild = std::make_shared<CNode>();
    source.m_pRoot->m_pChild->m_value = 7;
    auto leaf = std::make_shared<CNode>();
    leaf->m_value = 9;
    source.m_pRoot->m_children = {nullptr, leaf};
    const std::string golden(
        "\x03\x01\x07\x00\x00\x00\x00\x00\x02\x00\x00\x00\x00\x01\x09\x00\x00\x00\x00\x00", 20);
    check(plan.encode(source) == golden);
    auto restored = plan.decode(golden);
    check(restored.m_pRoot->m_pChild->m_value == 7 && restored.m_pRoot->m_children.size() == 2);
    check(!restored.m_pRoot->m_children.front() &&
          restored.m_pRoot->m_children.back()->m_value == 9);
    check(restored.m_pRoot->m_children.back() != leaf && plan.encode(restored) == golden);
    auto previous = g_live;
    for (std::size_t n = 0; n < golden.size(); ++n) {
        rejects([&] { (void)plan.decode(std::string_view(golden).substr(0, n)); });
        check(g_live == previous);
    }
    auto bad = golden;
    bad[14] = char(101);
    rejects([&] { (void)plan.decode(bad); });
    check(g_live == previous);
    auto options = CContext{};
    options.limits().m_maxDepth = 2;
    rejects([&] { (void)plan.encode(source, options); });
    rejects([&] { (void)plan.decode(golden, options); });
    source.m_pRoot->m_children.push_back(leaf);
    rejects([&] { (void)plan.encode(source); });
    source.m_pRoot->m_children.pop_back();
    source.m_pRoot->m_pChild->m_pChild = source.m_pRoot;
    rejects([&] { (void)plan.encode(source); });
    source.m_pRoot->m_pChild->m_pChild.reset();
    check(plan.encode(source) == golden);
    // A 50-level tree of actual reflected parents, not native staging nodes.
    CDocument deep{std::make_shared<CNode>()};
    auto node_ptr = deep.m_pRoot;
    std::string expected;
    constexpr unsigned DEPTH = 50;
    for (unsigned i = 0; i < DEPTH; ++i) {
        node_ptr->m_value = static_cast<std::uint8_t>(i);
        expected += static_cast<char>(i);
        expected += static_cast<char>(i + 1 < DEPTH);
        if (i + 1 < DEPTH) {
            node_ptr->m_pChild = std::make_shared<CNode>();
            node_ptr = node_ptr->m_pChild;
        }
    }
    expected.append(4 * DEPTH, '\0');
    check(plan.encode(deep) == expected);
    auto deep_copy = plan.decode(expected);
    node_ptr = deep_copy.m_pRoot;
    for (unsigned i = 0; i < DEPTH; ++i) {
        check(node_ptr && node_ptr->m_value == i && node_ptr->m_children.empty());
        node_ptr = node_ptr->m_pChild;
    }
    check(!node_ptr);
    previous = g_live;
    auto deep_bad = expected;
    deep_bad[2 * (DEPTH - 1)] = char(101);
    rejects([&] { (void)plan.decode(deep_bad); });
    rejects([&] { (void)plan.decode(expected.substr(0, expected.size() - 1)); });
    check(g_live == previous);
    options = {};
    options.limits().m_maxGraphBytes = expected.size() - 1;
    rejects([&] { (void)plan.encode(deep, options); });
    rejects([&] { (void)plan.decode(expected, options); });

    // Direct replacement of a live reflected root, with identity and metadata
    // checks on its old owned subtree and all publication deferred.
    CReflectedRecordLayout direct(CNode::GetStaticClassInfo());
    bind_node(direct, nullable_child(recursive_body()));
    CNode target;
    target.m_value = 88;
    auto old = std::make_shared<CNode>();
    old->m_value = 81;
    target.m_pChild = old;
    auto read = [&](std::string data) {
        std::istringstream in(data);
        direct.readObject(in, data.size(), target);
    };
    check(direct.encodeObject(*source.m_pRoot) == golden);
    rejects([&] { read(golden.substr(0, golden.size() - 1)); });
    check(target.m_value == 88 && target.m_pChild == old && old->m_value == 81);
    auto direct_cycle = std::make_shared<CNode>();
    direct_cycle->m_pChild = direct_cycle;
    rejects([&] { (void)direct.encodeObject(*direct_cycle); });
    direct_cycle->m_pChild.reset();
    std::istringstream input(golden + "!");
    direct.readObject(input, golden.size(), target);
    check(input.get() == '!' && target.m_value == 3 && target.m_pChild != old &&
          old->m_value == 81);
    target.m_pChild->replaceGenericData(std::make_unique<CGenericData>());
    std::istringstream retained(golden);
    rejects([&] { direct.readObject(retained, golden.size(), target); });
    check(retained.tellg() == 0 && target.m_pChild->genericData());
    rejects([&] { (void)direct.encodeObject(target); });
    target.m_pChild->replaceGenericData(nullptr);
    target.m_children.push_back(target.m_pChild);
    std::istringstream alias(golden);
    rejects([&] { direct.readObject(alias, golden.size(), target); });
    check(alias.tellg() == 0);
    target.m_children.pop_back();
    configure_dynamic_properties({{"text", string_type()}});
    target.m_children.back()->addDynamicProperty("Label", "text", std::string("extra"));
    std::istringstream decorated(golden);
    rejects([&] { direct.readObject(decorated, golden.size(), target); });
    check(decorated.tellg() == 0 && target.m_children.back()->dynamicProperties().size() == 1);
    rejects([&] { (void)direct.encodeObject(target); });
}
void polymorphic(bool asset) {
    CContext context;
    if (asset)
        context.knowledge().m_pAssetContext =
            memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    context.select(CNode::GetStaticClassInfo(), "renamed");
    context.select(CBranch::GetStaticClassInfo(), "short");
    CRecursiveRecordValues definitions;
    auto child = definitions.declare<std::shared_ptr<CNode>>("node");
    CReflectedRecordLayout base(CNode::GetStaticClassInfo(), context);
    bind_node(base, child, true);
    CReflectedRecordLayout branch(CBranch::GetStaticClassInfo(), context);
    bind_node(branch, child, true);
    branch.value("ExtraValue", byte_codec());
    auto names = length_prefixed_terminated_string(little_endian_index32());
    std::vector<CBinaryObjectAlternative> alternatives{{"N", base.prepare()},
                                                       {"B", branch.prepare()}};
    auto codec = record_binary_shared_object<CNode>(names, alternatives, true);
    rejects([&] { (void)record_binary_shared_object<CBranch>(names, alternatives, true); });
    rejects([&] { (void)base.asSharedValue<CBranch>(); });
    definitions.define("node", codec);
    CStreamRecordLayout<CDocument> plan;
    plan.value("root", &CDocument::m_pRoot, definitions.prepare<std::shared_ptr<CNode>>("node"));
    CDocument source{std::make_shared<CNode>()};
    source.m_pRoot->m_value = 1;
    auto branch_ptr = std::make_shared<CBranch>();
    branch_ptr->m_value = 2;
    branch_ptr->m_extra = 7;
    branch_ptr->m_hidden = 42;
    source.m_pRoot->m_children = {nullptr, branch_ptr};
    // Each object alias is a uint32 byte count, the name and a mandatory NUL.
    const unsigned char raw[] = {1, 0, 0, 0, 'N', 0, 1,   0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0,
                                 0, 0, 1, 0, 0,   0, 'B', 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7};
    const std::string expected(reinterpret_cast<const char*>(raw), sizeof(raw));
    check(plan.encode(source, context) == expected);
    auto decode = [&](const std::string& data, const CContext& c) {
        std::istringstream input(data);
        return read_asset_document(input, c, [&](auto& in, const auto& options) {
            auto result = plan.readPrefix(in, options);
            if (in.rdbuf()->sgetc() != EOF)
                throw CLegacyException("extra bytes after recursive shared body");
            return result;
        });
    };
    auto result = decode(expected, context);
    const auto restored = std::dynamic_pointer_cast<CBranch>(result.m_pRoot->m_children.at(1));
    check(restored && restored->m_value == 2 && restored->m_extra == 7 && restored->m_hidden == 99);
    check(restored != branch_ptr && restored->weak_from_this().lock().get() == restored.get());
    check(!result.m_pRoot->m_children.at(0) && plan.encode(result, context) == expected);
    int previous = g_live;
    for (std::size_t n = 0; n < expected.size(); ++n) {
        rejects([&] { (void)decode(expected.substr(0, n), context); });
        check(g_live == previous);
    }
    auto bad = expected;
    bad[25] = 'Q';
    rejects([&] { (void)decode(bad, context); });
    bad = expected;
    bad.back() = char(11);
    rejects([&] { (void)decode(bad, context); });
    rejects([&] { (void)decode(expected, CContext{}); });
    check(g_live == previous);
    source.m_pRoot->m_pChild = branch_ptr;
    rejects([&] { (void)plan.encode(source, context); });
    source.m_pRoot->m_pChild.reset();
    check(plan.encode(source, context) == expected);
    // Context-selected direct parent binding (no root discriminator).
    CNode target;
    std::istringstream parent_input(expected.substr(6) + "!");
    base.readObject(parent_input, expected.size() - 6, target, context);
    check(parent_input.get() == '!' && target.m_value == 1 &&
          std::dynamic_pointer_cast<CBranch>(target.m_children.at(1)));
    check(base.encodeObject(target, context) == expected.substr(6));
    if (asset) {
        auto staged = context;
        staged.policy().m_prepareAssetRead = [](const CContext& active) {
            active.selectCompatibility(CMarker::GetStaticClassInfo(), "renamed");
        };
        rejects([&] { (void)decode(expected.substr(0, expected.size() - 1), staged); });
        check(!context.selectedProfile(CMarker::GetStaticClassInfo()));
        (void)decode(expected, staged);
        check(context.selectedProfile(CMarker::GetStaticClassInfo()));
    }
}
struct CRight;
struct CLeft : CObject {
    std::uint8_t m_value = 0;
    std::shared_ptr<CRight> m_pRight;
    LO6RS_DECLARE_CLASS(CLeft, CObject);
};
struct CRight : CObject {
    std::uint8_t m_value = 0;
    std::shared_ptr<CLeft> m_pLeft;
    LO6RS_DECLARE_CLASS(CRight, CObject);
};
LO6RS_BEGIN_CLASS(CLeft, "Left")
LO6RS_PROPERTY(m_value, "Value", integer_type<std::uint8_t>());
LO6RS_PROPERTY(m_pRight, "Right", shared_object_type<CRight>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(CRight, "Right")
LO6RS_PROPERTY(m_value, "Value", integer_type<std::uint8_t>());
LO6RS_PROPERTY(m_pLeft, "Left", shared_object_type<CLeft>());
LO6RS_END_CLASS()
void mutual() {
    CRecursiveRecordValues definitions;
    auto left = definitions.declare<std::shared_ptr<CLeft>>("left");
    auto right = definitions.declare<std::shared_ptr<CRight>>("right");
    auto presence = record_boolean(integer_boolean(little_endian_integer(), 1, 0, 1));
    CReflectedRecordLayout left_layout(CLeft::GetStaticClassInfo());
    left_layout.value("m_value", byte_codec())
        .sharedObject("m_pRight", record_nullable_shared(right, presence));
    CReflectedRecordLayout right_layout(CRight::GetStaticClassInfo());
    right_layout.value("m_value", byte_codec())
        .sharedObject("m_pLeft", record_nullable_shared(left, presence));
    definitions.define("left", left_layout.asSharedValue<CLeft>());
    definitions.define("right", right_layout.asSharedValue<CRight>());
    struct CRoot {
        std::shared_ptr<CLeft> m_pRoot;
    };
    CStreamRecordLayout<CRoot> plan;
    plan.value("root", &CRoot::m_pRoot, definitions.prepare<std::shared_ptr<CLeft>>("left"));
    CRoot root{std::make_shared<CLeft>()};
    root.m_pRoot->m_value = 5;
    root.m_pRoot->m_pRight = std::make_shared<CRight>();
    root.m_pRoot->m_pRight->m_value = 7;
    root.m_pRoot->m_pRight->m_pLeft = std::make_shared<CLeft>();
    root.m_pRoot->m_pRight->m_pLeft->m_value = 9;
    const std::string expected("\x05\x01\x07\x01\x09\x00", 6);
    check(plan.encode(root) == expected);
    auto result = plan.decode(expected);
    check(result.m_pRoot->m_pRight->m_pLeft->m_value == 9 &&
          !result.m_pRoot->m_pRight->m_pLeft->m_pRight);
    root.m_pRoot->m_pRight->m_pLeft = root.m_pRoot;
    rejects([&] { (void)plan.encode(root); });
    root.m_pRoot->m_pRight->m_pLeft.reset();
}
} // namespace
int main() {
    try {
        mutual();
        polymorphic(false);
        polymorphic(true);
        test();
        check(g_live == 0);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
