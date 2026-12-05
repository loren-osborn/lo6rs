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
struct Behavior : CObject {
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
    LO6RS_DECLARE_CLASS(Behavior, CObject);
};
LO6RS_BEGIN_CLASS(Behavior, "Dispatch Behavior")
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
        { return lo6rs_self::resting_score(); }, integer_type<int>(0, 100))
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
std::unique_ptr<CRuntimeDefinedClass>
definition(const char* name, const CClassInfo& parent = Behavior::static_class_info()) {
    return std::make_unique<CRuntimeDefinedClass>(Name{name, name}, &parent);
}
const CClassInfo* publish(std::unique_ptr<CRuntimeDefinedClass> cls) {
    return &register_runtime_class(std::move(cls));
}
static int run() {
    try {
        std::cerr << "runtime dispatch: native and runtime registration\n";
        auto calls = std::make_shared<int>(0);
        const auto& base = Behavior::static_class_info();
        CHECK(base.method("score").is_runtime_extensible());
        CHECK(base.method("score").requires_runtime_implementation());
        CHECK(!base.method("adjust").requires_runtime_implementation());
        const auto registered = class_registry().size();
        rejects([&] { publish(definition("MissingScore")); });
        CHECK(class_registry().size() == registered);
        auto a = definition("HunterDispatch");
        a->add_runtime_property(Name{"factor", "Factor"}, integer_type<int>(1, 5, 3));
        a->implement_method(
            "score", [calls](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                ++*calls;
                CHECK(self.read_only());
                rejects([&] { self.get(); });
                return self.read().class_info().property("factor").get<int>(self.read()) *
                           memory::any_cast<int>(args.at(0)) +
                       memory::any_cast<int>(args.at(1));
            });
        a->implement_method(
            "adjust", [](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                self.read().class_info().property("rank").set(self.get(),
                                                              memory::any_cast<int>(args.at(0)));
                return {};
            });
        auto noop = [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 0; };
        rejects([&] { a->implement_method("score", noop); });
        rejects([&] { a->implement_method("adjust", {}); });
        rejects([&] { a->implement_method("ordinary", noop); });
        rejects([&] { a->implement_method("noSuchMethod", noop); });
        auto* builder = a.get();
        const auto& hunter = *publish(std::move(a));
        rejects([&] { builder->implement_method("score", noop); });
        auto shadow = definition("ShadowDispatch", hunter);
        shadow->add_method(Name{"score", "Shadow score"}, &Behavior::ordinary, integer_type<int>());
        const auto prior = class_registry().size();
        rejects([&] { publish(std::move(shadow)); });
        CHECK(class_registry().size() == prior);
        auto b = definition("GrazerDispatch");
        b->implement_method(
            "score", [](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
                return dynamic_cast<const Behavior&>(self.read()).rank +
                       memory::any_cast<int>(args.at(0)) - memory::any_cast<int>(args.at(1));
            });
        b->implement_method(
            "resting_score",
            [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 15; });
        const auto& grazer = *publish(std::move(b));
        std::cerr << "runtime dispatch: native and reflected invocation\n";
        auto x = hunter.create(), y = grazer.create();
        auto& hx = dynamic_cast<Behavior&>(*x);
        auto& gy = dynamic_cast<Behavior&>(*y);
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
        CHECK(dynamic_cast<Behavior&>(*z).score(4) == 14);
        const auto& inherited_runtime = dynamic_cast<const CRuntimeDefinedClass&>(inherited);
        CHECK(inherited_runtime.has_runtime_implementation("score"));
        CHECK(!inherited_runtime.has_runtime_implementation("resting_score"));
        auto override = definition("OverrideDispatch", inherited);
        override->implement_method(
            "score", [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 42; });
        auto& derived = *publish(std::move(override));
        auto q = derived.create();
        CHECK(dynamic_cast<Behavior&>(*q).score(4) == 42);
        dynamic_cast<Behavior&>(*q).adjust(6);
        CHECK(dynamic_cast<Behavior&>(*q).rank == 6);
        auto bad = definition("BadReturn");
        bad->implement_method(
            "score",
            [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 101; });
        bad->implement_method("adjust", noop);
        auto v = publish(std::move(bad))->create();
        rejects([&] { dynamic_cast<Behavior&>(*v).score(1); });
        rejects([&] { dynamic_cast<Behavior&>(*v).adjust(1); });
        auto wrong = definition("WrongReturn");
        wrong->implement_method(
            "score",
            [](CObjectView, const std::vector<memory::any>&) -> memory::any { return 1.0; });
        auto w = publish(std::move(wrong))->create();
        rejects([&] { dynamic_cast<Behavior&>(*w).score(1); });
        auto throwing = definition("ThrowingDispatch");
        throwing->implement_method("score",
                                   [](CObjectView, const std::vector<memory::any>&) -> memory::any {
                                       throw std::runtime_error("callback failure");
                                   });
        auto t = publish(std::move(throwing))->create();
        try {
            dynamic_cast<Behavior&>(*t).score(1);
            CHECK(false);
        } catch (const std::runtime_error& e) {
            CHECK(std::string_view(e.what()) == "callback failure");
        }
        std::cerr << "runtime dispatch: script bindings and expiration\n";
        auto session = std::make_shared<scripting::Session>();
        auto scripted = definition("EngineNeutralDispatch");
        scripted->implement_method(
            "score",
            [weak = std::weak_ptr(session)](CObjectView self,
                                            const std::vector<memory::any>& args) -> memory::any {
                auto engine = weak.lock();
                if (!engine)
                    throw std::runtime_error("session expired");
                const auto& m = self.read().class_info().method("score");
                auto token = engine->bind(self.read());
                return engine->invoke_callable(
                    [&](const scripting::Array& a) -> scripting::Value {
                        return std::get<double>(engine->get(token, "rank")) +
                               std::get<double>(a.at(0)) + std::get<double>(a.at(1));
                    },
                    m.return_type(), m.parameters(), args);
            });
        auto s = publish(std::move(scripted))->create();
        CHECK(dynamic_cast<Behavior&>(*s).score(4) == 8);
        auto token = session->bind(*s);
        CHECK(std::get<double>(session->invoke(token, "score", {4.0})) == 8);
        session.reset();
        rejects([&] { dynamic_cast<Behavior&>(*s).score(4); });
        CObjectView expired(*s);
        s.reset();
        rejects([&] { dispatch_runtime_method(expired, "score", {4}); });
        std::cerr << "runtime dispatch: method contracts and metadata snapshot\n";
        auto malformed =
            CClassInfo(Name{"Unpublished", "Unpublished"}, &Behavior::static_class_info());
        malformed.add_method(Name{"reference", "Reference"}, &Behavior::reference,
                             integer_type<int>());
        rejects([&] { malformed.mark_runtime_extensible("reference"); });
        malformed.add_method(Name{"reference_argument", "Reference argument"},
                             &Behavior::reference_argument, void_type(), integer_type<int>());
        rejects([&] { malformed.mark_runtime_extensible("reference_argument"); });
        rejects([&] { malformed.mark_runtime_extensible("missing"); });
        // Direct C++ registration uses the same strongly typed policies as
        // the macro registration pass, including validation before mutation.
        malformed.add_method(Name{"typed", "Typed"}, &Behavior::ordinary, integer_type<int>());
        malformed.mark_runtime_extensible("typed", RuntimeOverride::required);
        CHECK(malformed.method("typed").is_runtime_extensible());
        CHECK(malformed.method("typed").requires_runtime_implementation());
        rejects(
            [&] { malformed.mark_runtime_extensible("typed", static_cast<RuntimeOverride>(99)); });
        CHECK(malformed.method("typed").requires_runtime_implementation());
        malformed.mark_runtime_extensible("typed", RuntimeOverride::fallback_allowed);
        CHECK(!malformed.method("typed").requires_runtime_implementation());
        rejects([&] { malformed.mark_runtime_extensible("missing", RuntimeOverride::required); });
        auto unpublished = definition("UnpublishedParent", malformed);
        rejects([&] { unpublished->implement_method("score", noop); });
        rejects([&] { builder->mark_runtime_extensible("score"); });
        rejects([&] {
            builder->add_method(Name{"late", "Late"}, &Behavior::ordinary, integer_type<int>());
        });
        metadata::Snapshot snapshot;
        bool found = false;
        for (const auto* cls : snapshot.root().children.at(0)->children)
            if (cls->programmatic == "Behavior")
                for (const auto* method : cls->children)
                    if (method->programmatic == "score")
                        found = std::find(method->details.begin(), method->details.end(),
                                          "runtime override: required") != method->details.end();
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
