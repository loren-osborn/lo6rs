#include <lo6rs/lo6rs.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace fs = std::filesystem;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

template <class E = std::exception, class F> void rejects(F&& f, std::string_view message) {
    try {
        f();
    } catch (const E& e) {
        LO6RS_TEST_CHECK(std::string_view(e.what()).find(message) != std::string_view::npos);
        return;
    }
    throw std::runtime_error("expected failure: " + std::string(message));
}
struct CBehavior : CObject {
    int m_rank = 1;
    virtual int score() const = 0;
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CBehavior, CObject);
};
struct CUnknownBehavior : CBehavior {
    int score() const override {
        return -1;
    }
    LO6RS_DECLARE_CLASS(CUnknownBehavior, CBehavior);
};
// One compiled native bridge, deliberately not a statically registered class.
struct CBridge : CBehavior {
    static inline int sm_constructions = 0;
    const CClassInfo* m_pDescriptor;
    int m_weight = 4;
    explicit CBridge(const CClassInfo& info) : m_pDescriptor(&info) {
        ++sm_constructions;
    }
    LO6RS_DECLARE_NATIVE_CAST(CBridge, CBehavior);
    const CClassInfo& GetClassInfo() const override {
        return *m_pDescriptor;
    }
    int score() const override {
        return m_rank * m_weight;
    }
};
struct CWorld : CObject {
    std::vector<std::shared_ptr<CBehavior>> m_objects;
    std::shared_ptr<CBehavior> m_pAlias;
    std::weak_ptr<CBehavior> m_pWeak;
    LO6RS_DECLARE_CLASS(CWorld, CObject);
};
LO6RS_REGISTER_UNKNOWN(CBehavior, CUnknownBehavior)
LO6RS_BEGIN_CLASS_NAMED(CBehavior, "Behavior", "Behavior")
LO6RS_PROPERTY_NAMED(m_rank, "rank", "Rank", integer_type<int>(0, 10, 1));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CUnknownBehavior, "UnknownBehavior", "Unknown Behavior")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CWorld, "World", "World")
LO6RS_PROPERTY_NAMED(m_objects, "objects", "Objects",
                     sequence_type<std::shared_ptr<CBehavior>>(shared_object_type<CBehavior>()));
LO6RS_PROPERTY_NAMED(m_pAlias, "alias", "Alias", shared_object_type<CBehavior>());
LO6RS_PROPERTY_NAMED(m_pWeak, "weak", "Weak", weak_object_type<CBehavior>());
LO6RS_END_CLASS()

