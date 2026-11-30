#ifdef LO6RS_TEST_NODE
#include <lo6rs/node.hpp>
#else
#include <lo6rs/duktape.hpp>
#endif
#include <lo6rs/tree.hpp>
#include <lo6rs/bitfield.hpp>
#include <lo6rs/runtime_class.hpp>
#include <lo6rs/script_class_declarations.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::scripting;
#ifdef LO6RS_TEST_NODE
// All engines run the same tests in independent realms. The Node runner
// supplies a fresh context/evaluator pair for each adapter instance.
static thread_local napi_env test_env;
static thread_local napi_value realm_factory;
static void node_check(napi_status status) {
    if (status != napi_ok)
        throw std::runtime_error("Node conformance harness operation failed");
}
class TestEngine : public NodeEngine {
    struct Realm {
        napi_value global, evaluator;
    };
    static Realm fresh() {
        napi_value global{}, pair{};
        node_check(napi_get_global(test_env, &global));
        node_check(napi_call_function(test_env, global, realm_factory, 0, nullptr, &pair));
        Realm r{};
        node_check(napi_get_element(test_env, pair, 0, &r.global));
        node_check(napi_get_element(test_env, pair, 1, &r.evaluator));
        return r;
    }
    explicit TestEngine(Realm r) : NodeEngine(test_env, r.global, r.evaluator) {}
    TestEngine(Realm r, Session& s) : NodeEngine(test_env, r.global, r.evaluator, s) {}

public:
    TestEngine() : TestEngine(fresh()) {}
    explicit TestEngine(Session& s) : TestEngine(fresh(), s) {}
};
#else
using TestEngine = DuktapeEngine;
#endif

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
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct Actor : CObject {
    int health = 75;
    std::uint8_t status = 1;
    Actor* target = nullptr;
    std::string name = "Guard";
    std::vector<std::optional<int>> values{1, 2};
    std::vector<Actor*> targets;
    int damage(int n) {
        return health -= n;
    }
    int heal(int n) {
        return health += n;
    }
    Actor* get_target() const {
        return target;
    }
    LO6RS_DECLARE_CLASS(Actor, CObject);
};
struct Hero : Actor {
    LO6RS_DECLARE_CLASS(Hero, Actor);
};
struct Other : CObject {
    LO6RS_DECLARE_CLASS(Other, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Actor, UnknownActor, "Unknown Actor")
LO6RS_BEGIN_CLASS(Actor, "Actor")
LO6RS_PROPERTY(health, "Health", integer_type<int>(0, 100));
LO6RS_PROPERTY(target, "Target", object_pointer_type<Actor>());
LO6RS_PROPERTY(status, "Status",
               bitfield_type<std::uint8_t>({{{"enabled", "Enabled"}, 0, 1, boolean_type(true)},
                                            {{"bias", "Bias"}, 1, 3, integer_type<int>(-4, 3)}}));
LO6RS_PROPERTY(name, "Name", string_type());
LO6RS_PROPERTY(values, "Values",
               sequence_type<std::optional<int>>(optional_type<int>(integer_type<int>(0, 10))));
LO6RS_PROPERTY(targets, "Targets", sequence_type<Actor*>(object_pointer_type<Actor>()));
LO6RS_METHOD(damage, "Damage", integer_type<int>(), integer_type<int>(0, 100));
LO6RS_METHOD(get_target, "Get Target", object_pointer_type<Actor>());
LO6RS_METHOD(heal, "Heal", integer_type<int>(),
             parameter("amount", integer_type<int>(1, 10, 2), 3));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Hero, "Hero")
