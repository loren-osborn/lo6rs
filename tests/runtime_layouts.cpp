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
#define CHECK(...)                                                                                 \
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
    int rank = 2;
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
LO6RS_PROPERTY(rank, "Rank", integer_type<int>(0, 10, 2));
LO6RS_PROPERTY_METADATA(rank, "priority", 1);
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
    const CClassInfo& descriptor;
    explicit CWrongBridge(const CClassInfo& cls) : descriptor(cls) {}
    const CClassInfo& classInfo() const override {
        return descriptor;
    }
    int score() const override {
        return 0;
    }
};
struct CWorld : CObject {
    std::vector<std::shared_ptr<CBehavior>> objects;
    std::weak_ptr<CBehavior> alias;
    LO6RS_DECLARE_CLASS(CWorld, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CWorld, "World", "Layout World")
LO6RS_CLASS_METADATA("version", 1);
LO6RS_PROPERTY(objects, "Objects",
               sequence_type<std::shared_ptr<CBehavior>>(shared_object_type<CBehavior>()));
LO6RS_PROPERTY_METADATA(objects, "priority", 1);
LO6RS_PROPERTY(alias, "Alias", weak_object_type<CBehavior>());
LO6RS_PROPERTY_METADATA(alias, "priority", 1);
LO6RS_END_CLASS()
std::unique_ptr<CRuntimeDefinedClass> definition(bool hunter) {
    auto cls = std::make_unique<CRuntimeDefinedClass>(
        hunter ? CName{"HunterLayout", "Hunter Layout"} : CName{"GrazerLayout", "Grazer Layout"},
        &CBehavior::staticClassInfo());
    cls->addMetadata("version", 3);
    cls->addRuntimeProperty(CName{"enabled", "Enabled"}, boolean_type(true));
    cls->addPropertyMetadata("enabled", "priority", 1);
    if (hunter) {
        cls->addRuntimeProperty(CName{"aggression", "Aggression"}, integer_type<int>(1, 9, 4));
        cls->addPropertyMetadata("aggression", "priority", 2);
        cls->addRuntimeProperty(CName{"radius", "Pursuit Radius"},
                                  float_type<double>(0, 100, 2.5));
        cls->addPropertyMetadata("radius", "priority", 3);
        cls->addRuntimeProperty(CName{"peer", "Peer"}, shared_object_type<CBehavior>());
        cls->addPropertyMetadata("peer", "priority", 4);
    } else {
        cls->addRuntimeProperty(
            CName{"food", "Preferred Food"},
            enum_type<int>({{3, {"grass", "Grass"}}, {9, {"fruit", "Fruit"}}}, 3));
        cls->addPropertyMetadata("food", "priority", 2);
        cls->addRuntimeProperty(CName{"caution", "Caution"}, integer_type<int>(0, 10, 5));
        cls->addPropertyMetadata("caution", "priority", 3);
    }
    cls->implementMethod("score",
                          [property = hunter ? "aggression" : "caution"](
                              CObjectView self, const std::vector<memory::any>&) -> memory::any {
                              const auto& object = self.read();
                              return dynamic_cast<const CBehavior&>(object).rank *
                                     object.classInfo().property(property).get<int>(object);
                          });
    return cls;
}
const CClassInfo& define(bool hunter) {
    return register_runtime_class(
        definition(hunter), [](const CClassInfo& cls) { return std::make_unique<CBridge>(cls); });
}
void check_defaults(const CClassInfo& hunter, const CClassInfo& grazer) {
    auto a = hunter.create(), b = grazer.create();
    auto& x = dynamic_cast<CBridge&>(*a);
    auto& y = dynamic_cast<CBridge&>(*b);
    CHECK(typeid(x) == typeid(y) && &x.classInfo() != &y.classInfo());
    CHECK(x.score() == 8 && y.score() == 10);
    CHECK(hunter.properties().size() == 5 && grazer.properties().size() == 4);
    CHECK(hunter.property("enabled").get<bool>(x));
    CHECK(hunter.property("radius").get<double>(x) == 2.5);
    CHECK(grazer.property("food").get<int>(y) == 3);
    CHECK(!hunter.property("rank").isRuntime());
    CHECK(hunter.property("aggression").isRuntime());
    CHECK(hunter.property("rank").offset(x) < sizeof(CBridge));
    rejects([&] { hunter.property("aggression").offset(x); });
    rejects([&] { hunter.property("enabled").get<bool>(y); });
    rejects([&] { grazer.property("food").get<double>(y); });
    rejects([&] { hunter.property("aggression").set(x, 10); });
    CHECK(x.score() == 8);
    auto& p = hunter.property("aggression");
    p.set(x, 7);
    CBridge copy(x);
    CHECK(copy.score() == 14 && p.address(x) != p.address(copy));
    p.set(copy, 8);
    CHECK(x.score() == 14 && copy.score() == 16);
    CHECK(probe::owns(p.address(x)) && probe::owns(p.address(copy)));
    auto before = probe::outstanding();
    probe::fail_after(2);
    rejects([&] { x = copy; });
    probe::cancel_failure();
    CHECK(x.score() == 14 && copy.score() == 16 && probe::outstanding() == before);
    auto view = CObjectView(x);
    x = copy;
    CHECK(view.alive() && &view.read() == &x && x.score() == 16);
    p.set(copy, 6);
    CHECK(x.score() == 16);
    rejects([&] { x = y; });
    CHECK(x.score() == 16 && y.score() == 10);
    p.reset(x);
    CHECK(x.score() == 8);
    editor::CSession edit;
    edit.select(x);
    edit.edit("aggression", 9);
    CHECK(x.score() == 18 && edit.undo() && x.score() == 8 && edit.redo() && x.score() == 18);
    rejects([&] { edit.edit("aggression", 0); });
    CHECK(x.score() == 18);
    scripting::CSession script;
    auto token = script.bind(y);
    CHECK(std::get<std::string>(script.get(token, "food")) == "grass");
    script.set(token, "food", std::string("fruit"));
    CHECK(grazer.property("food").get<int>(y) == 9);
    CHECK(memory::any_cast<int>(hunter.property("aggression").metadata("priority").m_value) == 2);
    before = probe::outstanding();
    probe::fail_after(3);
    rejects([&] { hunter.create(); });
    probe::cancel_failure();
    CHECK(probe::outstanding() == before);
    std::ostringstream out;
    write_object(out, x, format<CText>());
    auto invalid = out.str();
    auto pos = invalid.find("\"Aggression\" = 9");
    CHECK(pos != std::string::npos);
    invalid.replace(pos, std::string("\"Aggression\" = 9").size(), "\"Aggression\" = 0");
    std::istringstream malformed(invalid);
    rejects([&] { read_object(malformed, x, format<CText>()); });
    CHECK(x.score() == 18);
    metadata::CSnapshot snapshot;
    bool found = false;
    for (const auto* cls : snapshot.root().m_children.at(0)->m_children)
        if (cls->m_programmatic == "HunterLayout")
            for (const auto* prop : cls->m_children)
                if (prop->m_programmatic == "aggression")
                    found = std::find(prop->m_details.begin(), prop->m_details.end(),
                                      "storage: runtime") != prop->m_details.end();
    CHECK(found);
}
void invalid_definitions() {
    const auto size = class_registry().size();
    auto cls =
        std::make_unique<CRuntimeDefinedClass>(CName{"bad", "Bad"}, &CBehavior::staticClassInfo());
    rejects([&] { cls->addRuntimeProperty(CName{"rank", "Other"}, integer_type<int>()); });
    rejects([&] { cls->addRuntimeProperty(CName{"other", "Rank"}, integer_type<int>()); });
    rejects([&] { cls->addRuntimeProperty(CName{"null", "Null"}, TypedType<int>{}); });
    rejects([&] {
        cls->addRuntimeProperty(CName{"nonnull", "Nonnull"}, shared_object_type<CBehavior>(false));
    });
    rejects([&] { CBridge unregistered(*cls); });
    rejects([&] {
        register_runtime_class(std::move(cls),
                               [](const CClassInfo& c) { return std::make_unique<CBridge>(c); });
    });
    CHECK(class_registry().size() == size);
    auto missing = std::make_unique<CRuntimeDefinedClass>(CName{"missing", "Missing"},
                                                          &CBehavior::staticClassInfo());
    missing->addMetadata("version", 1);
    missing->addRuntimeProperty(CName{"field", "Field"}, integer_type<int>());
    rejects([&] {
        register_runtime_class(std::move(missing),
                               [](const CClassInfo& c) { return std::make_unique<CBridge>(c); });
    });
    CHECK(class_registry().size() == size);
    auto wrong =
        std::make_unique<CRuntimeDefinedClass>(CName{"wrong", "Wrong"}, &CWorld::staticClassInfo());
    wrong->addMetadata("version", 1);
    const auto* incompatible = wrong.get();
    register_runtime_class(std::move(wrong),
                           [](const CClassInfo& c) { return std::make_unique<CBridge>(c); });
    rejects([&] { incompatible->create(); });
    auto fake = std::make_unique<CRuntimeDefinedClass>(CName{"fake", "Fake"},
                                                       &CBehavior::staticClassInfo());
    fake->addMetadata("version", 1);
    fake->implementMethod(
        "score", [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 0; });
    const auto* nonbridge = fake.get();
    register_runtime_class(std::move(fake),
                           [](const CClassInfo& c) { return std::make_unique<CWrongBridge>(c); });
    rejects([&] { nonbridge->create(); });
}
void inherited_layout(const CClassInfo& parent) {
    auto cls =
        std::make_unique<CRuntimeDefinedClass>(CName{"ExpertHunter", "Expert Hunter"}, &parent);
    cls->addMetadata("version", 1);
    cls->addRuntimeProperty(CName{"experience", "Experience"}, integer_type<int>(0, 10, 2));
    cls->addPropertyMetadata("experience", "priority", 1);
    auto* builder = cls.get();
    register_runtime_class(std::move(cls),
                           [](const CClassInfo& info) { return std::make_unique<CBridge>(info); });
    const auto& derived = *builder;
    rejects([&] { builder->addRuntimeProperty(CName{"late", "Late"}, integer_type<int>()); });
    auto obj = derived.create();
    CHECK(derived.isA(parent) && derived.properties().size() == 6);
    CHECK(&derived.property("aggression") == &parent.property("aggression"));
    parent.property("aggression").set(*obj, 6);
    CHECK(dynamic_cast<CBehavior&>(*obj).score() == 12);
    CHECK(derived.property("experience").get<int>(*obj) == 2);
    auto direct = std::make_unique<CRuntimeDefinedClass>(CName{"DataOnly", "Data Only"},
                                                         &CObject::staticClassInfo());
    direct->addMetadata("version", 1);
    direct->addRuntimeProperty(CName{"text", "Text"}, string_type());
    direct->addPropertyMetadata("text", "priority", 1);
    auto* data = direct.get();
    register_runtime_class(std::move(direct), [](const CClassInfo& info) {
        return std::make_unique<CRuntimeDefinedObject>(info);
    });
    auto value = data->create();
    data->property("text").set(*value, std::string("runtime"));
    CHECK(data->property("text").get<std::string>(*value) == "runtime");
}
const CFormat* test_formats[] = {&format<CText>(), &format<CBinary>(), &format<CWire>()};
void produce(const fs::path& dir) {
    const auto& hunter = define(true);
    const auto& grazer = define(false);
    check_defaults(hunter, grazer);
    inherited_layout(hunter);
    auto x = std::dynamic_pointer_cast<CBehavior>(memory::share(hunter.create()));
    auto y = std::dynamic_pointer_cast<CBehavior>(memory::share(grazer.create()));
    hunter.property("aggression").set(*x, 6);
    hunter.property("peer").set(*x, y);
    grazer.property("food").set(*y, 9);
    CWorld world;
    world.objects = {x, y, x};
    world.alias = y;
    for (int i = 0; i < 3; ++i) {
        std::ofstream out(dir / std::to_string(i), std::ios::binary);
        write_graph(out, world, *test_formats[i]);
        CHECK(out);
    }
    invalid_definitions();
}
void consume(const fs::path& dir) {
    int loads = 0;
    CContext c;
    c.m_loadGraphClass = [&](std::string_view name, const CFormat&) {
        CHECK(name == "Hunter Layout" || name == "Grazer Layout");
        ++loads;
        define(name == "Hunter Layout");
    };
    for (int i = 0; i < 3; ++i) {
        std::ifstream in(dir / std::to_string(i), std::ios::binary);
        CHECK(in);
        std::string bytes{std::istreambuf_iterator<char>(in), {}};
        if (i == 0) {
            std::istringstream strict(bytes);
            rejects([&] { read_graph(strict, *test_formats[i]); });
            CHECK(loads == 0);
            CContext recovery;
            recovery.m_unknownClasses = UnknownClassPolicy::PRESERVE;
            recovery.m_unknownFields = UnknownFieldPolicy::PRESERVE;
            std::istringstream missing(bytes);
            auto opaque = read_graph(missing, *test_formats[i], recovery);
            CHECK(opaque.unknownClasses().size() == 2);
            auto& fallback = dynamic_cast<CWorld&>(opaque.root());
            CHECK(dynamic_cast<CUnknownBehavior*>(fallback.objects[0].get()));
            CHECK(fallback.objects[0]->score() == -1);
            CHECK(fallback.objects[0]
                      ->genericData()
                      ->m_pUnknownClass->m_missingRequiredMetadata.size() == 1);
            std::ostringstream preserved;
            write_graph(preserved, opaque, *test_formats[i], recovery);
            CHECK(preserved.str() == bytes);
        }
        std::istringstream data(bytes);
        auto graph = read_graph(data, *test_formats[i], c);
        auto& world = dynamic_cast<CWorld&>(graph.root());
        CHECK(world.objects.size() == 3 && world.objects[0] == world.objects[2]);
        CHECK(world.alias.lock() == world.objects[1]);
        auto& x = dynamic_cast<CBridge&>(*world.objects[0]);
        auto& y = dynamic_cast<CBridge&>(*world.objects[1]);
        CHECK(x.score() == 12 && y.score() == 10);
        CHECK(x.classInfo().property("peer").get<std::shared_ptr<CBehavior>>(x) ==
              world.objects[1]);
        CHECK(y.classInfo().property("food").get<int>(y) == 9);
        CHECK(!x.genericData() && !y.genericData() && loads == 2 &&
              graph.unknownClasses().empty());
        std::ostringstream out;
        write_graph(out, graph, *test_formats[i], c);
        CHECK(out.str() == bytes);
    }
}
int main(int argc, char** argv) {
    try {
        CHECK(argc == 3);
        if (std::string_view(argv[1]) == "produce")
            produce(argv[2]);
        else if (std::string_view(argv[1]) == "consume")
            consume(argv[2]);
        else
            throw std::runtime_error("unknown mode");
        std::cout << "runtime layouts " << argv[1] << ": PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
