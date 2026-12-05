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
    auto pCls = std::make_unique<CRuntimeDefinedClass>(CName{name, name}, &base);
    pCls->addRuntimeProperty(CName{"extra", "Extra"}, integer_type<int>(0, 100, 7));
    pCls->implementMethod(
        "score_n", [](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
            CHECK(self.readOnly());
            return self.read().classInfo().property("extra").get<int>(self.read()) +
                   memory::any_cast<int>(args.at(0));
        });
    return register_runtime_class(std::move(pCls));
}
void recovery(const CClassInfo& runtime_info) {
    const auto count = class_registry().size();
    Holder source;
    source.plain = std::make_shared<Plain>();
    source.behavior = std::dynamic_pointer_cast<Behavior>(memory::share(runtime_info.create()));
    source.behavior->value = 12;
    CContext c;
    c.m_unknownClasses = UnknownClassPolicy::PRESERVE;
    c.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    c.m_allowGraphClass = [](const CClassInfo& info) {
        return &info == &Holder::staticClassInfo();
    };
    c.m_allowUnknownGraphClass = [](std::string_view name, const CClassInfo& base) {
        return (name == "Missing plain" && &base == &Plain::staticClassInfo()) ||
               (name == "Missing behavior" && &base == &Behavior::staticClassInfo());
    };
    for (const auto* pF : {&format<CText>(), &format<CLegacyText>()}) {
        std::ostringstream output;
        write_graph(output, source, *pF);
        auto text = output.str();
        replace_all(text, "\"Plain\"", "\"Missing plain\"");
        // "Plain" is also a property name. Restore that field's spelling.
        replace_all(text, "\"Missing plain\" =", "\"Plain\" =");
        replace_all(text, "\"Missing plain\"=", "\"Plain\"=");
        replace_all(text, "\"RuntimeBehavior\"", "\"Missing behavior\"");
        std::istringstream strict(text);
        rejects([&] { read_graph(strict, *pF); });
        std::istringstream input(text);
        auto graph = read_graph(input, *pF, c);
        auto& holder = dynamic_cast<Holder&>(graph.root());
        CHECK(holder.plain && holder.behavior && holder.behavior->value == 12);
        CHECK(holder.behavior->genericData()->m_unknownClassName == "Missing behavior");
        CHECK(holder.plain->genericData()->m_unknownClassName == "Missing plain");
        CHECK(holder.plain->genericData()->m_pUnknownClass !=
              holder.behavior->genericData()->m_pUnknownClass);
        CHECK(holder.behavior->genericProperties().size() == 1);
        rejects([&] { holder.behavior->score(1); });
        CHECK(holder.behavior->score() == 12);
        std::ostringstream roundtrip;
        write_graph(roundtrip, graph, *pF, c);
        CHECK(roundtrip.str() == text);
        std::ostringstream denied;
        auto reject = c;
        reject.m_allowUnknownGraphClass = {};
        rejects([&] { write_graph(denied, graph, *pF, reject); });
        CHECK(denied.str().empty());
        std::istringstream denied_input(text);
        rejects([&] { read_graph(denied_input, *pF, reject); });
        editor::CSession session;
        session.select(*holder.behavior);
        auto& duplicate = dynamic_cast<Behavior&>(session.duplicate("copy"));
        CHECK(duplicate.value == 12 && duplicate.genericData()->m_pUnknownClass ==
                                           holder.behavior->genericData()->m_pUnknownClass);
        rejects([&] { duplicate.score(1); });
        CHECK(duplicate.genericProperties().size() == 1);
        CHECK(class_registry().size() == count);
    }
    std::ostringstream tree;
    write_tree(tree, source, format<CText>());
    auto text = tree.str();
    replace_all(text, "\"Plain\" {", "\"Missing plain\" {");
    replace_all(text, "\"RuntimeBehavior\" {", "\"Missing behavior\" {");
    std::istringstream input(text);
    auto root = read_tree(input, format<CText>(), c);
    auto& holder = dynamic_cast<Holder&>(*root);
    CHECK(holder.behavior && holder.behavior->score() == 12);
    rejects([&] { holder.behavior->score(1); });
    std::ostringstream roundtrip;
    write_tree(roundtrip, holder, format<CText>(), c);
    CHECK(roundtrip.str() == text);
}
int main() {
    try {
        const auto count = class_registry().size();
        auto plain = Plain::lo6rs_make_unknown();
        CHECK(dynamic_cast<Plain*>(plain.get()));
        CHECK(&plain->classInfo() == &Plain::staticClassInfo());
        auto pB = Behavior::lo6rs_make_unknown();
        auto& unknown = dynamic_cast<Behavior&>(*pB);
        CHECK(unknown.score() == 4);
        unknown.adjust(2);
        CHECK(unknown.score() == 6);
        rejects([&] { unknown.score(1); });
        CHECK(class_registry().size() == count);
        rejects([] { Final::lo6rs_make_unknown(); });
        rejects([] { Unsupported::lo6rs_make_unknown(); });
        rejects([] { Incomplete::lo6rs_make_unknown(); });
        auto pMissing = std::make_unique<CRuntimeDefinedClass>(CName{"Missing", "Missing"},
                                                              &Behavior::staticClassInfo());
        rejects([&] { register_runtime_class(std::move(pMissing)); });
        const auto& info = define_runtime("RuntimeBehavior", Behavior::staticClassInfo());
        auto pObj = info.create();
        auto& runtime = dynamic_cast<Behavior&>(*pObj);
        CHECK(runtime.score(3) == 10);
        runtime.adjust(8);
        CHECK(runtime.score() == 12);
        CHECK(&runtime.classInfo() == &info);
        recovery(info);
        const auto& derived_info = define_runtime("RuntimeDerived", Derived::staticClassInfo());
        auto pD = derived_info.create();
        auto& derived = dynamic_cast<Derived&>(*pD);
        CHECK(derived.score(2) == 9 && derived.bonus() == 2);
        derived.adjust(3);
        CHECK(static_cast<Behavior&>(derived).score() == 7);
        auto pU = Derived::lo6rs_make_unknown();
        CHECK(dynamic_cast<Derived&>(*pU).bonus() == 2);
        rejects([&] { dynamic_cast<Behavior&>(*pU).score(3); });
        auto pP = std::make_unique<CRuntimeDefinedClass>(CName{"RuntimePlain", "Runtime plain"},
                                                        &Plain::staticClassInfo());
        const auto* pPinfo = &register_runtime_class(std::move(pP));
        CHECK(dynamic_cast<Plain*>(pPinfo->create().get()));
        for (const auto* pBase :
             {&Final::staticClassInfo(), &Unsupported::staticClassInfo(),
              &Incomplete::staticClassInfo(), &CUnknownObject::staticClassInfo()}) {
            auto forbidden = std::make_unique<CRuntimeDefinedClass>(
                CName{"RuntimeForbidden", "Runtime forbidden"}, pBase);
            rejects([&] { register_runtime_class(std::move(forbidden)); });
        }
        CHECK(CUnknownObject::staticClassInfo().recoveryOnly());
        rejects([] { CUnknownObject::staticClassInfo().create(); });
        editor::CSession session;
        rejects([&] { session.create("lo6rs::CUnknownObject", "forbidden"); });
        std::cout << "generated bridges PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
