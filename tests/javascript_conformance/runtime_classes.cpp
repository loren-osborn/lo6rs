#include "fixture.hpp"

struct CRuntimeDecision : CRuntimeDefined<CNativeDecision> {
    using CRuntimeDefined<CNativeDecision>::CRuntimeDefined;
    int decide(int energy) const override {
        return lo6rs::memory::any_cast<int>(
            dispatch_runtime_method(CObjectView(*this), "decide", {energy}));
    }
};
struct CRuntimeScriptHost {
    CSession session;
    CTestEngine engine{session};
};
static std::unique_ptr<CObject>
define_script_decision(const std::shared_ptr<CRuntimeScriptHost>& host, const char* class_name,
                       std::string function_name, int threshold) {
    auto definition = std::make_unique<CRuntimeDefinedClass>(CName{class_name, class_name},
                                                             &CNativeDecision::staticClassInfo());
    definition->addRuntimeProperty(CName{"threshold", "Threshold"},
                                     integer_type<int>(0, 100, threshold));
    definition->implementMethod(
        "decide",
        [weak = std::weak_ptr(host), function = std::move(function_name)](
            CObjectView receiver,
            const std::vector<lo6rs::memory::any>& args) -> lo6rs::memory::any {
            auto active = weak.lock();
            if (!active)
                throw std::runtime_error("runtime script host expired");
            const auto& signature = receiver.read().classInfo().method("decide");
            auto token = active->session.bind(receiver.read());
            return active->session.invokeCallable(
                [&](const Array& values) {
                    Array with_receiver{token};
                    with_receiver.insert(with_receiver.end(), values.begin(), values.end());
                    return active->engine.call_global(function, with_receiver);
                },
                signature.returnType(), signature.parameters(), args);
        });
    const auto* descriptor = definition.get();
    register_runtime_class(std::move(definition), [](const CClassInfo& info) {
        return std::make_unique<CRuntimeDecision>(info);
    });
    return descriptor->create();
}
void runtime_script_dispatch() {
    auto host = std::make_shared<CRuntimeScriptHost>();
    host->engine.evaluate("function hunt(self,energy){return energy<self.threshold?1:2;} "
                          "function graze(self,energy){return energy<self.threshold?3:4;}");
    auto hunter = define_script_decision(host, "ScriptHunter", "hunt", 10);
    auto grazer = define_script_decision(host, "ScriptGrazer", "graze", 20);
    auto& a = dynamic_cast<const CNativeDecision&>(*hunter);
    auto& b = dynamic_cast<const CNativeDecision&>(*grazer);
    CHECK(typeid(a) == typeid(b));
    CHECK(a.decide(15) == 2 && b.decide(15) == 3);
    hunter->classInfo().property("threshold").set(*hunter, 30);
    CHECK(a.decide(15) == 1);
    CHECK(lo6rs::memory::any_cast<int>(a.classInfo().method("decide").invoke(a, {15})) == 1);
    THROWS(a.decide(101));
    host->engine.evaluate("hunt=function(self,energy){self.threshold=0;return 1;}; void 0;");
    THROWS(a.decide(15));
    CHECK(hunter->classInfo().property("threshold").get<int>(*hunter) == 30);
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
// A complete class declaration originating in JavaScript. The host exposes
// only the engine-neutral declaration API and selected native capabilities.
void script_class_declarations() {
    auto session = std::make_shared<CSession>();
    auto engine = std::make_shared<CTestEngine>(*session);
    auto declarations = std::make_shared<CClassDeclarations>(
        session, [weak = std::weak_ptr(engine)](std::string_view name) -> CSession::Callable {
            auto active = weak.lock();
            if (!active)
                throw std::invalid_argument("unavailable script engine");
            return active->retain_global_callable(name);
        });
    declarations->allowBase(CNativeDecision::staticClassInfo());
    declarations->allow_type<int>("threshold", [](CSession& s, const std::optional<CValue>& initial) {
        auto type = integer_type<int>(0, 100);
        return initial ? integer_type<int>(
                             0, 100, lo6rs::memory::any_cast<int>(s.decodeValue(*type, *initial)))
                       : type;
    });
    declarations->allow_type<bool>("boolean", [](CSession& s, const std::optional<CValue>& initial) {
        return initial ? boolean_type(lo6rs::memory::any_cast<bool>(
                             s.decodeValue(*boolean_type(), *initial)))
                       : boolean_type();
    });
    engine->bind_host_callable("defineClass", [declarations](const Array& args) -> CValue {
        if (args.size() != 1)
            throw std::invalid_argument("expected one declaration");
        return std::string(declarations->define(std::get<Array>(args.front())).name().m_programmatic);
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
        if (cls->name().m_programmatic == "DeclaredHunter")
            hunter = cls;
        if (cls->name().m_programmatic == "DeclaredGrazer")
            grazer = cls;
    }
    CHECK(hunter && grazer);
    auto a = hunter->create(), b = grazer->create();
    const auto& native_a = *a;
    const auto& native_b = *b;
    CHECK(typeid(native_a) == typeid(native_b));
    CHECK(dynamic_cast<CNativeDecision&>(*a).decide(15) == 2);
    CHECK(dynamic_cast<CNativeDecision&>(*b).decide(15) == 3);
    hunter->property("threshold").set(*a, 30);
    CHECK(dynamic_cast<CNativeDecision&>(*a).decide(15) == 1);
    engine->evaluate("chooseHunt=function(){return 9;}; chooseGraze=null; void 0;");
    CHECK(dynamic_cast<CNativeDecision&>(*a).decide(15) == 1);
    CHECK(dynamic_cast<CNativeDecision&>(*b).decide(15) == 3);
    for (auto f : serialization::formats()) {
        std::stringstream stream;
        serialization::write_tree(stream, *a, *f);
        auto restored = serialization::read_tree_strict(stream, *f);
        CHECK(&restored->classInfo() == hunter);
        CHECK(dynamic_cast<CNativeDecision&>(*restored).decide(15) == 1);
        CHECK(hunter->property("threshold").get<int>(*restored) == 30);
    }
    auto count = class_registry().size();
    THROWS(engine->evaluate("lo6rsHost.call('defineClass', ['BadScript','Bad "
                            "script','NativeDecision',[],[],[['decide','missing']]])"));
    THROWS(engine->evaluate(
        "lo6rsHost.call('defineClass', ['BadScript','Bad script','NativeDecision',[],[],[]])"));
    THROWS(engine->evaluate("lo6rsHost.call('unexposed')"));
    THROWS(engine->evaluate("lo6rsHost.call('defineClass', [])"));
    THROWS(engine->bind_host_callable("defineClass", [](const Array&) -> CValue { return {}; }));
    THROWS(engine->bind("lo6rsHost", *a));
    CHECK(class_registry().size() == count);
    engine.reset();
    THROWS(dynamic_cast<CNativeDecision&>(*a).decide(15));
}
