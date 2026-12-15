#include "fixture.hpp"

struct CRuntimeDecision : CRuntimeDefined<CNativeDecision> {
    using CRuntimeDefined<CNativeDecision>::CRuntimeDefined;
    int decide(int energy) const override {
        return lo6rs::memory::any_cast<int>(
            dispatch_runtime_method(CObjectView(*this), "decide", {energy}));
    }
};
struct CRuntimeScriptHost {
    CSession m_session;
    CTestEngine m_engine{m_session};
};
static std::unique_ptr<CObject>
define_script_decision(const std::shared_ptr<CRuntimeScriptHost>& host, const char* class_name_ptr,
                       std::string function_name, int threshold) {
    auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{class_name_ptr, class_name_ptr}, &CNativeDecision::GetStaticClassInfo());
    definition_ptr->addRuntimeProperty(CName{"threshold", "Threshold"},
                                       integer_type<int>(0, 100, threshold));
    definition_ptr->implementMethod(
        "decide",
        [weak_ptr = std::weak_ptr(host), function = std::move(function_name)](
            CObjectView receiver,
            const std::vector<lo6rs::memory::any>& args) -> lo6rs::memory::any {
            auto active_ptr = weak_ptr.lock();
            if (!active_ptr)
                throw std::runtime_error("runtime script host expired");
            const auto& signature = receiver.read().GetClassInfo().method("decide");
            auto token = active_ptr->m_session.bind(receiver.read());
            return active_ptr->m_session.invokeCallable(
                [&](const Array& values) {
                    Array with_receiver{token};
                    with_receiver.insert(with_receiver.end(), values.begin(), values.end());
                    return active_ptr->m_engine.callGlobal(function, with_receiver);
                },
                signature.returnType(), signature.parameters(), args);
        });
    const auto* descriptor_ptr = definition_ptr.get();
    register_runtime_class(std::move(definition_ptr), [](const CClassInfo& info) {
        return std::make_unique<CRuntimeDecision>(info);
    });
    return descriptor_ptr->create();
}
void runtime_script_dispatch() {
    auto host_ptr = std::make_shared<CRuntimeScriptHost>();
    host_ptr->m_engine.evaluate("function hunt(self,energy){return energy<self.threshold?1:2;} "
                                "function graze(self,energy){return energy<self.threshold?3:4;}");
    auto hunter_ptr = define_script_decision(host_ptr, "ScriptHunter", "hunt", 10);
    auto grazer_ptr = define_script_decision(host_ptr, "ScriptGrazer", "graze", 20);
    auto& a = dynamic_cast<const CNativeDecision&>(*hunter_ptr);
    auto& b = dynamic_cast<const CNativeDecision&>(*grazer_ptr);
    LO6RS_TEST_CHECK(typeid(a) == typeid(b));
    LO6RS_TEST_CHECK(a.decide(15) == 2 && b.decide(15) == 3);
    hunter_ptr->GetClassInfo().property("threshold").set(*hunter_ptr, 30);
    LO6RS_TEST_CHECK(a.decide(15) == 1);
    LO6RS_TEST_CHECK(lo6rs::memory::any_cast<int>(a.GetClassInfo().method("decide").invoke(a, {15})) ==
                     1);
    LO6RS_TEST_THROWS(a.decide(101));
    host_ptr->m_engine.evaluate("hunt=function(self,energy){self.threshold=0;return 1;}; void 0;");
    LO6RS_TEST_THROWS(a.decide(15));
    LO6RS_TEST_CHECK(hunter_ptr->GetClassInfo().property("threshold").get<int>(*hunter_ptr) == 30);
    host_ptr->m_engine.evaluate("hunt=function(){return 999;}; void 0;");
    LO6RS_TEST_THROWS(a.decide(15));
    LO6RS_TEST_CHECK(b.decide(15) == 3);
    host_ptr->m_engine.evaluate("hunt=function(){throw new Error('decision failed');}; void 0;");
    LO6RS_TEST_THROWS(a.decide(15));
    LO6RS_TEST_CHECK(b.decide(15) == 3);
    host_ptr.reset();
    LO6RS_TEST_THROWS(a.decide(15));
    LO6RS_TEST_THROWS(b.decide(15));
}
// A complete class declaration originating in JavaScript. The host exposes
// only the engine-neutral declaration API and selected native capabilities.
void script_class_declarations() {
    auto session_ptr = std::make_shared<CSession>();
    auto engine_ptr = std::make_shared<CTestEngine>(*session_ptr);
    auto declarations_ptr = std::make_shared<CClassDeclarations>(
        session_ptr,
        [weak_ptr = std::weak_ptr(engine_ptr)](std::string_view name) -> CSession::Callable {
            auto active_ptr = weak_ptr.lock();
            if (!active_ptr)
                throw std::invalid_argument("unavailable script engine");
            return active_ptr->retainGlobalCallable(name);
        });
    declarations_ptr->allowBase(CNativeDecision::GetStaticClassInfo());
    declarations_ptr->allowType<int>("threshold", [](CSession& s,
                                                     const std::optional<CValue>& initial) {
        auto type_ptr = integer_type<int>(0, 100);
        return initial
                   ? integer_type<int>(
                         0, 100, lo6rs::memory::any_cast<int>(s.decodeValue(*type_ptr, *initial)))
                   : type_ptr;
    });
    declarations_ptr->allowType<bool>(
        "boolean", [](CSession& s, const std::optional<CValue>& initial) {
            return initial ? boolean_type(lo6rs::memory::any_cast<bool>(
                                 s.decodeValue(*boolean_type(), *initial)))
                           : boolean_type();
        });
    engine_ptr->bindHostCallable("defineClass", [declarations_ptr](const Array& args) -> CValue {
        if (args.size() != 1)
            throw std::invalid_argument("expected one declaration");
        return std::string(
            declarations_ptr->define(std::get<Array>(args.front())).name().m_programmatic);
    });
    LO6RS_TEST_CHECK(std::get<std::string>(engine_ptr->evaluate(R"JS(
        function chooseNative(self, energy) { return (energy+2)+"."; }
        function chooseHunt(self, energy) { return self.enabled && energy < self.threshold ? 1 : 2; }
        function chooseGraze(self, energy) { return energy < self.caution ? 3 : 4; }
        lo6rsHost.call('defineClass', ['DeclaredHunter', 'Declared hunter', 'NativeDecision',
            [['threshold', 'Threshold', 'threshold', [10], []],
             ['enabled', 'Enabled', 'boolean', [true], []]], [], [['decide', 'chooseHunt'], ['native_decision', 'chooseNative']]]);
        lo6rsHost.call('defineClass', ['DeclaredGrazer', 'Declared grazer', 'NativeDecision',
            [['caution', 'Caution', 'threshold', [20], []]], [], [['decide', 'chooseGraze']]]);
    )JS")) == "DeclaredGrazer");
    const CClassInfo* hunter_ptr = nullptr;
    const CClassInfo* grazer_ptr = nullptr;
    for (auto cls_ptr : class_registry()) {
        if (cls_ptr->name().m_programmatic == "DeclaredHunter")
            hunter_ptr = cls_ptr;
        if (cls_ptr->name().m_programmatic == "DeclaredGrazer")
            grazer_ptr = cls_ptr;
    }
    LO6RS_TEST_CHECK(hunter_ptr && grazer_ptr);
    auto a_ptr = hunter_ptr->create(), b_ptr = grazer_ptr->create();
    const auto& native_a = *a_ptr;
    const auto& native_b = *b_ptr;
    LO6RS_TEST_CHECK(typeid(native_a) == typeid(native_b));
    LO6RS_TEST_CHECK(dynamic_cast<CNativeDecision&>(*a_ptr).decide(15) == 2);
    LO6RS_TEST_CHECK(dynamic_cast<CNativeDecision&>(*b_ptr).decide(15) == 3);
    LO6RS_TEST_CHECK(dynamic_cast<CNativeDecision&>(*a_ptr).nativeDecision(15) == 17);
    LO6RS_TEST_CHECK(dynamic_cast<CNativeDecision&>(*b_ptr).nativeDecision(15) == 16);
    hunter_ptr->property("threshold").set(*a_ptr, 30);
    LO6RS_TEST_CHECK(dynamic_cast<CNativeDecision&>(*a_ptr).decide(15) == 1);
    engine_ptr->evaluate("chooseHunt=function(){return 9;}; chooseGraze=null; void 0;");
    LO6RS_TEST_CHECK(dynamic_cast<CNativeDecision&>(*a_ptr).decide(15) == 1);
    LO6RS_TEST_CHECK(dynamic_cast<CNativeDecision&>(*b_ptr).decide(15) == 3);
    for (auto format_ptr : serialization::formats()) {
        std::stringstream stream;
        serialization::write_tree(stream, *a_ptr, *format_ptr);
        auto restored_ptr = serialization::read_tree_strict(stream, *format_ptr);
        LO6RS_TEST_CHECK(&restored_ptr->GetClassInfo() == hunter_ptr);
        LO6RS_TEST_CHECK(dynamic_cast<CNativeDecision&>(*restored_ptr).decide(15) == 1);
        LO6RS_TEST_CHECK(hunter_ptr->property("threshold").get<int>(*restored_ptr) == 30);
    }
    auto count = class_registry().size();
    LO6RS_TEST_THROWS(
        engine_ptr->evaluate("lo6rsHost.call('defineClass', ['BadScript','Bad "
                             "script','NativeDecision',[],[],[['decide','missing']]])"));
    LO6RS_TEST_THROWS(engine_ptr->evaluate(
        "lo6rsHost.call('defineClass', ['BadScript','Bad script','NativeDecision',[],[],[]])"));
    LO6RS_TEST_THROWS(engine_ptr->evaluate("lo6rsHost.call('unexposed')"));
    LO6RS_TEST_THROWS(engine_ptr->evaluate("lo6rsHost.call('defineClass', [])"));
    LO6RS_TEST_THROWS(
        engine_ptr->bindHostCallable("defineClass", [](const Array&) -> CValue { return {}; }));
    LO6RS_TEST_THROWS(engine_ptr->bind("lo6rsHost", *a_ptr));
    LO6RS_TEST_CHECK(class_registry().size() == count);
    engine_ptr.reset();
    LO6RS_TEST_THROWS(dynamic_cast<CNativeDecision&>(*a_ptr).decide(15));
    LO6RS_TEST_THROWS(dynamic_cast<CNativeDecision&>(*a_ptr).nativeDecision(15));
}
