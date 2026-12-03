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
struct Behavior : CObject {
    int rank = 2;
    virtual int score() const = 0;
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(Behavior, CObject);
};
struct UnknownBehavior : Behavior {
    int score() const override {
        return -1;
    }
    LO6RS_DECLARE_CLASS_NO_BRIDGES(UnknownBehavior, Behavior);
};
LO6RS_REGISTER_UNKNOWN(Behavior, UnknownBehavior)
LO6RS_BEGIN_CLASS(Behavior, "Layout Behavior")
LO6RS_CLASS_METADATA("version", 1);
LO6RS_PROPERTY(rank, "Rank", integer_type<int>(0, 10, 2));
LO6RS_PROPERTY_METADATA(rank, "priority", 1);
LO6RS_METHOD(score, "Score", integer_type<int>(0, 100));
builder->mark_runtime_extensible("score", true);
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(UnknownBehavior, "Unknown Layout Behavior")
LO6RS_CLASS_METADATA("version", 1);
LO6RS_END_CLASS()
struct Bridge : CRuntimeDefined<Behavior> {
    using CRuntimeDefined<Behavior>::CRuntimeDefined;
    int score() const override {
        return memory::any_cast<int>(dispatch_runtime_method(ObjectView(*this), "score"));
    }
};
struct WrongBridge : Behavior {
    const CClassInfo& descriptor;
    explicit WrongBridge(const CClassInfo& cls) : descriptor(cls) {}
    const CClassInfo& class_info() const override {
        return descriptor;
    }
    int score() const override {
        return 0;
    }
};
struct World : CObject {
    std::vector<std::shared_ptr<Behavior>> objects;
    std::weak_ptr<Behavior> alias;
    LO6RS_DECLARE_CLASS(World, CObject);
};
LO6RS_BEGIN_CLASS(World, "Layout World")
LO6RS_CLASS_METADATA("version", 1);
LO6RS_PROPERTY(objects, "Objects",
               sequence_type<std::shared_ptr<Behavior>>(shared_object_type<Behavior>()));