std::unique_ptr<CClassInfo> definition(const std::string& id) {
    auto cls_ptr =
        std::make_unique<CClassInfo>(CName{id, "Behavior " + id}, &CBehavior::GetStaticClassInfo());
    cls_ptr->addProperty(CName{"weight", "Weight"}, &CBridge::m_weight, integer_type<int>(1, 9, 4));
    return cls_ptr;
}
const CClassInfo& define(const std::string& id) {
    return register_runtime_class(
        definition(id), [](const CClassInfo& cls) { return std::make_unique<CBridge>(cls); });
}
bool registered(std::string_view id) {
    for (auto* cls_ptr : class_registry())
        if (cls_ptr->name().m_programmatic == id)
            return true;
    return false;
}
std::string bytes(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    LO6RS_TEST_CHECK(in);
    return {std::istreambuf_iterator<char>(in), {}};
}
CObjectGraph load(const std::string& data, const CFormat& f, const CContext& c = {}) {
    std::istringstream in(data, std::ios::binary);
    return read_graph(in, f, c);
}
struct CCase {
    const CFormat& m_format;
    ObjectIdentityEncoding m_identity;
    std::string m_id;
};
std::vector<CCase> cases() {
    return {{format<CText>(), ObjectIdentityEncoding::SEQUENTIAL, "futureText"},
            {format<CBinary>(), ObjectIdentityEncoding::SEQUENTIAL, "futureBinary"},
            {format<CWire>(), ObjectIdentityEncoding::SEQUENTIAL, "futureWire"},
            {format<CText>(), ObjectIdentityEncoding::ADDRESS32, "futureText32"},
            {format<CBinary>(), ObjectIdentityEncoding::ADDRESS32, "futureBinary32"},
            {format<CWire>(), ObjectIdentityEncoding::ADDRESS32, "futureWire32"}};
}
void produce(const fs::path& dir) {
    for (auto& test : cases()) {
        auto& cls = define(test.m_id);
        auto a_ptr = std::dynamic_pointer_cast<CBehavior>(memory::share(cls.create()));
        auto b_ptr = std::dynamic_pointer_cast<CBehavior>(memory::share(cls.create()));
        LO6RS_TEST_CHECK(a_ptr && b_ptr);
        a_ptr->m_rank = 3;
        b_ptr->m_rank = 6;
        dynamic_cast<CBridge&>(*a_ptr).m_weight = 7;
        dynamic_cast<CBridge&>(*b_ptr).m_weight = 2;
        CWorld world;
        world.m_objects = {a_ptr, b_ptr, a_ptr};
        world.m_pAlias = a_ptr;
        world.m_pWeak = b_ptr;
        CContext c;
        c.identityEncoding() = test.m_identity;
        std::ofstream out(dir / test.m_id, std::ios::binary);
        write_graph(out, world, test.m_format, c);
        LO6RS_TEST_CHECK(out);
    }
}
// Independent hand-authored Text fixture, not generated by the writer.
void literal_fixture() {
    const auto& f = format<CLegacyText>();
    const std::string data = R"({
  "Classes" = [1;"Behavior futureLiteral";];
  "Objects" = [1;{"Rank" = 2;"Weight" = 5;};];
})";
    LO6RS_TEST_CHECK(!registered("futureLiteral"));
    CContext c;
    c.policy().m_unknownRootBase = CClassReference(&CBehavior::GetStaticClassInfo);
    int requests = 0;
    c.policy().m_loadGraphClass = [&](std::string_view name, const CFormat& codec) {
        LO6RS_TEST_CHECK(name == "Behavior futureLiteral" && &codec == &f);
        ++requests;
        throw std::runtime_error("definition load failed");
    };
    auto malformed = data;
    malformed.replace(malformed.find("[1;{"), 3, "[2;");
    rejects<CError>([&] { load(malformed, f, c); }, "body count mismatch");
    LO6RS_TEST_CHECK(requests == 0 && !registered("futureLiteral"));
    rejects<std::runtime_error>([&] { load(data, f, c); }, "definition load failed");
    LO6RS_TEST_CHECK(requests == 1 && !registered("futureLiteral"));
    c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    // A definition-loader exception is not silently turned into a placeholder.
    rejects<std::runtime_error>([&] { load(data, f, c); }, "definition load failed");
    LO6RS_TEST_CHECK(requests == 2 && !registered("futureLiteral"));
    c.policy().m_loadGraphClass = [&](std::string_view name, const CFormat&) {
        LO6RS_TEST_CHECK(name == "Behavior futureLiteral");
        ++requests;
        define("futureLiteral");
    };
    auto graph = load(data, f, c);
    LO6RS_TEST_CHECK(requests == 3 && dynamic_cast<CBehavior&>(graph.root()).score() == 10);
    LO6RS_TEST_CHECK(!graph.root().genericData());
    auto invalid = data;
    invalid.replace(invalid.find("= 5"), 3, "= 0");
    rejects<std::out_of_range>([&] { load(invalid, f, c); }, "integer outside semantic range");
    LO6RS_TEST_CHECK(requests == 3 && registered("futureLiteral"));
}

// A resolver can register related definitions while satisfying a later name.
// A second lookup must pick up the previously unresolved class as well.
void related_definitions() {
    const std::string data = R"({
  "Classes" = [3;"World";"Behavior futureParent";"Future Derived";];
  "Objects" = [3;
    {"Objects" = [2;"2";"3";];"Alias" = "2";"Weak" = "3";};
    {"Rank" = 2;"Weight" = 3;};
    {"Rank" = 4;"Weight" = 5;};];
})";
    LO6RS_TEST_CHECK(!registered("futureParent") && !registered("futureDerived"));
    std::vector<std::string> requests;
    CContext c;
    c.policy().m_loadGraphClass = [&](std::string_view name, const CFormat&) {
        requests.emplace_back(name);
        if (name == "Future Derived") {
            const auto* parent_ptr = &define("futureParent");
            auto info_ptr =
                std::make_unique<CClassInfo>(CName{"futureDerived", "Future Derived"}, parent_ptr);
            register_runtime_class(std::move(info_ptr), [](const CClassInfo& cls) {
                return std::make_unique<CBridge>(cls);
            });
        }
    };
    auto graph = load(data, format<CLegacyText>(), c);
    LO6RS_TEST_CHECK(requests ==
                     std::vector<std::string>({"Behavior futureParent", "Future Derived"}));
    auto& world = dynamic_cast<CWorld&>(graph.root());
    LO6RS_TEST_CHECK(world.m_objects.size() == 2 && world.m_pAlias == world.m_objects[0]);
    LO6RS_TEST_CHECK(world.m_pWeak.lock() == world.m_objects[1]);
    LO6RS_TEST_CHECK(world.m_objects[0]->score() == 6 && world.m_objects[1]->score() == 20);
    LO6RS_TEST_CHECK(world.m_objects[1]->GetClassInfo().parent() ==
                     &world.m_objects[0]->GetClassInfo());
}

