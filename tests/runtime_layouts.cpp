#include <lo6rs/lo6rs.hpp>
#include <lo6rs/metadata.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace fs = std::filesystem;
namespace probe {
std::size_t outstanding();
bool owns(const void*);
void fail_after(std::size_t);
void cancel_failure();
} // namespace probe
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
template <class F> void rejects(F&& f) {
    try {
        f();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected rejection");
}
struct CBehavior : CObject {
    int m_rank = 2;
    virtual int score() const = 0;
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CBehavior, CObject);
};
struct CUnknownBehavior : CBehavior {
    int score() const override {
        return -1;
    }
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CUnknownBehavior, CBehavior);
};
LO6RS_REGISTER_UNKNOWN(CBehavior, CUnknownBehavior)
LO6RS_BEGIN_CLASS_NAMED(CBehavior, "Behavior", "Layout Behavior")
LO6RS_CLASS_METADATA("version", 1);
LO6RS_PROPERTY_NAMED(m_rank, "rank", "Rank", integer_type<int>(0, 10, 2));
LO6RS_PROPERTY_METADATA_NAMED("rank", "priority", 1);
LO6RS_METHOD(score, "Score", integer_type<int>(0, 100));
builder_ptr->markRuntimeExtensible("score", true);
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CUnknownBehavior, "UnknownBehavior", "Unknown Layout Behavior")
LO6RS_CLASS_METADATA("version", 1);
LO6RS_END_CLASS()
struct CBridge : CRuntimeDefined<CBehavior> {
    using CRuntimeDefined<CBehavior>::CRuntimeDefined;
    int score() const override {
        return memory::any_cast<int>(dispatch_runtime_method(CObjectView(*this), "score"));
    }
};
struct CWrongBridge : CBehavior {
    const CClassInfo& m_descriptor;
    explicit CWrongBridge(const CClassInfo& cls) : m_descriptor(cls) {}
    const CClassInfo& GetClassInfo() const override {
        return m_descriptor;
    }
    int score() const override {
        return 0;
    }
};
struct CWorld : CObject {
    std::vector<std::shared_ptr<CBehavior>> m_objects;
    std::weak_ptr<CBehavior> m_pAlias;
    LO6RS_DECLARE_CLASS(CWorld, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CWorld, "World", "Layout World")
LO6RS_CLASS_METADATA("version", 1);
LO6RS_PROPERTY_NAMED(m_objects, "objects", "Objects",
                     sequence_type<std::shared_ptr<CBehavior>>(shared_object_type<CBehavior>()));
LO6RS_PROPERTY_METADATA_NAMED("objects", "priority", 1);
LO6RS_PROPERTY_NAMED(m_pAlias, "alias", "Alias", weak_object_type<CBehavior>());
LO6RS_PROPERTY_METADATA_NAMED("alias", "priority", 1);
LO6RS_END_CLASS()
std::unique_ptr<CRuntimeDefinedClass> definition(bool hunter_bool) {
    auto cls_ptr =
        std::make_unique<CRuntimeDefinedClass>(hunter_bool ? CName{"HunterLayout", "Hunter Layout"}
                                                           : CName{"GrazerLayout", "Grazer Layout"},
                                               &CBehavior::GetStaticClassInfo());
    cls_ptr->addMetadata("version", 3);
    cls_ptr->addRuntimeProperty(CName{"enabled", "Enabled"}, boolean_type(true));
    cls_ptr->addPropertyMetadata("enabled", "priority", 1);
    if (hunter_bool) {
        cls_ptr->addRuntimeProperty(CName{"aggression", "Aggression"}, integer_type<int>(1, 9, 4));
        cls_ptr->addPropertyMetadata("aggression", "priority", 2);
        cls_ptr->addRuntimeProperty(CName{"radius", "Pursuit Radius"},
                                    float_type<double>(0, 100, 2.5));
        cls_ptr->addPropertyMetadata("radius", "priority", 3);
        cls_ptr->addRuntimeProperty(CName{"peer", "Peer"}, shared_object_type<CBehavior>());
        cls_ptr->addPropertyMetadata("peer", "priority", 4);
    } else {
        cls_ptr->addRuntimeProperty(
            CName{"food", "Preferred Food"},
            enum_type<int>({{3, {"grass", "Grass"}}, {9, {"fruit", "Fruit"}}}, 3));
        cls_ptr->addPropertyMetadata("food", "priority", 2);
        cls_ptr->addRuntimeProperty(CName{"caution", "Caution"}, integer_type<int>(0, 10, 5));
        cls_ptr->addPropertyMetadata("caution", "priority", 3);
    }
    cls_ptr->implementMethod("score",
                             [property = hunter_bool ? "aggression" : "caution"](
                                 CObjectView self, const std::vector<memory::any>&) -> memory::any {
                                 const auto& object = self.read();
                                 return dynamic_cast<const CBehavior&>(object).m_rank *
                                        object.GetClassInfo().property(property).get<int>(object);
                             });
    return cls_ptr;
}
const CClassInfo& define(bool hunter_bool) {
    return register_runtime_class(definition(hunter_bool), [](const CClassInfo& cls) {
        return std::make_unique<CBridge>(cls);
    });
}
void check_defaults(const CClassInfo& hunter, const CClassInfo& grazer) {
    auto a_ptr = hunter.create(), b_ptr = grazer.create();
    auto& x = dynamic_cast<CBridge&>(*a_ptr);
    auto& y = dynamic_cast<CBridge&>(*b_ptr);
    LO6RS_TEST_CHECK(typeid(x) == typeid(y) && &x.GetClassInfo() != &y.GetClassInfo());
    LO6RS_TEST_CHECK(x.score() == 8 && y.score() == 10);
    LO6RS_TEST_CHECK(hunter.properties().size() == 5 && grazer.properties().size() == 4);
    LO6RS_TEST_CHECK(hunter.property("enabled").get<bool>(x));
    LO6RS_TEST_CHECK(hunter.property("radius").get<double>(x) == 2.5);
    LO6RS_TEST_CHECK(grazer.property("food").get<int>(y) == 3);
    LO6RS_TEST_CHECK(!hunter.property("rank").isRuntime());
    LO6RS_TEST_CHECK(hunter.property("aggression").isRuntime());
    LO6RS_TEST_CHECK(hunter.property("rank").address(x) == &x.m_rank);
    LO6RS_TEST_CHECK(hunter.property("aggression").address(x) != nullptr);
    rejects([&] { hunter.property("enabled").get<bool>(y); });
    rejects([&] { grazer.property("food").get<double>(y); });
    rejects([&] { hunter.property("aggression").set(x, 10); });
    LO6RS_TEST_CHECK(x.score() == 8);
    auto& p = hunter.property("aggression");
    p.set(x, 7);
    CBridge copy(x);
    LO6RS_TEST_CHECK(copy.score() == 14 && p.address(x) != p.address(copy));
    p.set(copy, 8);
    LO6RS_TEST_CHECK(x.score() == 14 && copy.score() == 16);
    LO6RS_TEST_CHECK(probe::owns(p.address(x)) && probe::owns(p.address(copy)));
    auto before = probe::outstanding();
    probe::fail_after(2);
    rejects([&] { x = copy; });
    probe::cancel_failure();
    LO6RS_TEST_CHECK(x.score() == 14 && copy.score() == 16 && probe::outstanding() == before);
    auto view = CObjectView(x);
    x = copy;
    LO6RS_TEST_CHECK(view.alive() && &view.read() == &x && x.score() == 16);
    p.set(copy, 6);
    LO6RS_TEST_CHECK(x.score() == 16);
    rejects([&] { x = y; });
    LO6RS_TEST_CHECK(x.score() == 16 && y.score() == 10);
    p.reset(x);
    LO6RS_TEST_CHECK(x.score() == 8);
    editor::CSession edit;
    edit.select(x);
    edit.edit("aggression", 9);
    LO6RS_TEST_CHECK(x.score() == 18 && edit.undo() && x.score() == 8 && edit.redo() &&
                     x.score() == 18);
    rejects([&] { edit.edit("aggression", 0); });
    LO6RS_TEST_CHECK(x.score() == 18);
    scripting::CSession script;
    auto token = script.bind(y);
    LO6RS_TEST_CHECK(std::get<std::string>(script.get(token, "food")) == "grass");
    script.set(token, "food", std::string("fruit"));
    LO6RS_TEST_CHECK(grazer.property("food").get<int>(y) == 9);
    LO6RS_TEST_CHECK(
        memory::any_cast<int>(hunter.property("aggression").metadata("priority").m_value) == 2);
    before = probe::outstanding();
    probe::fail_after(3);
    rejects([&] { hunter.create(); });
    probe::cancel_failure();
    LO6RS_TEST_CHECK(probe::outstanding() == before);
    std::ostringstream out;
    write_object(out, x, format<CText>());
    auto invalid = out.str();
    auto pos = invalid.find("\"Aggression\" = 9");
    LO6RS_TEST_CHECK(pos != std::string::npos);
    invalid.replace(pos, std::string("\"Aggression\" = 9").size(), "\"Aggression\" = 0");
    std::istringstream malformed(invalid);
    rejects([&] { read_object(malformed, x, format<CText>()); });
    LO6RS_TEST_CHECK(x.score() == 18);
    metadata::CSnapshot snapshot;
    bool found = false;
    for (const auto* cls_ptr : snapshot.root().m_children.at(0)->m_children)
        if (cls_ptr->m_programmatic == "HunterLayout")
            for (const auto* prop_ptr : cls_ptr->m_children)
                if (prop_ptr->m_programmatic == "aggression")
                    found = std::find(prop_ptr->m_details.begin(), prop_ptr->m_details.end(),
                                      "storage: runtime") != prop_ptr->m_details.end();
    LO6RS_TEST_CHECK(found);
}
void invalid_definitions() {
    const auto size = class_registry().size();
    auto cls_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"bad", "Bad"},
                                                          &CBehavior::GetStaticClassInfo());
    rejects([&] { cls_ptr->addRuntimeProperty(CName{"rank", "Other"}, integer_type<int>()); });
    rejects([&] { cls_ptr->addRuntimeProperty(CName{"other", "Rank"}, integer_type<int>()); });
    rejects([&] { cls_ptr->addRuntimeProperty(CName{"null", "Null"}, TypedType<int>{}); });
    rejects([&] {
        cls_ptr->addRuntimeProperty(CName{"nonnull", "Nonnull"},
                                    shared_object_type<CBehavior>(false));
    });
    rejects([&] { CBridge unregistered(*cls_ptr); });
    rejects([&] {
        register_runtime_class(std::move(cls_ptr),
                               [](const CClassInfo& c) { return std::make_unique<CBridge>(c); });
    });
    LO6RS_TEST_CHECK(class_registry().size() == size);
    auto missing_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"missing", "Missing"},
                                                              &CBehavior::GetStaticClassInfo());
    missing_ptr->addMetadata("version", 1);
    missing_ptr->addRuntimeProperty(CName{"field", "Field"}, integer_type<int>());
    rejects([&] {
        register_runtime_class(std::move(missing_ptr),
                               [](const CClassInfo& c) { return std::make_unique<CBridge>(c); });
    });
    LO6RS_TEST_CHECK(class_registry().size() == size);
    auto wrong_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"wrong", "Wrong"},
                                                            &CWorld::GetStaticClassInfo());
    wrong_ptr->addMetadata("version", 1);
    const auto* incompatible_ptr = wrong_ptr.get();
    register_runtime_class(std::move(wrong_ptr),
                           [](const CClassInfo& c) { return std::make_unique<CBridge>(c); });
    rejects([&] { incompatible_ptr->create(); });
    auto fake_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"fake", "Fake"},
                                                           &CBehavior::GetStaticClassInfo());
    fake_ptr->addMetadata("version", 1);
    fake_ptr->implementMethod(
        "score", [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 0; });
    const auto* nonbridge_ptr = fake_ptr.get();
    register_runtime_class(std::move(fake_ptr),
                           [](const CClassInfo& c) { return std::make_unique<CWrongBridge>(c); });
    rejects([&] { nonbridge_ptr->create(); });
}
void inherited_layout(const CClassInfo& parent) {
    auto cls_ptr =
        std::make_unique<CRuntimeDefinedClass>(CName{"ExpertHunter", "Expert Hunter"}, &parent);
    cls_ptr->addMetadata("version", 1);
    cls_ptr->addRuntimeProperty(CName{"experience", "Experience"}, integer_type<int>(0, 10, 2));
    cls_ptr->addPropertyMetadata("experience", "priority", 1);
    auto* builder_ptr = cls_ptr.get();
    register_runtime_class(std::move(cls_ptr),
                           [](const CClassInfo& info) { return std::make_unique<CBridge>(info); });
    const auto& derived = *builder_ptr;
    rejects([&] { builder_ptr->addRuntimeProperty(CName{"late", "Late"}, integer_type<int>()); });
    auto obj_ptr = derived.create();
    LO6RS_TEST_CHECK(derived.isA(parent) && derived.properties().size() == 6);
    LO6RS_TEST_CHECK(&derived.property("aggression") == &parent.property("aggression"));
    parent.property("aggression").set(*obj_ptr, 6);
    LO6RS_TEST_CHECK(dynamic_cast<CBehavior&>(*obj_ptr).score() == 12);
    LO6RS_TEST_CHECK(derived.property("experience").get<int>(*obj_ptr) == 2);
    auto direct_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"DataOnly", "Data Only"},
                                                             &CObject::GetStaticClassInfo());
    direct_ptr->addMetadata("version", 1);
    direct_ptr->addRuntimeProperty(CName{"text", "Text"}, string_type());
    direct_ptr->addPropertyMetadata("text", "priority", 1);
    auto* data_ptr = direct_ptr.get();
    register_runtime_class(std::move(direct_ptr), [](const CClassInfo& info) {
        return std::make_unique<CRuntimeDefinedObject>(info);
    });
    auto value_ptr = data_ptr->create();
    data_ptr->property("text").set(*value_ptr, std::string("runtime"));
    LO6RS_TEST_CHECK(data_ptr->property("text").get<std::string>(*value_ptr) == "runtime");
}
const CFormat* g_testFormats[] = {&format<CText>(), &format<CBinary>(), &format<CWire>()};
void produce(const fs::path& dir) {
    const auto& hunter = define(true);
    const auto& grazer = define(false);
    check_defaults(hunter, grazer);
    inherited_layout(hunter);
    auto x_ptr = std::dynamic_pointer_cast<CBehavior>(memory::share(hunter.create()));
    auto y_ptr = std::dynamic_pointer_cast<CBehavior>(memory::share(grazer.create()));
    hunter.property("aggression").set(*x_ptr, 6);
    hunter.property("peer").set(*x_ptr, y_ptr);
    grazer.property("food").set(*y_ptr, 9);
    CWorld world;
    world.m_objects = {x_ptr, y_ptr, x_ptr};
    world.m_pAlias = y_ptr;
    for (int i = 0; i < 3; ++i) {
        std::ofstream out(dir / std::to_string(i), std::ios::binary);
        write_graph(out, world, *g_testFormats[i]);
        LO6RS_TEST_CHECK(out);
    }
    invalid_definitions();
}
void consume(const fs::path& dir) {
    int loads = 0;
    CContext c;
    c.policy().m_loadGraphClass = [&](std::string_view name, const CFormat&) {
        LO6RS_TEST_CHECK(name == "Hunter Layout" || name == "Grazer Layout");
        ++loads;
        define(name == "Hunter Layout");
    };
    for (int i = 0; i < 3; ++i) {
        std::ifstream in(dir / std::to_string(i), std::ios::binary);
        LO6RS_TEST_CHECK(in);
        std::string bytes{std::istreambuf_iterator<char>(in), {}};
        if (i == 0) {
            std::istringstream strict(bytes);
            rejects([&] { read_graph(strict, *g_testFormats[i]); });
            LO6RS_TEST_CHECK(loads == 0);
            CContext recovery;
            recovery.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
            recovery.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
            std::istringstream missing(bytes);
            auto opaque = read_graph(missing, *g_testFormats[i], recovery);
            LO6RS_TEST_CHECK(opaque.unknownClasses().size() == 2);
            auto& fallback = dynamic_cast<CWorld&>(opaque.root());
            LO6RS_TEST_CHECK(dynamic_cast<CUnknownBehavior*>(fallback.m_objects[0].get()));
            LO6RS_TEST_CHECK(fallback.m_objects[0]->score() == -1);
            LO6RS_TEST_CHECK(fallback.m_objects[0]
                                 ->genericData()
                                 ->m_pUnknownClass->m_missingRequiredMetadata.size() == 1);
            std::ostringstream preserved;
            write_graph(preserved, opaque, *g_testFormats[i], recovery);
            LO6RS_TEST_CHECK(preserved.str() == bytes);
        }
        std::istringstream data(bytes);
        auto graph = read_graph(data, *g_testFormats[i], c);
        auto& world = dynamic_cast<CWorld&>(graph.root());
        LO6RS_TEST_CHECK(world.m_objects.size() == 3 && world.m_objects[0] == world.m_objects[2]);
        LO6RS_TEST_CHECK(world.m_pAlias.lock() == world.m_objects[1]);
        auto& x = dynamic_cast<CBridge&>(*world.m_objects[0]);
        auto& y = dynamic_cast<CBridge&>(*world.m_objects[1]);
        LO6RS_TEST_CHECK(x.score() == 12 && y.score() == 10);
        LO6RS_TEST_CHECK(x.GetClassInfo().property("peer").get<std::shared_ptr<CBehavior>>(x) ==
                         world.m_objects[1]);
        LO6RS_TEST_CHECK(y.GetClassInfo().property("food").get<int>(y) == 9);
        LO6RS_TEST_CHECK(!x.genericData() && !y.genericData() && loads == 2 &&
                         graph.unknownClasses().empty());
        std::ostringstream out;
        write_graph(out, graph, *g_testFormats[i], c);
        LO6RS_TEST_CHECK(out.str() == bytes);
    }
}
int main(int argc, char** argv_ptr) {
    try {
        LO6RS_TEST_CHECK(argc == 3);
        if (std::string_view(argv_ptr[1]) == "produce")
            produce(argv_ptr[2]);
        else if (std::string_view(argv_ptr[1]) == "consume")
            consume(argv_ptr[2]);
        else
            throw std::runtime_error("unknown mode");
        std::cout << "runtime layouts " << argv_ptr[1] << ": PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