LO6RS_PROPERTY_METADATA(objects, "priority", 1);
LO6RS_PROPERTY(alias, "Alias", weak_object_type<Behavior>());
LO6RS_PROPERTY_METADATA(alias, "priority", 1);
LO6RS_END_CLASS()
std::unique_ptr<CRuntimeDefinedClass> definition(bool hunter) {
    auto cls = std::make_unique<CRuntimeDefinedClass>(
        hunter ? Name{"HunterLayout", "Hunter Layout"} : Name{"GrazerLayout", "Grazer Layout"},
        &Behavior::static_class_info());
    cls->add_metadata("version", 3);
    cls->add_runtime_property(Name{"enabled", "Enabled"}, boolean_type(true));
    cls->add_property_metadata("enabled", "priority", 1);
    if (hunter) {
        cls->add_runtime_property(Name{"aggression", "Aggression"}, integer_type<int>(1, 9, 4));
        cls->add_property_metadata("aggression", "priority", 2);
        cls->add_runtime_property(Name{"radius", "Pursuit Radius"},
                                  float_type<double>(0, 100, 2.5));
        cls->add_property_metadata("radius", "priority", 3);
        cls->add_runtime_property(Name{"peer", "Peer"}, shared_object_type<Behavior>());
        cls->add_property_metadata("peer", "priority", 4);
    } else {
        cls->add_runtime_property(
            Name{"food", "Preferred Food"},
            enum_type<int>({{3, {"grass", "Grass"}}, {9, {"fruit", "Fruit"}}}, 3));
        cls->add_property_metadata("food", "priority", 2);
        cls->add_runtime_property(Name{"caution", "Caution"}, integer_type<int>(0, 10, 5));
        cls->add_property_metadata("caution", "priority", 3);
    }
    cls->implement_method("score",
                          [property = hunter ? "aggression" : "caution"](
                              ObjectView self, const std::vector<memory::any>&) -> memory::any {
                              const auto& object = self.read();
                              return dynamic_cast<const Behavior&>(object).rank *
                                     object.class_info().property(property).get<int>(object);
                          });
    return cls;
}
const CClassInfo& define(bool hunter) {
    return register_runtime_class(
        definition(hunter), [](const CClassInfo& cls) { return std::make_unique<Bridge>(cls); });
}
void check_defaults(const CClassInfo& hunter, const CClassInfo& grazer) {
    auto a = hunter.create(), b = grazer.create();
    auto& x = dynamic_cast<Bridge&>(*a);
    auto& y = dynamic_cast<Bridge&>(*b);
    CHECK(typeid(x) == typeid(y) && &x.class_info() != &y.class_info());
    CHECK(x.score() == 8 && y.score() == 10);
    CHECK(hunter.properties().size() == 5 && grazer.properties().size() == 4);
    CHECK(hunter.property("enabled").get<bool>(x));
    CHECK(hunter.property("radius").get<double>(x) == 2.5);
    CHECK(grazer.property("food").get<int>(y) == 3);
    CHECK(!hunter.property("rank").is_runtime());
    CHECK(hunter.property("aggression").is_runtime());
    CHECK(hunter.property("rank").offset(x) < sizeof(Bridge));
    rejects([&] { hunter.property("aggression").offset(x); });
    rejects([&] { hunter.property("enabled").get<bool>(y); });
    rejects([&] { grazer.property("food").get<double>(y); });
    rejects([&] { hunter.property("aggression").set(x, 10); });
    CHECK(x.score() == 8);
    auto& p = hunter.property("aggression");
    p.set(x, 7);
    Bridge copy(x);
    CHECK(copy.score() == 14 && p.address(x) != p.address(copy));
    p.set(copy, 8);
    CHECK(x.score() == 14 && copy.score() == 16);
    CHECK(probe::owns(p.address(x)) && probe::owns(p.address(copy)));
    auto before = probe::outstanding();
    probe::fail_after(2);
    rejects([&] { x = copy; });
    probe::cancel_failure();
    CHECK(x.score() == 14 && copy.score() == 16 && probe::outstanding() == before);
    auto view = ObjectView(x);
    x = copy;
    CHECK(view.alive() && &view.read() == &x && x.score() == 16);
    p.set(copy, 6);
    CHECK(x.score() == 16);
    rejects([&] { x = y; });
    CHECK(x.score() == 16 && y.score() == 10);
    p.reset(x);
    CHECK(x.score() == 8);
    editor::Session edit;
    edit.select(x);
    edit.edit("aggression", 9);
    CHECK(x.score() == 18 && edit.undo() && x.score() == 8 && edit.redo() && x.score() == 18);
    rejects([&] { edit.edit("aggression", 0); });
    CHECK(x.score() == 18);
    scripting::Session script;
    auto token = script.bind(y);
    CHECK(std::get<std::string>(script.get(token, "food")) == "grass");
    script.set(token, "food", std::string("fruit"));
    CHECK(grazer.property("food").get<int>(y) == 9);
    CHECK(memory::any_cast<int>(hunter.property("aggression").metadata("priority").value) == 2);
    before = probe::outstanding();
    probe::fail_after(3);
    rejects([&] { hunter.create(); });
    probe::cancel_failure();
    CHECK(probe::outstanding() == before);
    std::ostringstream out;
    write_object(out, x, format<Text>());
    auto invalid = out.str();
    auto pos = invalid.find("\"Aggression\" = 9");
    CHECK(pos != std::string::npos);
    invalid.replace(pos, std::string("\"Aggression\" = 9").size(), "\"Aggression\" = 0");
    std::istringstream malformed(invalid);
    rejects([&] { read_object(malformed, x, format<Text>()); });
    CHECK(x.score() == 18);
    metadata::Snapshot snapshot;
    bool found = false;
    for (const auto* cls : snapshot.root().children.at(0)->children)
        if (cls->programmatic == "HunterLayout")
            for (const auto* prop : cls->children)
                if (prop->programmatic == "aggression")
                    found = std::find(prop->details.begin(), prop->details.end(),
                                      "storage: runtime") != prop->details.end();
    CHECK(found);
}
void invalid_definitions() {
    const auto size = class_registry().size();
    auto cls =
        std::make_unique<CRuntimeDefinedClass>(Name{"bad", "Bad"}, &Behavior::static_class_info());
    rejects([&] { cls->add_runtime_property(Name{"rank", "Other"}, integer_type<int>()); });
    rejects([&] { cls->add_runtime_property(Name{"other", "Rank"}, integer_type<int>()); });
    rejects([&] { cls->add_runtime_property(Name{"null", "Null"}, TypedType<int>{}); });
    rejects([&] {
        cls->add_runtime_property(Name{"nonnull", "Nonnull"}, shared_object_type<Behavior>(false));
    });
    rejects([&] { Bridge unregistered(*cls); });
    rejects([&] {
        register_runtime_class(std::move(cls),
                               [](const CClassInfo& c) { return std::make_unique<Bridge>(c); });
    });
    CHECK(class_registry().size() == size);
    auto missing = std::make_unique<CRuntimeDefinedClass>(Name{"missing", "Missing"},
                                                          &Behavior::static_class_info());
    missing->add_metadata("version", 1);
    missing->add_runtime_property(Name{"field", "Field"}, integer_type<int>());
    rejects([&] {
        register_runtime_class(std::move(missing),
                               [](const CClassInfo& c) { return std::make_unique<Bridge>(c); });
    });
    CHECK(class_registry().size() == size);
    auto wrong =
        std::make_unique<CRuntimeDefinedClass>(Name{"wrong", "Wrong"}, &World::static_class_info());
    wrong->add_metadata("version", 1);
    const auto* incompatible = wrong.get();
    register_runtime_class(std::move(wrong),
                           [](const CClassInfo& c) { return std::make_unique<Bridge>(c); });
    rejects([&] { incompatible->create(); });
    auto fake = std::make_unique<CRuntimeDefinedClass>(Name{"fake", "Fake"},
                                                       &Behavior::static_class_info());
    fake->add_metadata("version", 1);
    fake->implement_method("score",
                           [](ObjectView, const std::vector<memory::any>&) -> memory::any { return 0; });
    const auto* nonbridge = fake.get();
    register_runtime_class(std::move(fake),
                           [](const CClassInfo& c) { return std::make_unique<WrongBridge>(c); });
    rejects([&] { nonbridge->create(); });
}
void inherited_layout(const CClassInfo& parent) {
    auto cls =
        std::make_unique<CRuntimeDefinedClass>(Name{"ExpertHunter", "Expert Hunter"}, &parent);
    cls->add_metadata("version", 1);
    cls->add_runtime_property(Name{"experience", "Experience"}, integer_type<int>(0, 10, 2));
    cls->add_property_metadata("experience", "priority", 1);
    auto* builder = cls.get();
    register_runtime_class(std::move(cls),
                           [](const CClassInfo& info) { return std::make_unique<Bridge>(info); });
    const auto& derived = *builder;
    rejects([&] { builder->add_runtime_property(Name{"late", "Late"}, integer_type<int>()); });
    auto obj = derived.create();
    CHECK(derived.is_a(parent) && derived.properties().size() == 6);
    CHECK(&derived.property("aggression") == &parent.property("aggression"));
    parent.property("aggression").set(*obj, 6);
    CHECK(dynamic_cast<Behavior&>(*obj).score() == 12);
    CHECK(derived.property("experience").get<int>(*obj) == 2);
    auto direct = std::make_unique<CRuntimeDefinedClass>(Name{"DataOnly", "Data Only"},
                                                         &CObject::static_class_info());
    direct->add_metadata("version", 1);
    direct->add_runtime_property(Name{"text", "Text"}, string_type());
    direct->add_property_metadata("text", "priority", 1);
    auto* data = direct.get();
    register_runtime_class(std::move(direct), [](const CClassInfo& info) {
        return std::make_unique<CRuntimeDefinedObject>(info);
    });
    auto value = data->create();
    data->property("text").set(*value, std::string("runtime"));
    CHECK(data->property("text").get<std::string>(*value) == "runtime");
}
const Format* test_formats[] = {&format<Text>(), &format<Binary>(), &format<Wire>()};
void produce(const fs::path& dir) {
    const auto& hunter = define(true);
    const auto& grazer = define(false);
    check_defaults(hunter, grazer);
    inherited_layout(hunter);
    auto x = std::dynamic_pointer_cast<Behavior>(memory::share(hunter.create()));
    auto y = std::dynamic_pointer_cast<Behavior>(memory::share(grazer.create()));
    hunter.property("aggression").set(*x, 6);
    hunter.property("peer").set(*x, y);
    grazer.property("food").set(*y, 9);
    World world;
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
    Context c;
    c.load_graph_class = [&](std::string_view name, const Format&) {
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
            Context recovery;
            recovery.unknown_classes = UnknownClassPolicy::preserve;
            recovery.unknown_fields = UnknownFieldPolicy::preserve;
            std::istringstream missing(bytes);
            auto opaque = read_graph(missing, *test_formats[i], recovery);
            CHECK(opaque.unknown_classes().size() == 2);
            auto& fallback = dynamic_cast<World&>(opaque.root());
            CHECK(dynamic_cast<UnknownBehavior*>(fallback.objects[0].get()));
            CHECK(fallback.objects[0]->score() == -1);
            CHECK(fallback.objects[0]
                      ->generic_data()
                      ->unknown_class->missing_required_metadata.size() == 1);
            std::ostringstream preserved;
            write_graph(preserved, opaque, *test_formats[i], recovery);
            CHECK(preserved.str() == bytes);
        }
        std::istringstream data(bytes);
        auto graph = read_graph(data, *test_formats[i], c);
        auto& world = dynamic_cast<World&>(graph.root());
        CHECK(world.objects.size() == 3 && world.objects[0] == world.objects[2]);
        CHECK(world.alias.lock() == world.objects[1]);
        auto& x = dynamic_cast<Bridge&>(*world.objects[0]);
        auto& y = dynamic_cast<Bridge&>(*world.objects[1]);
        CHECK(x.score() == 12 && y.score() == 10);
        CHECK(x.class_info().property("peer").get<std::shared_ptr<Behavior>>(x) ==
              world.objects[1]);
        CHECK(y.class_info().property("food").get<int>(y) == 9);
        CHECK(!x.generic_data() && !y.generic_data() && loads == 2 &&
              graph.unknown_classes().empty());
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