void consume(const fs::path& dir) {
    auto& list = class_list();
    const auto native = list.findId("Behavior");
    for (auto& test : cases()) {
        LO6RS_TEST_CHECK(!registered(test.m_id));
        rejects<std::out_of_range>([&] { list.findId(test.m_id); }, "unknown class name");
        auto data = bytes(dir / test.m_id);
        CContext c;
        c.identityEncoding() = test.m_identity;
        rejects<CError>([&] { load(data, test.m_format, c); }, "unknown graph class");
        LO6RS_TEST_CHECK(!registered(test.m_id));
        int requests = 0;
        c.policy().m_loadGraphClass = [&](std::string_view name, const CFormat& f) {
            ++requests;
            LO6RS_TEST_CHECK(&f == &test.m_format);
            LO6RS_TEST_CHECK(name == (f.m_bHumanReadable ? "Behavior " + test.m_id : test.m_id));
            LO6RS_TEST_CHECK(!registered(test.m_id));
            // A resolver may decline a name. No factory is run and existing fallback applies.
        };
        rejects<CError>([&] { load(data, test.m_format, c); }, "unknown graph class");
        LO6RS_TEST_CHECK(requests == 1 && !registered(test.m_id));
        requests = 0;
        c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        if (test.m_format.m_bHumanReadable) {
            auto opaque = load(data, test.m_format, c);
            auto& world = dynamic_cast<CWorld&>(opaque.root());
            LO6RS_TEST_CHECK(requests == 1 && world.m_pAlias->score() == -1);
            LO6RS_TEST_CHECK(world.m_pAlias == world.m_objects[0] &&
                             world.m_objects[0] == world.m_objects[2]);
            LO6RS_TEST_CHECK(world.m_pAlias->genericProperties().size() == 1);
            LO6RS_TEST_CHECK(!registered(test.m_id));
        } else {
            rejects<CError>([&] { load(data, test.m_format, c); }, "unknown graph class");
            LO6RS_TEST_CHECK(requests == 1 && !registered(test.m_id));
        }
        c.policy().m_unknownClasses = UnknownClassPolicy::REJECT;
        requests = 0;
        c.policy().m_loadGraphClass = [&](std::string_view, const CFormat&) {
            ++requests;
            define(test.m_id);
        };
        auto before = CBridge::sm_constructions;
        // Resolution does not bypass authorization. Registration is durable, even on failure.
        if (test.m_identity == ObjectIdentityEncoding::ADDRESS32) {
            c.policy().m_allowGraphClass = [&](const CClassInfo& cls) {
                return std::string_view(cls.name().m_programmatic) != test.m_id;
            };
            rejects<CError>([&] { load(data, test.m_format, c); }, "rejected graph class");
            LO6RS_TEST_CHECK(requests == 1 && registered(test.m_id) &&
                             CBridge::sm_constructions == before);
            c.policy().m_allowGraphClass = {};
        }
        auto graph = load(data, test.m_format, c);
        LO6RS_TEST_CHECK(registered(test.m_id));
        auto index = list.findId(test.m_id);
        LO6RS_TEST_CHECK(index > native && list.findId("Behavior") == native);
        LO6RS_TEST_CHECK(list.findId("Behavior " + test.m_id, true) == index &&
                         list.resident(index));
        auto& world = dynamic_cast<CWorld&>(graph.root());
        LO6RS_TEST_CHECK(requests == 1 && CBridge::sm_constructions == before + 2);
        LO6RS_TEST_CHECK(world.m_objects.size() == 3 && world.m_pAlias == world.m_objects[0]);
        LO6RS_TEST_CHECK(world.m_objects[0] == world.m_objects[2] &&
                         world.m_objects[0] != world.m_objects[1]);
        LO6RS_TEST_CHECK(world.m_pWeak.lock() == world.m_objects[1]);
        LO6RS_TEST_CHECK(world.m_pAlias->score() == 21 && world.m_objects[1]->score() == 12);
        LO6RS_TEST_CHECK(&world.m_pAlias->GetClassInfo() == &list.get(index));
        LO6RS_TEST_CHECK(world.m_pAlias->GetClassInfo().isA(CBehavior::GetStaticClassInfo()));
        LO6RS_TEST_CHECK(!world.m_pAlias->genericData());
        std::ostringstream round;
        write_graph(round, graph, test.m_format, c);
        LO6RS_TEST_CHECK(round.str() == data && requests == 1);
        editor::CSession edit;
        edit.select(*world.m_pAlias);
        edit.edit("weight", 8);
        LO6RS_TEST_CHECK(world.m_pAlias->score() == 24 && edit.undo() &&
                         world.m_pAlias->score() == 21);
        rejects([&] { edit.edit("weight", 10); }, "");
        LO6RS_TEST_CHECK(world.m_pAlias->score() == 21);
        auto& bridge = dynamic_cast<CBridge&>(*world.m_pAlias);
        CBridge copied(bridge);
        LO6RS_TEST_CHECK(&copied.GetClassInfo() == &bridge.GetClassInfo() && copied.score() == 21);
        auto new_object_ptr = world.m_pAlias->GetClassInfo().create();
        LO6RS_TEST_CHECK(dynamic_cast<CBehavior&>(*new_object_ptr).score() == 4);
        LO6RS_TEST_CHECK(requests == 1);
    }
    literal_fixture();
    related_definitions();
    auto size = class_registry().size();
    rejects<std::invalid_argument>([] { define("futureText"); }, "duplicate class name");
    rejects<std::invalid_argument>([] { register_runtime_class(definition("noFactory"), {}); },
                                   "factory");
    auto unregistered_ptr = definition("parent");
    auto child_ptr =
        std::make_unique<CClassInfo>(CName{"orphan", "Orphan"}, unregistered_ptr.get());
    rejects<std::invalid_argument>(
        [&] {
            register_runtime_class(std::move(child_ptr), [](const CClassInfo& c) {
                return std::make_unique<CBridge>(c);
            });
        },
        "registered parent");
    auto duplicate_ptr = std::make_unique<CClassInfo>(CName{"different", "Behavior futureText"},
                                                      &CBehavior::GetStaticClassInfo());
    rejects<std::invalid_argument>(
        [&] {
            register_runtime_class(std::move(duplicate_ptr), [](const CClassInfo& c) {
                return std::make_unique<CBridge>(c);
            });
        },
        "duplicate class name");
    LO6RS_TEST_CHECK(class_registry().size() == size);
    // A failed publication must destroy its exact staged descriptor and leave
    // successful definitions alive. The factory capture observes that lifetime.
    auto captured_owner = std::make_shared<int>(42);
    std::weak_ptr<int> captured_weak = captured_owner;
    auto rejected_definition = definition("futureText");
    rejects<std::invalid_argument>(
        [&] {
            register_runtime_class(std::move(rejected_definition),
                                   [owner_ptr = std::move(captured_owner)](const CClassInfo& cls) {
                                       (void)owner_ptr;
                                       return std::make_unique<CBridge>(cls);
                                   });
        },
        "duplicate class name");
    LO6RS_TEST_CHECK(captured_weak.expired() && class_registry().size() == size);
    auto parent_index = list.findId("futureText");
    const auto* parent_ptr = &list.get(parent_index);
    auto child_definition_ptr =
        std::make_unique<CClassInfo>(CName{"futureChild", "Future Child"}, parent_ptr);
    const auto* child_info_ptr =
        &register_runtime_class(std::move(child_definition_ptr),
                                [](const CClassInfo& c) { return std::make_unique<CBridge>(c); });
    LO6RS_TEST_CHECK(child_info_ptr->isA(*parent_ptr) && child_info_ptr->properties().size() == 2);
    LO6RS_TEST_CHECK(list.findId("futureChild") > parent_index &&
                     &list.get(parent_index) == parent_ptr);
    auto child_object_ptr = child_info_ptr->create();
    LO6RS_TEST_CHECK(dynamic_cast<CBehavior&>(*child_object_ptr).score() == 4);
    auto* invalid_ptr = &register_runtime_class(definition("wrongFactory"), [](const CClassInfo&) {
        return std::make_unique<CUnknownBehavior>();
    });
    rejects<std::logic_error>([&] { invalid_ptr->create(); }, "incompatible object");
    auto* null_ptr =
        &register_runtime_class(definition("nullFactory"),
                                [](const CClassInfo&) -> std::unique_ptr<CObject> { return {}; });
    rejects<std::logic_error>([&] { null_ptr->create(); }, "incompatible object");
}
int main(int argc, char** argv_ptr) try {
    LO6RS_TEST_CHECK(argc == 3);
    if (std::string_view(argv_ptr[1]) == "produce")
        produce(argv_ptr[2]);
    else if (std::string_view(argv_ptr[1]) == "consume")
        consume(argv_ptr[2]);
    else
        throw std::invalid_argument("expected produce or consume");
    std::cout << "runtime class " << argv_ptr[1] << " PASS\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
