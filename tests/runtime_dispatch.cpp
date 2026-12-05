#include "noninteractive_errors.hpp"
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/metadata.hpp>
#include <iostream>
using namespace lo6rs;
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
    virtual int score(int energy, int bias = 2) const = 0;
    virtual void adjust(int amount) = 0;
    virtual int resting_score() const {
        return rank;
    }
    int ordinary() const {
        return rank;
    }
    int& reference() {
        return rank;
    }
    void reference_argument(int& value) {
        value = rank;
    }
    LO6RS_DECLARE_CLASS(CBehavior, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBehavior, "Behavior", "Dispatch Behavior")
LO6RS_PROPERTY(rank, "Rank", integer_type<int>(0, 10, 2));
LO6RS_METHOD(ordinary, "Ordinary", integer_type<int>());
LO6RS_METHOD(reference, "Reference", integer_type<int>());
LO6RS_METHOD(reference_argument, "Reference argument", void_type(), integer_type<int>());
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
        fallback_allowed, int, resting_score, "resting_score", (), const, (), "Resting score",     \
        { return Lo6rsSelf::resting_score(); }, integer_type<int>(0, 100))
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
std::unique_ptr<CRuntimeDefinedClass>
definition(const char* name, const CClassInfo& parent = CBehavior::staticClassInfo()) {
    return std::make_unique<CRuntimeDefinedClass>(CName{name, name}, &parent);
}
const CClassInfo* publish(std::unique_ptr<CRuntimeDefinedClass> cls) {
    return &register_runtime_class(std::move(cls));
}
static int run() {
    try {
        std::cerr << "runtime dispatch: native and runtime registration\n";
        auto calls = std::make_shared<int>(0);
        const auto& base = CBehavior::staticClassInfo();
        CHECK(base.method("score").isRuntimeExtensible());
        CHECK(base.method("score").requiresRuntimeImplementation());
        CHECK(!base.method("adjust").requiresRuntimeImplementation());
        const auto registered = class_registry().size();
        rejects([&] { publish(definition("MissingScore")); });
        CHECK(class_registry().size() == registered);
        auto a = definition("HunterDispatch");
        a->addRuntimeProperty(CName{"factor", "Factor"}, integer_type<int>(1, 5, 3));
        a->implementMethod(
            "score", [calls](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                ++*calls;
                CHECK(self.readOnly());
                rejects([&] { self.get(); });
                return self.read().classInfo().property("factor").get<int>(self.read()) *
                           memory::any_cast<int>(args.at(0)) +
                       memory::any_cast<int>(args.at(1));
            });
        a->implementMethod(
            "adjust", [](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                self.read().classInfo().property("rank").set(self.get(),
                                                              memory::any_cast<int>(args.at(0)));
                return {};
            });
        auto noop = [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 0; };
        rejects([&] { a->implementMethod("score", noop); });
        rejects([&] { a->implementMethod("adjust", {}); });
        rejects([&] { a->implementMethod("ordinary", noop); });
        rejects([&] { a->implementMethod("noSuchMethod", noop); });
        auto* builder = a.get();
        const auto& hunter = *publish(std::move(a));
        rejects([&] { builder->implementMethod("score", noop); });
        auto shadow = definition("ShadowDispatch", hunter);
        shadow->addMethod(CName{"score", "Shadow score"}, &CBehavior::ordinary, integer_type<int>());
        const auto prior = class_registry().size();
        rejects([&] { publish(std::move(shadow)); });
        CHECK(class_registry().size() == prior);
        auto b = definition("GrazerDispatch");
        b->implementMethod(
            "score", [](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                return dynamic_cast<const CBehavior&>(self.read()).rank +
                       memory::any_cast<int>(args.at(0)) - memory::any_cast<int>(args.at(1));
            });
        b->implementMethod(
            "resting_score",
            [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 15; });
        const auto& grazer = *publish(std::move(b));
        std::cerr << "runtime dispatch: native and reflected invocation\n";
        auto x = hunter.create(), y = grazer.create();
        auto& hx = dynamic_cast<CBehavior&>(*x);
        auto& gy = dynamic_cast<CBehavior&>(*y);
        CHECK(typeid(hx) == typeid(gy));
        CHECK(hx.score(4) == 14 && gy.score(4) == 4);
        CHECK(hx.resting_score() == 2 && gy.resting_score() == 15);
        CHECK(memory::any_cast<int>(hunter.method("score").invoke(hx, {4})) == 14);
        CHECK(memory::any_cast<int>(dispatch_runtime_method(CObjectView(hx), "score", {4})) == 14);
        auto before = *calls;
        rejects([&] { hx.score(11); });
        rejects([&] { dispatch_runtime_method(CObjectView(hx), "score", {}); });
        rejects([&] { dispatch_runtime_method(CObjectView(hx), "score", {1, 2, 3}); });
        rejects([&] { dispatch_runtime_method(CObjectView(hx), "score", {1.0}); });
        CHECK(*calls == before);
        hx.adjust(7);
        CHECK(hx.rank == 7);
        rejects([&] { dispatch_runtime_method(CObjectView(std::as_const(hx)), "adjust", {3}); });
        rejects([&] { gy.adjust(3); });
        rejects([&] { dispatch_runtime_method(CObjectView(hx), "ordinary", {}); });
        CHECK(hx.rank == 7 && gy.rank == 2);
        std::cerr << "runtime dispatch: inherited and invalid implementations\n";
        auto child = definition("ChildDispatch", hunter);
        auto& inherited = *publish(std::move(child));
        auto z = inherited.create();
        CHECK(dynamic_cast<CBehavior&>(*z).score(4) == 14);
        const auto& inherited_runtime = dynamic_cast<const CRuntimeDefinedClass&>(inherited);
        CHECK(inherited_runtime.hasRuntimeImplementation("score"));
        CHECK(!inherited_runtime.hasRuntimeImplementation("resting_score"));
        auto override = definition("OverrideDispatch", inherited);
        override->implementMethod(
            "score", [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 42; });
        auto& derived = *publish(std::move(override));
        auto q = derived.create();
        CHECK(dynamic_cast<CBehavior&>(*q).score(4) == 42);
        dynamic_cast<CBehavior&>(*q).adjust(6);
        CHECK(dynamic_cast<CBehavior&>(*q).rank == 6);
        auto bad = definition("BadReturn");
        bad->implementMethod(
            "score",
            [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 101; });
        bad->implementMethod("adjust", noop);
        auto v = publish(std::move(bad))->create();
        rejects([&] { dynamic_cast<CBehavior&>(*v).score(1); });
        rejects([&] { dynamic_cast<CBehavior&>(*v).adjust(1); });
        auto wrong = definition("WrongReturn");
        wrong->implementMethod(
            "score",
            [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 1.0; });
        auto w = publish(std::move(wrong))->create();
        rejects([&] { dynamic_cast<CBehavior&>(*w).score(1); });
        auto throwing = definition("ThrowingDispatch");
        throwing->implementMethod("score",
                                   [](CObjectView, const std::vector<memory::any>&) -> memory::any {
                                       throw std::runtime_error("callback failure");
                                   });
        auto t = publish(std::move(throwing))->create();
        try {
            dynamic_cast<CBehavior&>(*t).score(1);
            CHECK(false);
        } catch (const std::runtime_error& e) {
            CHECK(std::string_view(e.what()) == "callback failure");
        }
        std::cerr << "runtime dispatch: script bindings and expiration\n";
        auto session = std::make_shared<scripting::CSession>();
        auto scripted = definition("EngineNeutralDispatch");
        scripted->implementMethod(
            "score",
            [weak = std::weak_ptr(session)](CObjectView self,
                                            const std::vector<memory::any>& args) -> memory::any {
                auto engine = weak.lock();
                if (!engine)
                    throw std::runtime_error("session expired");
                const auto& m = self.read().classInfo().method("score");
                auto token = engine->bind(self.read());
                return engine->invokeCallable(
                    [&](const scripting::Array& a) -> scripting::CValue {
                        return std::get<double>(engine->get(token, "rank")) +
                               std::get<double>(a.at(0)) + std::get<double>(a.at(1));
                    },
                    m.returnType(), m.parameters(), args);
            });
        auto s = publish(std::move(scripted))->create();
        CHECK(dynamic_cast<CBehavior&>(*s).score(4) == 8);
        auto token = session->bind(*s);
        CHECK(std::get<double>(session->invoke(token, "score", {4.0})) == 8);
        session.reset();
        rejects([&] { dynamic_cast<CBehavior&>(*s).score(4); });
        CObjectView expired(*s);
        s.reset();
        rejects([&] { dispatch_runtime_method(expired, "score", {4}); });
        std::cerr << "runtime dispatch: method contracts and metadata snapshot\n";
        auto malformed =
            CClassInfo(CName{"Unpublished", "Unpublished"}, &CBehavior::staticClassInfo());
        malformed.addMethod(CName{"reference", "Reference"}, &CBehavior::reference,
                             integer_type<int>());
        rejects([&] { malformed.markRuntimeExtensible("reference"); });
        malformed.addMethod(CName{"reference_argument", "Reference argument"},
                             &CBehavior::reference_argument, void_type(), integer_type<int>());
        rejects([&] { malformed.markRuntimeExtensible("reference_argument"); });
        rejects([&] { malformed.markRuntimeExtensible("missing"); });
        // Direct C++ registration uses the same strongly typed policies as
        // the macro registration pass, including validation before mutation.
        malformed.addMethod(CName{"typed", "Typed"}, &CBehavior::ordinary, integer_type<int>());
        malformed.markRuntimeExtensible("typed", RuntimeOverride::REQUIRED);
        CHECK(malformed.method("typed").isRuntimeExtensible());
        CHECK(malformed.method("typed").requiresRuntimeImplementation());
        rejects(
            [&] { malformed.markRuntimeExtensible("typed", static_cast<RuntimeOverride>(99)); });
        CHECK(malformed.method("typed").requiresRuntimeImplementation());
        malformed.markRuntimeExtensible("typed", RuntimeOverride::FALLBACK_ALLOWED);
        CHECK(!malformed.method("typed").requiresRuntimeImplementation());
        rejects([&] { malformed.markRuntimeExtensible("missing", RuntimeOverride::REQUIRED); });
        auto unpublished = definition("UnpublishedParent", malformed);
        rejects([&] { unpublished->implementMethod("score", noop); });
        rejects([&] { builder->markRuntimeExtensible("score"); });
        rejects([&] {
            builder->addMethod(CName{"late", "Late"}, &CBehavior::ordinary, integer_type<int>());
        });
        metadata::CSnapshot snapshot;
        bool found = false;
        for (const auto* cls : snapshot.root().m_children.at(0)->m_children)
            if (cls->m_programmatic == "Behavior")
                for (const auto* method : cls->m_children)
                    if (method->m_programmatic == "score")
                        found = std::find(method->m_details.begin(), method->m_details.end(),
                                          "runtime override: required") != method->m_details.end();
        CHECK(found);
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
