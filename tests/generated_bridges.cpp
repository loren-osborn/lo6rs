#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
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
struct Plain : CObject {
    int value = 4;
    LO6RS_DECLARE_CLASS(Plain, CObject);
};
LO6RS_BEGIN_CLASS(Plain, "Plain")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_END_CLASS()
struct Behavior : Plain {
    virtual int score(int n) const = 0;
    virtual void adjust(int n) {
        value += n;
    }
    virtual int score() const {
        return value;
    }
    LO6RS_DECLARE_CLASS(Behavior, Plain);
};
// A reusable effective native contract, composed by a derived class below.
// Policy aliases must expand before the runtime-specific token-paste pass.
#define TEST_FALLBACK_POLICY fallback_allowed
#define TEST_REQUIRED_POLICY required
#define BEHAVIOR_METHODS(X)                                                                        \
    X(                                                                                             \
        TEST_REQUIRED_POLICY, int, score, "score_n", ([[maybe_unused]] int n), const, (n),         \
        "Score N",                                                                                 \
        {                                                                                          \
            static_assert(!std::derived_from<std::remove_cvref_t<decltype(*this)>,                 \
                                             CRuntimeDefined<lo6rs_self>>,                         \
                          "required runtime override must not emit its unknown fallback");         \
            throw std::logic_error("unknown behavior");                                            \
        },                                                                                         \
        integer_type<int>(), integer_type<int>())                                                  \
    X(                                                                                             \
        fallback_allowed, void, adjust, "adjust", (int n), , (n), "Adjust",                        \
        { lo6rs_self::adjust(n); }, void_type(), integer_type<int>())                              \
    X(                                                                                             \
        fallback_allowed, int, score, "score", (), const, (), "Score",                             \
        { return lo6rs_self::score(); }, integer_type<int>())
LO6RS_BEGIN_CLASS(Behavior, "Behavior")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X) BEHAVIOR_METHODS(X)
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
struct Derived : Behavior {
    virtual int bonus() const {
        return 2;
    }
    LO6RS_DECLARE_CLASS(Derived, Behavior);
};
LO6RS_BEGIN_CLASS(Derived, "Derived")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X)                                                            \
    BEHAVIOR_METHODS(X)                                                                            \
    X(                                                                                             \
        TEST_FALLBACK_POLICY, int, bonus, "bonus", (), const, (), "Bonus",                         \
        { return lo6rs_self::bonus(); }, integer_type<int>())
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
#undef BEHAVIOR_METHODS
#undef TEST_FALLBACK_POLICY
#undef TEST_REQUIRED_POLICY
struct Incomplete : Behavior {
    int score(int n) const override {
        return n;
    }
    LO6RS_DECLARE_CLASS_NO_BRIDGES(Incomplete, Behavior);
};
LO6RS_BEGIN_CLASS(Incomplete, "Incomplete")
LO6RS_END_CLASS()
struct Holder : CObject {
    std::shared_ptr<Plain> plain;
    std::shared_ptr<Behavior> behavior;
    LO6RS_DECLARE_CLASS(Holder, CObject);
};
LO6RS_BEGIN_CLASS(Holder, "Holder")
LO6RS_PROPERTY(plain, "Plain", shared_object_type<Plain>());
LO6RS_PROPERTY(behavior, "Behavior", shared_object_type<Behavior>());
LO6RS_END_CLASS()
struct Final final : CObject {
    LO6RS_DECLARE_CLASS(Final, CObject);
};
LO6RS_BEGIN_CLASS(Final, "Final")
LO6RS_END_CLASS()
struct Unsupported : CObject {
    explicit Unsupported(int) {}
    LO6RS_DECLARE_CLASS_NO_BRIDGES(Unsupported, CObject);
};
LO6RS_BEGIN_CLASS(Unsupported, "Unsupported")
LO6RS_END_CLASS()

