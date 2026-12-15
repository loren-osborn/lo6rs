#include <lo6rs/serialization/modes.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
template <class F> void rejects(F&& action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected serialization rejection");
}
enum AppModes : unsigned int { ASSET = 17, COMPACT = 18 };
struct CDispatchBase : CObject {
    int m_value = 42;
    LO6RS_DECLARE_CLASS(CDispatchBase, CObject);
    CSerializationRegistry::Plan
    selectSerialization(unsigned int mode, const CSerializationRegistry& registry,
                        CSerializationRegistry::Plan plan_ptr) const override {
        if (mode == DefaultSerializationTypes::TEXT)
            return {};
        if (mode == ASSET)
            return registry.lookup(COMPACT);
        return CObject::selectSerialization(mode, registry, std::move(plan_ptr));
    }
};
LO6RS_BEGIN_CLASS_NAMED(CDispatchBase, "DispatchBase", "DispatchBase")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_END_CLASS()
struct CDispatchChild : CDispatchBase {
    LO6RS_DECLARE_CLASS(CDispatchChild, CDispatchBase);
};
LO6RS_BEGIN_CLASS_NAMED(CDispatchChild, "DispatchChild", "DispatchChild")
LO6RS_END_CLASS()
struct CDispatchGrandchild : CDispatchChild {
    LO6RS_DECLARE_CLASS(CDispatchGrandchild, CDispatchChild);
    CSerializationRegistry::Plan
    selectSerialization(unsigned int mode, const CSerializationRegistry& registry,
                        CSerializationRegistry::Plan plan_ptr) const override {
        if (mode == DefaultSerializationTypes::TEXT)
            return plan_ptr;
        if (mode == ASSET)
            return std::make_shared<const CPreparedSerializationPlan>(
                CDocumentConfiguration::packed());
        return CDispatchChild::selectSerialization(mode, registry, std::move(plan_ptr));
    }
};
LO6RS_BEGIN_CLASS_NAMED(CDispatchGrandchild, "DispatchGrandchild", "DispatchGrandchild")
LO6RS_END_CLASS()
struct CDispatchContainer : CObject {
    std::string m_payload;
    LO6RS_DECLARE_CLASS(CDispatchContainer, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CDispatchContainer, "DispatchContainer", "DispatchContainer")
LO6RS_PROPERTY_NAMED(m_payload, "payload", "Payload", string_type());
LO6RS_END_CLASS()
static void roundtrip(CDispatchBase& source, CDispatchBase& target, unsigned int mode,
                      const CSerializationRegistry& registry) {
    const CObject& base = source;
    const auto bytes = base.serialize(mode, registry);
    target.m_value = -1;
    CObject& destination = target;
    std::istringstream input(bytes + bytes);
    destination.deserialize(input, bytes.size(), mode, registry);
    LO6RS_TEST_CHECK(target.m_value == source.m_value);
    LO6RS_TEST_CHECK(input.tellg() == static_cast<std::streamoff>(bytes.size()));
    target.m_value = -2;
    destination.deserialize(input, bytes.size(), mode, registry);
    LO6RS_TEST_CHECK(target.m_value == source.m_value);
    std::istringstream invalid(bytes.substr(0, bytes.size() - 1));
    target.m_value = -3;
    rejects([&] { destination.deserialize(invalid, bytes.size(), mode, registry); });
    LO6RS_TEST_CHECK(target.m_value == -3);
}
static void dispatch() {
    CSerializationRegistry registry;
    registry.registerMode(ASSET, CDocumentConfiguration::text());
    registry.registerMode(COMPACT, CDocumentConfiguration::wire());
    CDispatchBase source, target;
    const CObject& base = source;
    LO6RS_TEST_CHECK(base.serialize(ASSET, registry) == default_stream_wire().encodeObject(source));
    LO6RS_TEST_CHECK(base.serialize(DefaultSerializationTypes::WIRE) ==
                     default_stream_wire().encodeObject(source));
    // The default-registry convenience overloads do not require a registry
    // declaration or definition at the CObject-only header boundary.
    const auto default_bytes = base.serialize(DefaultSerializationTypes::WIRE);
    std::istringstream default_input(default_bytes);
    target.m_value = -5;
    target.deserialize(default_input, default_bytes.size(), DefaultSerializationTypes::WIRE);
    LO6RS_TEST_CHECK(target.m_value == source.m_value);
    rejects([&] { (void)base.serialize(DefaultSerializationTypes::TEXT, registry); });
    rejects([&] { (void)base.serialize(999u, registry); });
    std::istringstream denied("unconsumed");
    rejects([&] { target.deserialize(denied, 10, DefaultSerializationTypes::TEXT, registry); });
    rejects([&] { target.deserialize(denied, 10, 999u, registry); });
    LO6RS_TEST_CHECK(denied.tellg() == 0 && target.m_value == 42);
    roundtrip(source, target, ASSET, registry);
    CDispatchChild child, child_target;
    rejects([&] { (void)child.serialize(DefaultSerializationTypes::TEXT, registry); });
    roundtrip(child, child_target, ASSET, registry);
    CDispatchGrandchild grandchild, grandchild_target;
    LO6RS_TEST_CHECK(grandchild.serialize(DefaultSerializationTypes::TEXT, registry) ==
                     default_stream_text().encodeObject(grandchild));
    LO6RS_TEST_CHECK(
        grandchild.serialize(ASSET, registry) ==
        CPreparedSerializationPlan(CDocumentConfiguration::packed()).encodeObject(grandchild));
    roundtrip(grandchild, grandchild_target, ASSET, registry);
    CSerializationRegistry missing;
    missing.registerMode(ASSET, CDocumentConfiguration::text());
    rejects([&] { (void)source.serialize(ASSET, missing); });
    std::istringstream missing_input("unconsumed");
    rejects([&] { target.deserialize(missing_input, 10, ASSET, missing); });
    LO6RS_TEST_CHECK(missing_input.tellg() == 0);
    CContext limited;
    limited.limits().m_maxGraphBytes = 0;
    rejects([&] { (void)source.serialize(ASSET, registry, limited); });
    const auto bytes = source.serialize(ASSET, registry);
    std::istringstream limited_input(bytes);
    target.m_value = -4;
    rejects([&] { target.deserialize(limited_input, bytes.size(), ASSET, registry, limited); });
    LO6RS_TEST_CHECK(target.m_value == -4);
    // Host chooses the same redirected plan for a new root; no speculative read.
    const auto plan_ptr = registry.select(source, ASSET);
    std::stringstream tree;
    plan_ptr->writeTree(tree, source);
    auto root_ptr = plan_ptr->readTreeStrict(tree, {}, CDispatchBase::GetStaticClassInfo());
    LO6RS_TEST_CHECK(dynamic_cast<CDispatchBase&>(*root_ptr).m_value == source.m_value);
    CContext restricted;
    restricted.policy().m_allowGraphClass = [](const CClassInfo&) { return false; };
    std::ostringstream forbidden_tree;
    rejects([&] { plan_ptr->writeTree(forbidden_tree, source, restricted); });
    std::istringstream forbidden_input(tree.str());
    rejects([&] { (void)plan_ptr->readTreeStrict(forbidden_input, restricted); });
    std::stringstream graph;
    plan_ptr->writeGraph(graph, source);
    auto restored_graph = plan_ptr->readGraphStrict(graph);
    LO6RS_TEST_CHECK(dynamic_cast<CDispatchBase&>(restored_graph.root()).m_value == source.m_value);
    std::istringstream forbidden_graph(graph.str());
    rejects([&] { (void)plan_ptr->readGraphStrict(forbidden_graph, restricted); });
    // An explicitly bounded nested payload can select its own plan independently.
    CDispatchContainer outer, restored;
    outer.m_payload = source.serialize(ASSET, registry);
    const auto envelope = outer.serialize(DefaultSerializationTypes::TEXT, registry);
    std::istringstream outer_input(envelope);
    restored.deserialize(outer_input, envelope.size(), DefaultSerializationTypes::TEXT, registry);
    std::istringstream inner(restored.m_payload);
    target.deserialize(inner, restored.m_payload.size(), ASSET, registry);
    LO6RS_TEST_CHECK(target.m_value == source.m_value);
    // Explicit low-level APIs remain an intentional way to bypass named selection.
    LO6RS_TEST_CHECK(!default_stream_text().encodeObject(source).empty());
}
static void applicationOverrides() {
    CSerializationRegistry registry, independent;
    constexpr auto mode = DefaultSerializationTypes::TEXT;
    const auto& cls = CDispatchBase::GetStaticClassInfo();
    CDispatchBase source, target;
    CDispatchChild child;
    CDispatchGrandchild grandchild;
    LO6RS_TEST_CHECK(!registry.lookupClassOverride(mode, cls));
    rejects([&] { registry.registerClassDocument(999u, cls, CDocumentConfiguration::wire()); });
    registry.registerClassDocument(mode, cls, CDocumentConfiguration::wire());
    auto snapshot_ptr = registry.lookupClassOverride(mode, cls);
    LO6RS_TEST_CHECK(snapshot_ptr && registry.select(source, mode) == snapshot_ptr);
    LO6RS_TEST_CHECK(source.serialize(mode, registry) ==
                     default_stream_wire().encodeObject(source));
    roundtrip(source, target, mode, registry);
    rejects([&] { (void)source.serialize(mode, independent); });
    rejects([&] { (void)child.serialize(mode, registry); });
    LO6RS_TEST_CHECK(registry.select(grandchild, mode) == registry.lookup(mode));
    rejects([&] { registry.registerClassDocument(mode, cls, CDocumentConfiguration::text()); });
    rejects([&] {
        registry.replaceClassDocument(mode, child.GetClassInfo(), CDocumentConfiguration::text());
    });
    auto invalid = CStreamConfiguration::native(StreamGrammar::WIRE);
    invalid.m_grammar = static_cast<StreamGrammar>(99);
    rejects([&] { registry.replaceClassDocument(mode, cls, CDocumentConfiguration{invalid}); });
    LO6RS_TEST_CHECK(registry.lookupClassOverride(mode, cls) == snapshot_ptr);
    registry.replaceClassDocument(mode, cls, CDocumentConfiguration::text());
    LO6RS_TEST_CHECK(source.serialize(mode, registry) ==
                     default_stream_text().encodeObject(source));
    LO6RS_TEST_CHECK(snapshot_ptr->encodeObject(source) ==
                     default_stream_wire().encodeObject(source));
    registry.removeClassMode(mode, cls);
    registry.registerOrdinaryClassMode(mode, cls);
    const auto ordinary_ptr = registry.lookup(mode);
    registry.replaceMode(mode, CDocumentConfiguration::packed());
    LO6RS_TEST_CHECK(registry.select(source, mode) == ordinary_ptr);
    registry.removeClassMode(mode, cls);
    rejects([&] { registry.removeClassMode(mode, cls); });
    rejects([&] { (void)source.serialize(mode, registry); });
    CClassInfo unpublished({"UnpublishedOverride", "Unpublished Override"}, &cls);
    rejects([&] { registry.registerOrdinaryClassMode(mode, unpublished); });
}
static void contextualOverrides() {
    CSerializationRegistry registry;
    constexpr auto mode = DefaultSerializationTypes::TEXT;
    auto make_class = [](CAssetContext& asset) -> const CClassInfo& {
        return asset.addClass(
            std::make_unique<CRuntimeDefinedClass>(CName{"LocalDispatch", "Local Dispatch"},
                                                   &CDispatchBase::GetStaticClassInfo()),
            [](const CClassInfo& cls) {
                return std::make_unique<CRuntimeDefined<CDispatchBase>>(cls);
            });
    };
    auto first_ptr = memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    auto second_ptr = memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    const auto& first = make_class(*first_ptr);
    const auto& second = make_class(*second_ptr);
    std::weak_ptr<const CClassInfo> owner_ptr = first.contextOwner();
    registry.registerClassDocument(mode, first, CDocumentConfiguration::packed());
    LO6RS_TEST_CHECK(registry.lookupClassOverride(mode, first));
    LO6RS_TEST_CHECK(!registry.lookupClassOverride(mode, second));
    auto source_ptr = first.create();
    auto target_ptr = first.create();
    CContext context;
    context.knowledge().m_pAssetContext = first_ptr;
    const auto bytes = source_ptr->serialize(mode, registry, context);
    std::istringstream input(bytes);
    target_ptr->deserialize(input, bytes.size(), mode, registry, context);
    LO6RS_TEST_CHECK(dynamic_cast<CDispatchBase&>(*target_ptr).m_value == 42);
    context.knowledge().m_pAssetContext = second_ptr;
    rejects([&] { (void)source_ptr->serialize(mode, registry, context); });
    rejects([&] { (void)second.create()->serialize(mode, registry, context); });
    source_ptr.reset();
    target_ptr.reset();
    first_ptr.reset();
    LO6RS_TEST_CHECK(!owner_ptr.expired());
    registry.removeClassMode(mode, first);
    LO6RS_TEST_CHECK(owner_ptr.expired());
}
static void bridges() {
    CSerializationRegistry registry;
    registry.registerMode(ASSET, CDocumentConfiguration::text());
    registry.registerMode(COMPACT, CDocumentConfiguration::wire());
    auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"DispatchRuntime", "Dispatch Runtime"}, &CDispatchBase::GetStaticClassInfo());
    const auto* info_ptr = &register_runtime_class(std::move(definition_ptr));
    auto source_ptr = info_ptr->create();
    auto target_ptr = info_ptr->create();
    auto& source = dynamic_cast<CDispatchBase&>(*source_ptr);
    auto& target = dynamic_cast<CDispatchBase&>(*target_ptr);
    rejects([&] { (void)source.serialize(DefaultSerializationTypes::TEXT, registry); });
    roundtrip(source, target, ASSET, registry);
    auto unknown_ptr = CDispatchBase::lo6rsMakeUnknown();
    rejects([&] { (void)unknown_ptr->serialize(DefaultSerializationTypes::TEXT, registry); });
    LO6RS_TEST_CHECK(registry.select(*unknown_ptr, ASSET) == registry.lookup(COMPACT));
}
int main() {
    try {
        dispatch();
        bridges();
        applicationOverrides();
        contextualOverrides();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