LO6RS_END_CLASS() LO6RS_BEGIN_CLASS(Other, "Other") LO6RS_END_CLASS() struct Point {
    int x{}, y{};
};
namespace lo6rs::serialization {
template <class F> struct Codec<Point, F> {
    static void write(std::ostream& out, const Point& p, const Context& c) {
        Codec<std::array<int, 2>, F>::write(out, {p.x, p.y}, c);
    }
    static Point read(std::istream& in, const Context& c) {
        auto p = Codec<std::array<int, 2>, F>::read(in, c);
        return {p[0], p[1]};
    }
};
} // namespace lo6rs::serialization
struct Marker : CObject {
    Point point{3, 4};
    LO6RS_DECLARE_CLASS(Marker, CObject);
};
LO6RS_BEGIN_CLASS(Marker, "Marker") LO6RS_PROPERTY(point, "Point", value_type<Point>());
LO6RS_END_CLASS()
// A host-supplied native trampoline exercises genuine virtual dispatch without
// claiming that an engine can synthesize arbitrary C++ vtables at runtime.
struct NativeDecision : CObject {
    virtual int decide(int energy) const = 0;
    LO6RS_DECLARE_CLASS(NativeDecision, CObject);
};
LO6RS_BEGIN_CLASS(NativeDecision, "Native decision")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X)                                                            \
    X(                                                                                             \
        required, int, decide, "decide", ([[maybe_unused]] int energy), const, (energy), "Decide", \
        { throw std::logic_error("unknown decision"); }, integer_type<int>(0, 10),                 \
        parameter("energy", integer_type<int>(0, 100)))
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
struct ScriptDecision final : NativeDecision {
    Session& session;
    TestEngine& engine;
    ScriptDecision(Session& s, TestEngine& e) : session(s), engine(e) {}
    int decide(int energy) const override {
        return std::any_cast<int>(session.invoke_callable(
            [&](const Array& args) { return engine.call_global("decision", args); },
            *integer_type<int>(0, 10), {{integer_type<int>(0, 100), Passing::value, "energy", {}}},
            {energy}));
    }
    LO6RS_DECLARE_CLASS(ScriptDecision, NativeDecision);
};
LO6RS_BEGIN_CLASS(ScriptDecision, "Script decision")
LO6RS_END_CLASS() struct RuntimeDecision : CRuntimeDefined<NativeDecision> {
    using CRuntimeDefined<NativeDecision>::CRuntimeDefined;
    int decide(int energy) const override {
        return std::any_cast<int>(dispatch_runtime_method(ObjectView(*this), "decide", {energy}));
    }
};
struct RuntimeScriptHost {
    Session session;
    TestEngine engine{session};
};
static std::unique_ptr<CObject>
define_script_decision(const std::shared_ptr<RuntimeScriptHost>& host, const char* class_name,
                       std::string function_name, int threshold) {
    auto definition = std::make_unique<CRuntimeDefinedClass>(Name{class_name, class_name},
                                                             &NativeDecision::static_class_info());
    definition->add_runtime_property(Name{"threshold", "Threshold"},
                                     integer_type<int>(0, 100, threshold));
    definition->implement_method(
        "decide",
        [weak = std::weak_ptr(host), function = std::move(function_name)](
            ObjectView receiver, const std::vector<std::any>& args) -> std::any {
            auto active = weak.lock();
            if (!active)
                throw std::runtime_error("runtime script host expired");
            const auto& signature = receiver.read().class_info().method("decide");
            auto token = active->session.bind(receiver.read());
            return active->session.invoke_callable(
                [&](const Array& values) {
                    Array with_receiver{token};
                    with_receiver.insert(with_receiver.end(), values.begin(), values.end());
                    return active->engine.call_global(function, with_receiver);
                },
                signature.return_type(), signature.parameters(), args);
        });
    const auto* descriptor = definition.get();
    register_runtime_class(std::move(definition), [](const CClassInfo& info) {
        return std::make_unique<RuntimeDecision>(info);
    });
    return descriptor->create();
}
static void runtime_script_dispatch() {
    auto host = std::make_shared<RuntimeScriptHost>();
    host->engine.evaluate("function hunt(self,energy){return energy<self.threshold?1:2;} "
                          "function graze(self,energy){return energy<self.threshold?3:4;}");
    auto hunter = define_script_decision(host, "ScriptHunter", "hunt", 10);
    auto grazer = define_script_decision(host, "ScriptGrazer", "graze", 20);
    auto& a = dynamic_cast<const NativeDecision&>(*hunter);
    auto& b = dynamic_cast<const NativeDecision&>(*grazer);
    CHECK(typeid(a) == typeid(b));
    CHECK(a.decide(15) == 2 && b.decide(15) == 3);
    hunter->class_info().property("threshold").set(*hunter, 30);
    CHECK(a.decide(15) == 1);
    CHECK(std::any_cast<int>(a.class_info().method("decide").invoke(a, {15})) == 1);
    THROWS(a.decide(101));
    host->engine.evaluate("hunt=function(self,energy){self.threshold=0;return 1;}; void 0;");
    THROWS(a.decide(15));
    CHECK(hunter->class_info().property("threshold").get<int>(*hunter) == 30);
    host->engine.evaluate("hunt=function(){return 999;}; void 0;");
    THROWS(a.decide(15));
    CHECK(b.decide(15) == 3);
    host->engine.evaluate("hunt=function(){throw new Error('decision failed');}; void 0;");
    THROWS(a.decide(15));
    CHECK(b.decide(15) == 3);
    host.reset();
    THROWS(a.decide(15));
    THROWS(b.decide(15));
}
static void retained_callable_lifetime() {
    Session::Callable retained;
    {
        TestEngine engine;
        engine.evaluate(
            "var persistent = (function(){var n=0; return function(x){return n+=x;};})(); void 0;");
        retained = engine.retain_global_callable("persistent");
        CHECK(std::get<double>(retained({2.0})) == 2);
        auto copy = retained;
        engine.evaluate("persistent=function(){return -1;}; void 0;");
        CHECK(std::get<double>(engine.call_global("persistent", {})) == -1);
        CHECK(std::get<double>(copy({3.0})) == 5);
        CHECK(std::get<double>(retained({4.0})) == 9);
        THROWS(engine.retain_global_callable("missing"));
        THROWS(engine.retain_global_callable(""));
        engine.evaluate("var throwing=function(){throw new Error('retained error');}; void 0;");
        auto throwing = engine.retain_global_callable("throwing");
        THROWS(throwing({}));
        CHECK(std::get<double>(retained({1.0})) == 10);
        // Inspect the adapter's root table through the shared test protocol.
        // The ordinary user-facing API never needs these private helpers.
        engine.evaluate("var rootProbe=function(){return 11;}; void 0;");
        {
            auto root = engine.retain_global_callable("rootProbe");
            CHECK(std::get<double>(root({})) == 11);
            CHECK(std::get<double>(engine.evaluate("__lo6rs_call_retained(4,['array',[]])[1]")) ==
                  11);
        }
        // IDs 1, 2 (failed capture of missing), 3 (throwing), 4 (probe).
        THROWS(engine.evaluate("__lo6rs_call_retained(4,['array',[]])[1]"));

#ifndef LO6RS_TEST_NODE
        // Verify actual heap-root removal after the last native handle is released.
        engine.evaluate("var finalized=0; var collectible=function(){return 7;}; "
                        "Duktape.fin(collectible,function(){finalized++;}); void 0;");
        {
            auto root = engine.retain_global_callable("collectible");
            engine.evaluate("collectible=null; Duktape.gc(); void 0;");
            CHECK(std::get<double>(engine.evaluate("finalized")) == 0);
            CHECK(std::get<double>(root({})) == 7);
        }
        CHECK(std::get<double>(engine.evaluate("Duktape.gc(); Duktape.gc(); finalized")) == 1);
#endif
    }
    THROWS(retained({1.0}));
}
// A complete class declaration originating in JavaScript. The host exposes
// only the engine-neutral declaration API and selected native capabilities.
static void script_class_declarations() {
    auto session = std::make_shared<Session>();
    auto engine = std::make_shared<TestEngine>(*session);
    auto declarations = std::make_shared<ClassDeclarations>(
        session, [weak = std::weak_ptr(engine)](std::string_view name) -> Session::Callable {
            auto active = weak.lock();
            if (!active)
                throw std::invalid_argument("unavailable script engine");
            return active->retain_global_callable(name);
        });
    declarations->allow_base(NativeDecision::static_class_info());
    declarations->allow_type<int>("threshold", [](Session& s, const std::optional<Value>& initial) {
        auto type = integer_type<int>(0, 100);
        return initial
                   ? integer_type<int>(0, 100, std::any_cast<int>(s.decode_value(*type, *initial)))
                   : type;
    });
    declarations->allow_type<bool>("boolean", [](Session& s, const std::optional<Value>& initial) {
        return initial
                   ? boolean_type(std::any_cast<bool>(s.decode_value(*boolean_type(), *initial)))
                   : boolean_type();
    });
    engine->bind_host_callable("defineClass", [declarations](const Array& args) -> Value {
        if (args.size() != 1)
            throw std::invalid_argument("expected one declaration");
        return std::string(declarations->define(std::get<Array>(args.front())).name().programmatic);
    });
    CHECK(std::get<std::string>(engine->evaluate(R"JS(
        function chooseHunt(self, energy) { return self.enabled && energy < self.threshold ? 1 : 2; }
        function chooseGraze(self, energy) { return energy < self.caution ? 3 : 4; }
        lo6rsHost.call('defineClass', ['DeclaredHunter', 'Declared hunter', 'NativeDecision',
            [['threshold', 'Threshold', 'threshold', [10], []],
             ['enabled', 'Enabled', 'boolean', [true], []]], [], [['decide', 'chooseHunt']]]);
        lo6rsHost.call('defineClass', ['DeclaredGrazer', 'Declared grazer', 'NativeDecision',
            [['caution', 'Caution', 'threshold', [20], []]], [], [['decide', 'chooseGraze']]]);
    )JS")) == "DeclaredGrazer");
    const CClassInfo* hunter = nullptr;
    const CClassInfo* grazer = nullptr;
    for (auto cls : class_registry()) {
        if (cls->name().programmatic == "DeclaredHunter")
            hunter = cls;
        if (cls->name().programmatic == "DeclaredGrazer")
            grazer = cls;
    }
    CHECK(hunter && grazer);
    auto a = hunter->create(), b = grazer->create();
    const auto& native_a = *a;
    const auto& native_b = *b;
    CHECK(typeid(native_a) == typeid(native_b));
    CHECK(dynamic_cast<NativeDecision&>(*a).decide(15) == 2);
    CHECK(dynamic_cast<NativeDecision&>(*b).decide(15) == 3);
    hunter->property("threshold").set(*a, 30);
    CHECK(dynamic_cast<NativeDecision&>(*a).decide(15) == 1);
    engine->evaluate("chooseHunt=function(){return 9;}; chooseGraze=null; void 0;");
    CHECK(dynamic_cast<NativeDecision&>(*a).decide(15) == 1);
    CHECK(dynamic_cast<NativeDecision&>(*b).decide(15) == 3);
    for (auto f : serialization::formats()) {
        std::stringstream stream;
        serialization::write_tree(stream, *a, *f);
        auto restored = serialization::read_tree_strict(stream, *f);
        CHECK(&restored->class_info() == hunter);
        CHECK(dynamic_cast<NativeDecision&>(*restored).decide(15) == 1);
        CHECK(hunter->property("threshold").get<int>(*restored) == 30);
    }
    auto count = class_registry().size();
    THROWS(engine->evaluate("lo6rsHost.call('defineClass', ['BadScript','Bad "
                            "script','NativeDecision',[],[],[['decide','missing']]])"));
    THROWS(engine->evaluate(
        "lo6rsHost.call('defineClass', ['BadScript','Bad script','NativeDecision',[],[],[]])"));
    THROWS(engine->evaluate("lo6rsHost.call('unexposed')"));
    THROWS(engine->evaluate("lo6rsHost.call('defineClass', [])"));
    THROWS(engine->bind_host_callable("defineClass", [](const Array&) -> Value { return {}; }));
    THROWS(engine->bind("lo6rsHost", *a));
    CHECK(class_registry().size() == count);
    engine.reset();
    THROWS(dynamic_cast<NativeDecision&>(*a).decide(15));
}
// A host callable is a registered instance, not a fresh copy per invocation.
static void host_callable_state() {
    TestEngine js;
    js.bind_host_callable("counter", [count = 0](const Array& args) mutable -> Value {
        if (!args.empty())
            throw std::invalid_argument("counter takes no arguments");
        return static_cast<double>(++count);
    });
    CHECK(std::get<double>(js.evaluate("lo6rsHost.call('counter')")) == 1);
    THROWS(js.evaluate("lo6rsHost.call('counter', 1)"));
    CHECK(std::get<double>(js.evaluate("lo6rsHost.call('counter')")) == 2);
    THROWS(js.bind_host_callable("counter", [](const Array&) -> Value { return {}; }));
    CHECK(std::get<double>(js.evaluate("lo6rsHost.call('counter')")) == 3);
    THROWS(js.bind_host_callable("empty", {}));
    THROWS(js.bind_host_callable("__lo6rs_private", [](const Array&) -> Value { return {}; }));
    THROWS(js.evaluate("lo6rsHost.call('missing')"));
    js.bind_host_callable("echo", [](const Array& args) -> Value { return args; });
    CHECK(std::get<bool>(js.evaluate("var r=lo6rsHost.call('echo',null,true,3,'x',[4]); "
                                     "r.length===5 && r[0]===null && r[1]===true && "
                                     "r[2]===3 && r[3]==='x' && r[4][0]===4")));
}

static int run_conformance() {
    try {
        host_callable_state();
        retained_callable_lifetime();
        // Test ordinary and explicit typed access to a genuinely promoted
        // field, including read-only views and native method-name collisions.
        Marker source;
        std::ostringstream encoded;
        serialization::write_tree(encoded, source, serialization::format<serialization::Text>());
        auto text = encoded.str();
        auto close = text.rfind('}');
        text.insert(close, "\"Future rating\" = 12;\n");
        serialization::Context recovery;
        recovery.unknown_fields = serialization::UnknownFieldPolicy::preserve;
        recovery.promote_unknown_properties = true;
        recovery.unknown_property_candidates = [](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{integer_type<int>()};
        };
        std::istringstream recovered_input(text);
        auto recovered = serialization::read_tree(
            recovered_input, serialization::format<serialization::Text>(), recovery);
        TestEngine recovery_js;
        recovery_js.bind("recovered", *recovered);
        recovery_js.bind("observer", std::as_const(*recovered));
        CHECK(std::get<double>(recovery_js.evaluate("recovered['Future rating']")) == 12);
        CHECK(
            std::get<double>(recovery_js.evaluate(
                "recovered['Future rating']=17; lo6rsProperties.get(observer,'Future rating')")) ==
            17);
        THROWS(recovery_js.evaluate("observer['Future rating']=19"));
        CHECK(std::get<std::string>(
                  recovery_js.evaluate("lo6rsGeneric.get(recovered,'Future rating')")) == "17");
        THROWS(recovery_js.evaluate("lo6rsProperties.set(observer,'Future rating',19)"));
        THROWS(recovery_js.bind("lo6rsProperties", *recovered));
        // The method name is legal as an unknown serialized field, but must
        // not prevent the native method from being called in JavaScript.
        Actor actor_source;
        std::ostringstream actor_encoded;
        serialization::write_tree(actor_encoded, actor_source,
                                  serialization::format<serialization::Text>());
        auto actor_text = actor_encoded.str();
        actor_text.insert(actor_text.rfind('}'), "\"damage\" = 12;\n");
        std::istringstream actor_input(actor_text);
        auto actor_recovered = serialization::read_tree(
            actor_input, serialization::format<serialization::Text>(), recovery);
        recovery_js.bind("futureActor", *actor_recovered);
        CHECK(std::get<double>(recovery_js.evaluate("futureActor.damage(5)")) == 70);
        CHECK(std::get<double>(recovery_js.evaluate("lo6rsProperties.get(futureActor,'damage')")) ==
              12);
        CHECK(std::get<double>(recovery_js.evaluate("lo6rsProperties.set(futureActor,'damage',13); "
                                                    "lo6rsProperties.get(futureActor,'damage')")) ==
              13);
        CHECK(std::get<double>(recovery_js.evaluate("futureActor.damage(1)")) == 69);
        recovery_js.evaluate("lo6rsGeneric.set(futureActor,'damage','opaque')");
        THROWS(recovery_js.evaluate("lo6rsProperties.get(futureActor,'damage')"));
        TestEngine js;
        Actor a;
        Hero b;
        Other o;
        js.bind("actor", a);
        js.bind("hero", b);
        js.bind("other", o);
        CHECK(std::get<double>(js.evaluate("actor.health")) == 75);
        CHECK(std::get<double>(js.evaluate("actor.health=90; actor.damage(7)")) == 83);
        CHECK(a.health == 83);
        CHECK(std::get<bool>(js.evaluate("actor.target=hero; actor.get_target()===hero")));
        CHECK(a.target == &b);
        CHECK(std::get<std::string>(js.evaluate("actor.name='Captain'; actor.name")) == "Captain");
        CHECK(a.name == "Captain");
        THROWS(js.evaluate("actor.health=200"));
        THROWS(js.evaluate("actor.damage(0.5)"));
        THROWS(js.evaluate("actor.target=other"));
        THROWS(js.evaluate("actor.damage()"));
        CHECK(a.health == 83);
        CHECK(a.target == &b);
        CHECK(std::get<bool>(js.evaluate("actor.values=[3,null,7]; actor.values[0]===3 && "
                                         "actor.values[1]===null && actor.values[2]===7")));
        CHECK(a.values[1] == std::nullopt);
        CHECK(
            std::get<bool>(js.evaluate("actor.targets=[hero,actor,null]; actor.targets[0]===hero "
                                       "&& actor.targets[1]===actor && actor.targets[2]===null")));
        CHECK(a.targets[0] == &b);
        THROWS(js.evaluate("actor.values=[11]"));
        THROWS(js.evaluate("actor.targets=[other]"));
        THROWS(js.evaluate("var cycle=[]; cycle.push(cycle); actor.values=cycle"));
        CHECK(a.values.size() == 3 && a.targets.size() == 3);
        auto dying = std::make_unique<Actor>();
        js.bind("dying", *dying);
        dying.reset();
        THROWS(js.evaluate("dying.health"));
        CHECK(std::get<double>(js.evaluate("actor.health")) == 83);
        CHECK(std::get<bool>(js.evaluate("actor.status[0]===true && actor.status[1]===0")));
        CHECK(std::get<double>(js.evaluate("lo6rsBitfield.set(actor,'status','bias',-4); "
                                           "lo6rsBitfield.get(actor,'status','bias')")) == -4);
        CHECK(a.status == 9);
        THROWS(js.evaluate("lo6rsBitfield.set(actor,'status','bias',4)"));
        CHECK(a.status == 9);
        CHECK(std::get<bool>(js.evaluate(
            "actor.status=[false,3]; lo6rsBitfield.get(actor,'status','enabled')===false")));
        CHECK(a.status == 6);
        CHECK(std::get<double>(js.evaluate("actor.heal()")) == 86);
        THROWS(js.evaluate("actor.heal(11)"));
        js.bind("readonlyActor", std::as_const(a));
        THROWS(js.evaluate("lo6rsBitfield.set(readonlyActor,'status','bias',1)"));
        THROWS(js.bind("lo6rsBitfield", a));
        Session session;
        session.register_value_conversion<Point>(
            [](const Point& p) -> Value { return Array{double(p.x), double(p.y)}; },
            [](const Value& v) {
                auto& a = std::get<Array>(v);
                if (a.size() != 2)
                    throw std::invalid_argument("point shape");
                auto integer = [](const Value& v) {
                    auto n = std::get<double>(v);
                    if (!std::isfinite(n) || std::trunc(n) != n || n < 0 || n > 100)
                        throw std::invalid_argument("point coordinate");
                    return static_cast<int>(n);
                };
                return Point{integer(a[0]), integer(a[1])};
            });
        TestEngine custom(session);
        Marker marker;
        custom.bind("marker", marker);
        custom.bind("readonly", std::as_const(marker));
        CHECK(std::get<bool>(
            custom.evaluate("marker.point[0]===3 && marker.point[1]===4 && marker!==readonly")));
        CHECK(std::get<double>(custom.evaluate("marker.point=[5,6]; readonly.point[1]")) == 6);
        CHECK(marker.point.x == 5 && marker.point.y == 6);
        THROWS(custom.evaluate("marker.point=[1.5,2]"));
        THROWS(custom.evaluate("readonly.point=[1,2]"));
        CHECK(marker.point.x == 5 && marker.point.y == 6);
        CHECK(std::get<bool>(custom.evaluate("lo6rsGeneric.keys(marker).length===0")));
        CHECK(std::get<std::string>(
                  custom.evaluate("lo6rsGeneric.add(marker,'Future field','[1; 2;]'); "
                                  "lo6rsGeneric.get(readonly,'Future field')")) == "[1; 2;]");
        CHECK(std::get<bool>(custom.evaluate("lo6rsGeneric.keys(marker)[0]==='Future field'")));
        THROWS(custom.evaluate("lo6rsGeneric.add(marker,'Point','5')"));
        THROWS(custom.evaluate("lo6rsGeneric.set(marker,'Future field','3; injected')"));
        THROWS(custom.evaluate("lo6rsGeneric.set(readonly,'Future field','7')"));
        THROWS(custom.evaluate("lo6rsGeneric.erase(readonly,'Future field')"));
        THROWS(custom.evaluate("lo6rsGeneric.add(readonly,'Extra','5')"));
        THROWS(custom.evaluate("lo6rsGeneric.get({},'Future field')"));
        CHECK(session.generic_get(session.bind(marker), "Future field") == "[1; 2;]");
        CHECK(std::get<std::string>(custom.evaluate("lo6rsGeneric.set(marker,'Future field','42'); "
                                                    "lo6rsGeneric.get(marker,'Future field')")) ==
              "42");
        CHECK(std::get<bool>(custom.evaluate(
            "lo6rsGeneric.erase(marker,'Future field'); lo6rsGeneric.keys(marker).length===0")));
        CHECK(!marker.generic_data());
        THROWS(custom.bind("lo6rsGeneric", marker));
        THROWS(js.evaluate("lo6rsGeneric.keys(dying)"));
        custom.evaluate(
            "function add(a,b){return a+b;} function vector(a){return [a,a+1];} function "
            "fail(){throw new Error('test');} function identity(a){return a;}");
        std::vector<Parameter> signature{
            {integer_type<int>(0, 10), Passing::value, "a", {}},
            {integer_type<int>(0, 10), Passing::value, "b", std::any(3)}};
        CHECK(std::any_cast<int>(session.invoke_callable(
                  [&](const Array& a) { return custom.call_global("add", a); },
                  *integer_type<int>(0, 20), signature, {4})) == 7);
        CHECK(std::get<Array>(custom.call_global("vector", {3.0})).size() == 2);
        CHECK(std::get<ObjectToken>(custom.call_global("identity", {session.bind(marker)})) ==
              session.bind(marker));
        THROWS(custom.call_global("fail", {}));
        THROWS(custom.call_global("absent", {}));
        THROWS(custom.call_global("__lo6rs_call", {}));
        CHECK(std::get<double>(custom.call_global("add", {2.0, 3.0})) == 5);
        custom.evaluate("function decision(energy){return energy<10?1:2;}");
        ScriptDecision scripted(session, custom);
        const NativeDecision& native = scripted;
        CHECK(native.decide(5) == 1 && native.decide(20) == 2);
        CHECK(std::any_cast<int>(native.class_info().method("decide").invoke(native, {5})) == 1);
        THROWS(native.decide(101));
        custom.evaluate("decision=function(){return 999;}; void 0;");
        THROWS(native.decide(5));
        CHECK(!scripted.class_info().constructible());
        runtime_script_dispatch();
        script_class_declarations();
        std::cout << "JavaScript adapter conformance: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
#ifdef LO6RS_TEST_NODE
static void node_realm_lifetime() {
    napi_value global{}, pair{}, realm{}, evaluator{};
    node_check(napi_get_global(test_env, &global));
    node_check(napi_call_function(test_env, global, realm_factory, 0, nullptr, &pair));
    node_check(napi_get_element(test_env, pair, 0, &realm));
    node_check(napi_get_element(test_env, pair, 1, &evaluator));
    Session::Callable saved;
    {
        NodeEngine engine(test_env, realm, evaluator);
        THROWS(NodeEngine(test_env, realm, evaluator));
        engine.bind_host_callable("sample", [](const Array&) -> Value { return 9.0; });
        CHECK(std::get<double>(engine.evaluate("lo6rsHost.call('sample')")) == 9);
        engine.evaluate("var held=function(){return 19;}; void 0;");
        saved = engine.retain_global_callable("held");
        CHECK(std::get<double>(saved({})) == 19);
        CHECK(std::get<double>(engine.evaluate("__lo6rs_call_retained(1,['array',[]])[1]")) == 19);
    }
    THROWS(saved({}));
    auto reject = [&](const char* source) {
        napi_value text{}, result{}, exception{};
        node_check(napi_create_string_utf8(test_env, source, NAPI_AUTO_LENGTH, &text));
        CHECK(napi_call_function(test_env, global, evaluator, 1, &text, &result) ==
              napi_pending_exception);
        node_check(napi_get_and_clear_last_exception(test_env, &exception));
    };
    reject("lo6rsHost.call('sample')");
    reject("__lo6rs_call_retained(1,['array',[]])");
}
static napi_value run_node(napi_env env, napi_callback_info info) noexcept {
    try {
        std::size_t argc = 1;
        napi_value factory{};
        node_check(napi_get_cb_info(env, info, &argc, &factory, nullptr, nullptr));
        if (argc != 1 || test_env)
            throw std::invalid_argument("expected one realm factory and one test invocation");
        test_env = env;
        realm_factory = factory;
        node_realm_lifetime();
        auto result = run_conformance();
        test_env = nullptr;
        realm_factory = nullptr;
        if (result)
            throw std::runtime_error("Node adapter conformance failed");
        napi_value undefined{};
        node_check(napi_get_undefined(env, &undefined));
        return undefined;
    } catch (const std::exception& e) {
        napi_throw_error(env, nullptr, e.what());
        return nullptr;
    } catch (...) {
        napi_throw_error(env, nullptr, "native exception");
        return nullptr;
    }
}
NAPI_MODULE_INIT() {
    napi_value fn{};
    if (napi_create_function(env, "run", NAPI_AUTO_LENGTH, run_node, nullptr, &fn) != napi_ok ||
        napi_set_named_property(env, exports, "run", fn) != napi_ok)
        return nullptr;
    return exports;
}
#else
int main() {
    return run_conformance();
}
#endif