void replace_all(std::string& text, std::string_view from, std::string_view to) {
    for (std::size_t pos = 0; (pos = text.find(from, pos)) != std::string::npos; pos += to.size())
        text.replace(pos, from.size(), to);
}
const CClassInfo& define_runtime(std::string_view name, const CClassInfo& base) {
    auto cls = std::make_unique<CRuntimeDefinedClass>(Name{name, name}, &base);
    cls->add_runtime_property(Name{"extra", "Extra"}, integer_type<int>(0, 100, 7));
    cls->implement_method(
        "score_n", [](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
            CHECK(self.read_only());
            return self.read().class_info().property("extra").get<int>(self.read()) +
                   memory::any_cast<int>(args.at(0));
        });
    return register_runtime_class(std::move(cls));
}
void recovery(const CClassInfo& runtime_info) {
    const auto count = class_registry().size();
    Holder source;
    source.plain = std::make_shared<Plain>();
    source.behavior = std::dynamic_pointer_cast<Behavior>(memory::share(runtime_info.create()));
    source.behavior->value = 12;
    Context c;
    c.unknown_classes = UnknownClassPolicy::PRESERVE;
    c.unknown_fields = UnknownFieldPolicy::PRESERVE;
    c.allow_graph_class = [](const CClassInfo& info) {
        return &info == &Holder::static_class_info();
    };
    c.allow_unknown_graph_class = [](std::string_view name, const CClassInfo& base) {
        return (name == "Missing plain" && &base == &Plain::static_class_info()) ||
               (name == "Missing behavior" && &base == &Behavior::static_class_info());
    };
    for (const auto* f : {&format<Text>(), &format<CLegacyText>()}) {
        std::ostringstream output;
        write_graph(output, source, *f);
        auto text = output.str();
        replace_all(text, "\"Plain\"", "\"Missing plain\"");
        // "Plain" is also a property name. Restore that field's spelling.
        replace_all(text, "\"Missing plain\" =", "\"Plain\" =");
        replace_all(text, "\"Missing plain\"=", "\"Plain\"=");
        replace_all(text, "\"RuntimeBehavior\"", "\"Missing behavior\"");
        std::istringstream strict(text);
        rejects([&] { read_graph(strict, *f); });
        std::istringstream input(text);
        auto graph = read_graph(input, *f, c);
        auto& holder = dynamic_cast<Holder&>(graph.root());
        CHECK(holder.plain && holder.behavior && holder.behavior->value == 12);
        CHECK(holder.behavior->generic_data()->unknown_class_name == "Missing behavior");
        CHECK(holder.plain->generic_data()->unknown_class_name == "Missing plain");
        CHECK(holder.plain->generic_data()->unknown_class !=
              holder.behavior->generic_data()->unknown_class);
        CHECK(holder.behavior->generic_properties().size() == 1);
        rejects([&] { holder.behavior->score(1); });
        CHECK(holder.behavior->score() == 12);
        std::ostringstream roundtrip;
        write_graph(roundtrip, graph, *f, c);
        CHECK(roundtrip.str() == text);
        std::ostringstream denied;
        auto reject = c;
        reject.allow_unknown_graph_class = {};
        rejects([&] { write_graph(denied, graph, *f, reject); });
        CHECK(denied.str().empty());
        std::istringstream denied_input(text);
        rejects([&] { read_graph(denied_input, *f, reject); });
        editor::Session session;
        session.select(*holder.behavior);
        auto& duplicate = dynamic_cast<Behavior&>(session.duplicate("copy"));
        CHECK(duplicate.value == 12 && duplicate.generic_data()->unknown_class ==
                                           holder.behavior->generic_data()->unknown_class);
        rejects([&] { duplicate.score(1); });
        CHECK(duplicate.generic_properties().size() == 1);
        CHECK(class_registry().size() == count);
    }
    std::ostringstream tree;
    write_tree(tree, source, format<Text>());
    auto text = tree.str();
    replace_all(text, "\"Plain\" {", "\"Missing plain\" {");
    replace_all(text, "\"RuntimeBehavior\" {", "\"Missing behavior\" {");
    std::istringstream input(text);
    auto root = read_tree(input, format<Text>(), c);
    auto& holder = dynamic_cast<Holder&>(*root);
    CHECK(holder.behavior && holder.behavior->score() == 12);
    rejects([&] { holder.behavior->score(1); });
    std::ostringstream roundtrip;
    write_tree(roundtrip, holder, format<Text>(), c);
    CHECK(roundtrip.str() == text);
}
int main() {
    try {
        const auto count = class_registry().size();
        auto plain = Plain::lo6rs_make_unknown();
        CHECK(dynamic_cast<Plain*>(plain.get()));
        CHECK(&plain->class_info() == &Plain::static_class_info());
        auto b = Behavior::lo6rs_make_unknown();
        auto& unknown = dynamic_cast<Behavior&>(*b);
        CHECK(unknown.score() == 4);
        unknown.adjust(2);
        CHECK(unknown.score() == 6);
        rejects([&] { unknown.score(1); });
        CHECK(class_registry().size() == count);
        rejects([] { Final::lo6rs_make_unknown(); });
        rejects([] { Unsupported::lo6rs_make_unknown(); });
        rejects([] { Incomplete::lo6rs_make_unknown(); });
        auto missing = std::make_unique<CRuntimeDefinedClass>(Name{"Missing", "Missing"},
                                                              &Behavior::static_class_info());
        rejects([&] { register_runtime_class(std::move(missing)); });
        const auto& info = define_runtime("RuntimeBehavior", Behavior::static_class_info());
        auto obj = info.create();
        auto& runtime = dynamic_cast<Behavior&>(*obj);
        CHECK(runtime.score(3) == 10);
        runtime.adjust(8);
        CHECK(runtime.score() == 12);
        CHECK(&runtime.class_info() == &info);
        recovery(info);
        const auto& derived_info = define_runtime("RuntimeDerived", Derived::static_class_info());
        auto d = derived_info.create();
        auto& derived = dynamic_cast<Derived&>(*d);
        CHECK(derived.score(2) == 9 && derived.bonus() == 2);
        derived.adjust(3);
        CHECK(static_cast<Behavior&>(derived).score() == 7);
        auto u = Derived::lo6rs_make_unknown();
        CHECK(dynamic_cast<Derived&>(*u).bonus() == 2);
        rejects([&] { dynamic_cast<Behavior&>(*u).score(3); });
        auto p = std::make_unique<CRuntimeDefinedClass>(Name{"RuntimePlain", "Runtime plain"},
                                                        &Plain::static_class_info());
        const auto* pinfo = &register_runtime_class(std::move(p));
        CHECK(dynamic_cast<Plain*>(pinfo->create().get()));
        for (const auto* base :
             {&Final::static_class_info(), &Unsupported::static_class_info(),
              &Incomplete::static_class_info(), &CUnknownObject::static_class_info()}) {
            auto forbidden = std::make_unique<CRuntimeDefinedClass>(
                Name{"RuntimeForbidden", "Runtime forbidden"}, base);
            rejects([&] { register_runtime_class(std::move(forbidden)); });
        }
        CHECK(CUnknownObject::static_class_info().recovery_only());
        rejects([] { CUnknownObject::static_class_info().create(); });
        editor::Session session;
        rejects([&] { session.create("lo6rs::CUnknownObject", "forbidden"); });
        std::cout << "generated bridges PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
