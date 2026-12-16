#include "noninteractive_errors.hpp"
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/metadata.hpp>
#include <iostream>
using namespace lo6rs;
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
    virtual int score(int energy, int bias = 2) const = 0;
    virtual void adjust(int amount) = 0;
    virtual int restingScore() const {
        return m_rank;
    }
    virtual int nativeScore(int energy) const {
        return energy + 1;
    }
    int ordinary() const {
        return m_rank;
    }
    int& reference() {
        return m_rank;
    }
    void referenceArgument(int& value) {
        value = m_rank;
    }
    LO6RS_DECLARE_CLASS(CBehavior, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBehavior, "Behavior", "Dispatch Behavior")
LO6RS_PROPERTY_NAMED(m_rank, "rank", "Rank", integer_type<int>(0, 10, 2));
LO6RS_METHOD(ordinary, "Ordinary", integer_type<int>());
LO6RS_METHOD(reference, "Reference", integer_type<int>());
LO6RS_METHOD_NAMED("reference_argument", "Reference argument", &Lo6rsSelf::referenceArgument,
                   void_type(), integer_type<int>());
#define DEFINE_EACH_METHOD_FOR_LO6RS(X)                                                            \
    X(                                                                                             \
        required, int, score, "score", ([[maybe_unused]] int energy, [[maybe_unused]] int bias),   \
        const, (energy, bias), "Score", { throw std::runtime_error("missing score"); },            \
        integer_type<int>(0, 100), parameter("energy", integer_type<int>(0, 10)),                  \
        parameter("bias", integer_type<int>(0, 10), 2))                                            \
    X(                                                                                             \
        fallback_allowed, void, adjust, "adjust", ([[maybe_unused]] int amount), , (amount),       \
        "Adjust", { throw std::runtime_error("missing adjust"); }, void_type(),                    \
        integer_type<int>(0, 10))                                                                  \
    X(                                                                                             \
        fallback_allowed, int, restingScore, "resting_score", (), const, (), "Resting score",      \
        { return Lo6rsSelf::restingScore(); }, integer_type<int>(0, 100))                          \
    X(                                                                                             \
        fallback_allowed, int, nativeScore, "native_score", (int energy), const, (energy),         \
        "Native score", { return Lo6rsSelf::nativeScore(energy); }, NATIVE_METHOD_SIGNATURE,       \
        native_parameter<int>("energy"))
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
std::unique_ptr<CRuntimeDefinedClass>
definition(const char* name_ptr, const CClassInfo& parent = CBehavior::GetStaticClassInfo()) {
    return std::make_unique<CRuntimeDefinedClass>(CName{name_ptr, name_ptr}, &parent);
}
const CClassInfo* publish(std::unique_ptr<CRuntimeDefinedClass> cls_ptr) {
    return &register_runtime_class(std::move(cls_ptr));
}
static int run() {
    try {
        std::cerr << "runtime dispatch: native and runtime registration\n";
        auto calls_ptr = std::make_shared<int>(0);
        const auto& base = CBehavior::GetStaticClassInfo();
        LO6RS_TEST_CHECK(base.method("score").isRuntimeExtensible());
        LO6RS_TEST_CHECK(base.method("score").requiresRuntimeImplementation());
        LO6RS_TEST_CHECK(!base.method("adjust").requiresRuntimeImplementation());
        const auto registered = class_registry().size();
        rejects([&] { publish(definition("MissingScore")); });
        LO6RS_TEST_CHECK(class_registry().size() == registered);
        auto a_ptr = definition("HunterDispatch");
        a_ptr->addRuntimeProperty(CName{"factor", "Factor"}, integer_type<int>(1, 5, 3));
        a_ptr->implementMethod(
            "score",
            [calls_ptr](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                ++*calls_ptr;
                LO6RS_TEST_CHECK(self.readOnly());
                rejects([&] { self.get(); });
                return self.read().GetClassInfo().property("factor").get<int>(self.read()) *
                           memory::any_cast<int>(args.at(0)) +
                       memory::any_cast<int>(args.at(1));
            });
        a_ptr->implementMethod(
            "adjust", [](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                self.read().GetClassInfo().property("rank").set(self.get(),
                                                                memory::any_cast<int>(args.at(0)));
                return {};
            });
        a_ptr->implementMethod(
            "native_score",
            [](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                LO6RS_TEST_CHECK(self.readOnly());
                return memory::any_cast<int>(args.at(0)) + 20;
            });
        auto noop = [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 0; };
        rejects([&] { a_ptr->implementMethod("score", noop); });
        rejects([&] { a_ptr->implementMethod("adjust", {}); });
        rejects([&] { a_ptr->implementMethod("ordinary", noop); });
        rejects([&] { a_ptr->implementMethod("noSuchMethod", noop); });
        auto* builder_ptr = a_ptr.get();
        const auto& hunter = *publish(std::move(a_ptr));
        rejects([&] { builder_ptr->implementMethod("score", noop); });
        auto shadow_ptr = definition("ShadowDispatch", hunter);
        shadow_ptr->addMethod(CName{"score", "Shadow score"}, &CBehavior::ordinary,
                              integer_type<int>());
        const auto prior = class_registry().size();
        rejects([&] { publish(std::move(shadow_ptr)); });
        LO6RS_TEST_CHECK(class_registry().size() == prior);
        auto b_ptr = definition("GrazerDispatch");
        b_ptr->implementMethod(
            "score", [](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                return dynamic_cast<const CBehavior&>(self.read()).m_rank +
                       memory::any_cast<int>(args.at(0)) - memory::any_cast<int>(args.at(1));
            });
        b_ptr->implementMethod(
            "resting_score",
            [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 15; });
        const auto& grazer = *publish(std::move(b_ptr));
        std::cerr << "runtime dispatch: native and reflected invocation\n";
        auto x_ptr = hunter.create(), y_ptr = grazer.create();
        auto& hx = dynamic_cast<CBehavior&>(*x_ptr);
        auto& gy = dynamic_cast<CBehavior&>(*y_ptr);
        LO6RS_TEST_CHECK(typeid(hx) == typeid(gy));
        LO6RS_TEST_CHECK(hx.score(4) == 14 && gy.score(4) == 4);
        LO6RS_TEST_CHECK(hx.restingScore() == 2 && gy.restingScore() == 15);
        LO6RS_TEST_CHECK(!hunter.method("native_score").semanticReturnType());
        LO6RS_TEST_CHECK(hx.nativeScore(4) == 24 && gy.nativeScore(4) == 5);
        rejects([&] { dispatch_runtime_method(CObjectView(hx), "native_score", {4.0}); });
        LO6RS_TEST_CHECK(memory::any_cast<int>(hunter.method("score").invoke(hx, {4})) == 14);
        LO6RS_TEST_CHECK(
            memory::any_cast<int>(dispatch_runtime_method(CObjectView(hx), "score", {4})) == 14);
        // The generated entry point must verify the registered native ABI,
        // not merely match a script name or the boxed storage types.
        using ScorePointer = int (CBehavior::*)(int, int) const;
        LO6RS_TEST_CHECK(hunter.method("score").nativeMemberPointerType().id() ==
                         ilcpl::type_id<ScorePointer>());
        LO6RS_TEST_CHECK(
            detail::invoke_generated<int, ScorePointer>(CObjectView(hx), "score", {4}) == 14);
        auto before = *calls_ptr;
        rejects([&] {
            detail::invoke_generated<int, int (CBehavior::*)(int) const>(CObjectView(hx), "score",
                                                                         {4});
        });
        rejects([&] {
            detail::invoke_generated<int, int (CBehavior::*)(int, int)>(CObjectView(hx), "score",
                                                                        {4});
        });
        rejects([&] {
            detail::has_generated_implementation<int (CObject::*)(int, int) const>(hx, "score");
        });
        rejects([&] { hx.score(11); });
        rejects([&] { dispatch_runtime_method(CObjectView(hx), "score", {}); });
        rejects([&] { dispatch_runtime_method(CObjectView(hx), "score", {1, 2, 3}); });
        rejects([&] { dispatch_runtime_method(CObjectView(hx), "score", {1.0}); });
        LO6RS_TEST_CHECK(*calls_ptr == before);
        hx.adjust(7);
        LO6RS_TEST_CHECK(hx.m_rank == 7);
        rejects([&] { dispatch_runtime_method(CObjectView(std::as_const(hx)), "adjust", {3}); });
        rejects([&] { gy.adjust(3); });
        rejects([&] { dispatch_runtime_method(CObjectView(hx), "ordinary", {}); });
        LO6RS_TEST_CHECK(hx.m_rank == 7 && gy.m_rank == 2);
        std::cerr << "runtime dispatch: inherited and invalid implementations\n";
        auto child_ptr = definition("ChildDispatch", hunter);
        auto& inherited = *publish(std::move(child_ptr));
        auto z_ptr = inherited.create();
        LO6RS_TEST_CHECK(dynamic_cast<CBehavior&>(*z_ptr).score(4) == 14);
        const auto& inherited_runtime = dynamic_cast<const CRuntimeDefinedClass&>(inherited);
        LO6RS_TEST_CHECK(inherited_runtime.hasRuntimeImplementation("score"));
        LO6RS_TEST_CHECK(!inherited_runtime.hasRuntimeImplementation("resting_score"));
        auto override_ptr = definition("OverrideDispatch", inherited);
        override_ptr->implementMethod(
            "score",
            [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 42; });
        auto& derived = *publish(std::move(override_ptr));
        auto q_ptr = derived.create();
        LO6RS_TEST_CHECK(dynamic_cast<CBehavior&>(*q_ptr).score(4) == 42);
        dynamic_cast<CBehavior&>(*q_ptr).adjust(6);
        LO6RS_TEST_CHECK(dynamic_cast<CBehavior&>(*q_ptr).m_rank == 6);
        auto bad_ptr = definition("BadReturn");
        bad_ptr->implementMethod(
            "score",
            [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 101; });
        bad_ptr->implementMethod("adjust", noop);
        bad_ptr->implementMethod(
            "native_score",
            [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 1.0; });
        auto v_ptr = publish(std::move(bad_ptr))->create();
        rejects([&] { dynamic_cast<CBehavior&>(*v_ptr).score(1); });
        rejects([&] { dynamic_cast<CBehavior&>(*v_ptr).nativeScore(1); });
        rejects([&] { dynamic_cast<CBehavior&>(*v_ptr).adjust(1); });
        auto wrong_ptr = definition("WrongReturn");
        wrong_ptr->implementMethod(
            "score",
            [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 1.0; });
        auto w_ptr = publish(std::move(wrong_ptr))->create();
        rejects([&] { dynamic_cast<CBehavior&>(*w_ptr).score(1); });
        auto throwing_ptr = definition("ThrowingDispatch");
        throwing_ptr->implementMethod(
            "score", [](CObjectView, const std::vector<memory::any>&) -> memory::any {
                throw std::runtime_error("callback failure");
            });
        auto t_ptr = publish(std::move(throwing_ptr))->create();
        try {
            dynamic_cast<CBehavior&>(*t_ptr).score(1);
            LO6RS_TEST_CHECK(false);
        } catch (const std::runtime_error& e) {
            LO6RS_TEST_CHECK(std::string_view(e.what()) == "callback failure");
        }
        std::cerr << "runtime dispatch: script bindings and expiration\n";
        auto session_ptr = std::make_shared<scripting::CSession>();
        auto scripted_ptr = definition("EngineNeutralDispatch");
        scripted_ptr->implementMethod(
            "score",
            [weak = std::weak_ptr(session_ptr)](
                CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                auto engine_ptr = weak.lock();
                if (!engine_ptr)
                    throw std::runtime_error("session expired");
                const auto& m = self.read().GetClassInfo().method("score");
                auto token = engine_ptr->bind(self.read());
                return engine_ptr->invokeCallable(
                    [&](const scripting::Array& a) -> scripting::CValue {
                        return std::get<double>(engine_ptr->get(token, "rank")) +
                               std::get<double>(a.at(0)) + std::get<double>(a.at(1));
                    },
                    m.returnType(), m.parameters(), args);
            });
        scripted_ptr->implementMethod(
            "native_score",
            [weak_ptr = std::weak_ptr(session_ptr)](
                CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                auto active_ptr = weak_ptr.lock();
                if (!active_ptr)
                    throw std::runtime_error("session expired");
                return active_ptr->invokeCallable(
                    [](const scripting::Array& values) -> scripting::CValue {
                        return std::to_string(static_cast<int>(std::get<double>(values.at(0))) +
                                              1) +
                               ".";
                    },
                    self.read().GetClassInfo().method("native_score"), args);
            });
        auto s_ptr = publish(std::move(scripted_ptr))->create();
        LO6RS_TEST_CHECK(dynamic_cast<CBehavior&>(*s_ptr).score(4) == 8);
        LO6RS_TEST_CHECK(dynamic_cast<CBehavior&>(*s_ptr).nativeScore(4) == 5);
        auto token = session_ptr->bind(*s_ptr);
        LO6RS_TEST_CHECK(std::get<double>(session_ptr->invoke(token, "score", {4.0})) == 8);
        session_ptr.reset();
        rejects([&] { dynamic_cast<CBehavior&>(*s_ptr).score(4); });
        CObjectView expired(*s_ptr);
        s_ptr.reset();
        rejects([&] { dispatch_runtime_method(expired, "score", {4}); });
        std::cerr << "runtime dispatch: method contracts and metadata snapshot\n";
        auto malformed =
            CClassInfo(CName{"Unpublished", "Unpublished"}, &CBehavior::GetStaticClassInfo());
        malformed.addMethod(CName{"reference", "Reference"}, &CBehavior::reference,
                            integer_type<int>());
        rejects([&] { malformed.markRuntimeExtensible("reference"); });
        malformed.addMethod(CName{"reference_argument", "Reference argument"},
                            &CBehavior::referenceArgument, void_type(), integer_type<int>());
        rejects([&] { malformed.markRuntimeExtensible("reference_argument"); });
        rejects([&] { malformed.markRuntimeExtensible("missing"); });
        // Direct C++ registration uses the same strongly typed policies as
        // the macro registration pass, including validation before mutation.
        malformed.addMethod(CName{"typed", "Typed"}, &CBehavior::ordinary, integer_type<int>());
        malformed.markRuntimeExtensible("typed", RuntimeOverride::REQUIRED);
        LO6RS_TEST_CHECK(malformed.method("typed").isRuntimeExtensible());
        LO6RS_TEST_CHECK(malformed.method("typed").requiresRuntimeImplementation());
        rejects(
            [&] { malformed.markRuntimeExtensible("typed", static_cast<RuntimeOverride>(99)); });
        LO6RS_TEST_CHECK(malformed.method("typed").requiresRuntimeImplementation());
        malformed.markRuntimeExtensible("typed", RuntimeOverride::FALLBACK_ALLOWED);
        LO6RS_TEST_CHECK(!malformed.method("typed").requiresRuntimeImplementation());
        rejects([&] { malformed.markRuntimeExtensible("missing", RuntimeOverride::REQUIRED); });
        auto unpublished_ptr = definition("UnpublishedParent", malformed);
        rejects([&] { unpublished_ptr->implementMethod("score", noop); });
        rejects([&] { builder_ptr->markRuntimeExtensible("score"); });
        rejects([&] {
            builder_ptr->addMethod(CName{"late", "Late"}, &CBehavior::ordinary,
                                   integer_type<int>());
        });
        metadata::CSnapshot snapshot;
        bool found = false;
        for (const auto* cls_ptr : snapshot.root().m_children.at(0)->m_children)
            if (cls_ptr->m_programmatic == "Behavior")
                for (const auto* method_ptr : cls_ptr->m_children)
                    if (method_ptr->m_programmatic == "score")
                        found =
                            std::find(method_ptr->m_details.begin(), method_ptr->m_details.end(),
                                      "runtime override: required") != method_ptr->m_details.end();
        LO6RS_TEST_CHECK(found);
        std::cerr << "runtime dispatch: assertions complete; destroying local values\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

int main() {
    configure_noninteractive_test_errors();
    const auto status = run();
    if (status == 0)
        std::cout << "runtime dispatch passed (local teardown complete)" << std::endl;
    return status;
}
