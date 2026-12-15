#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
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
struct CPlain : CObject {
    int m_value = 4;
    LO6RS_DECLARE_CLASS(CPlain, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CPlain, "Plain", "Plain")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_END_CLASS()
struct CBehavior : CPlain {
    virtual int score(int n) const = 0;
    virtual void adjust(int n) {
        m_value += n;
    }
    virtual int score() const {
        return m_value;
    }
    LO6RS_DECLARE_CLASS(CBehavior, CPlain);
};
// A reusable effective native contract, composed by a derived class below.
// Policy aliases must expand before the runtime-specific token-paste pass.
#define LO6RS_TEST_FALLBACK_POLICY fallback_allowed
#define LO6RS_TEST_REQUIRED_POLICY required
// The selector must recognize only the two policy tokens, not Boolean or
// numeric spellings that could collide with its internal implementation IDs.
static_assert(LO6RS_DETAIL_RUNTIME_POLICY(LO6RS_TEST_REQUIRED_POLICY) == 1);
static_assert(LO6RS_DETAIL_RUNTIME_POLICY(LO6RS_TEST_FALLBACK_POLICY) == 2);
static_assert(LO6RS_DETAIL_RUNTIME_POLICY(true) == 0);
static_assert(LO6RS_DETAIL_RUNTIME_POLICY(false) == 0);
static_assert(LO6RS_DETAIL_RUNTIME_POLICY(unknown_policy) == 0);
static_assert(LO6RS_DETAIL_RUNTIME_POLICY(0) == 0);
static_assert(LO6RS_DETAIL_RUNTIME_POLICY(1) == 0);
static_assert(LO6RS_DETAIL_RUNTIME_POLICY(2) == 0);
#define LO6RS_TEST_BEHAVIOR_METHODS(X)                                                             \
    X(                                                                                             \
        LO6RS_TEST_REQUIRED_POLICY, int, score, "score_n", ([[maybe_unused]] int n), const, (n),   \
        "Score N",                                                                                 \
        {                                                                                          \
            static_assert(!std::derived_from<std::remove_cvref_t<decltype(*this)>,                 \
                                             CRuntimeDefined<Lo6rsSelf>>,                          \
                          "required runtime override must not emit its unknown fallback");         \
            throw std::logic_error("unknown behavior");                                            \
        },                                                                                         \
        integer_type<int>(), integer_type<int>())                                                  \
    X(                                                                                             \
        fallback_allowed, void, adjust, "adjust", (int n), , (n), "Adjust",                        \
        { Lo6rsSelf::adjust(n); }, void_type(), integer_type<int>())                               \
    X(                                                                                             \
        fallback_allowed, int, score, "score", (), const, (), "Score",                             \
        { return Lo6rsSelf::score(); }, integer_type<int>())
LO6RS_BEGIN_CLASS_NAMED(CBehavior, "Behavior", "Behavior")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X) LO6RS_TEST_BEHAVIOR_METHODS(X)
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
struct CDerived : CBehavior {
    virtual int bonus() const {
        return 2;
    }
    LO6RS_DECLARE_CLASS(CDerived, CBehavior);
};
LO6RS_BEGIN_CLASS_NAMED(CDerived, "Derived", "Derived")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X)                                                            \
    LO6RS_TEST_BEHAVIOR_METHODS(X)                                                                 \
    X(                                                                                             \
        LO6RS_TEST_FALLBACK_POLICY, int, bonus, "bonus", (), const, (), "Bonus",                   \
        { return Lo6rsSelf::bonus(); }, integer_type<int>())
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
#undef LO6RS_TEST_BEHAVIOR_METHODS
#undef LO6RS_TEST_FALLBACK_POLICY
#undef LO6RS_TEST_REQUIRED_POLICY
struct CIncomplete : CBehavior {
    int score(int n) const override {
        return n;
    }
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CIncomplete, CBehavior);
};
LO6RS_BEGIN_CLASS_NAMED(CIncomplete, "Incomplete", "Incomplete")
LO6RS_END_CLASS()
struct CHolder : CObject {
    std::shared_ptr<CPlain> m_pPlain;
    std::shared_ptr<CBehavior> m_pBehavior;
    LO6RS_DECLARE_CLASS(CHolder, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CHolder, "Holder", "Holder")
LO6RS_PROPERTY_NAMED(m_pPlain, "plain", "Plain", shared_object_type<CPlain>());
LO6RS_PROPERTY_NAMED(m_pBehavior, "behavior", "Behavior", shared_object_type<CBehavior>());
LO6RS_END_CLASS()
struct CFinal final : CObject {
    LO6RS_DECLARE_CLASS(CFinal, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CFinal, "Final", "Final")
LO6RS_END_CLASS()
struct CUnsupported : CObject {
    explicit CUnsupported(int) {}
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CUnsupported, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CUnsupported, "Unsupported", "Unsupported")
LO6RS_END_CLASS()

void replace_all(std::string& text, std::string_view from, std::string_view to) {
    for (std::size_t pos = 0; (pos = text.find(from, pos)) != std::string::npos; pos += to.size())
        text.replace(pos, from.size(), to);
}
const CClassInfo& define_runtime(std::string_view name, const CClassInfo& base) {
    auto cls_ptr = std::make_unique<CRuntimeDefinedClass>(CName{name, name}, &base);
    cls_ptr->addRuntimeProperty(CName{"extra", "Extra"}, integer_type<int>(0, 100, 7));
    cls_ptr->implementMethod(
        "score_n", [](CObjectView self, const std::vector<memory::any>& args) -> memory::any {
            LO6RS_TEST_CHECK(self.readOnly());
            return self.read().GetClassInfo().property("extra").get<int>(self.read()) +
                   memory::any_cast<int>(args.at(0));
        });
    return register_runtime_class(std::move(cls_ptr));
}
void recovery(const CClassInfo& runtime_info) {
    const auto count = class_registry().size();
    CHolder source;
    source.m_pPlain = std::make_shared<CPlain>();
    source.m_pBehavior = std::dynamic_pointer_cast<CBehavior>(memory::share(runtime_info.create()));
    source.m_pBehavior->m_value = 12;
    CContext c;
    c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    c.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    c.policy().m_allowGraphClass = [](const CClassInfo& info) {
        return &info == &CHolder::GetStaticClassInfo();
    };
    c.policy().m_allowUnknownGraphClass = [](std::string_view name, const CClassInfo& base) {
        return (name == "Missing plain" && &base == &CPlain::GetStaticClassInfo()) ||
               (name == "Missing behavior" && &base == &CBehavior::GetStaticClassInfo());
    };
    for (const auto* f_ptr : {&format<CText>(), &format<CLegacyText>()}) {
        std::ostringstream output;
        write_graph(output, source, *f_ptr);
        auto text = output.str();
        replace_all(text, "\"Plain\"", "\"Missing plain\"");
        // "Plain" is also a property name. Restore that field's spelling.
        replace_all(text, "\"Missing plain\" =", "\"Plain\" =");
        replace_all(text, "\"Missing plain\"=", "\"Plain\"=");
        replace_all(text, "\"RuntimeBehavior\"", "\"Missing behavior\"");
        std::istringstream strict(text);
        rejects([&] { read_graph(strict, *f_ptr); });
        std::istringstream input(text);
        auto graph = read_graph(input, *f_ptr, c);
        auto& holder = dynamic_cast<CHolder&>(graph.root());
        LO6RS_TEST_CHECK(holder.m_pPlain && holder.m_pBehavior &&
                         holder.m_pBehavior->m_value == 12);
        LO6RS_TEST_CHECK(holder.m_pBehavior->genericData()->m_unknownClassName ==
                         "Missing behavior");
        LO6RS_TEST_CHECK(holder.m_pPlain->genericData()->m_unknownClassName == "Missing plain");
        LO6RS_TEST_CHECK(holder.m_pPlain->genericData()->m_pUnknownClass !=
                         holder.m_pBehavior->genericData()->m_pUnknownClass);
        LO6RS_TEST_CHECK(holder.m_pBehavior->genericProperties().size() == 1);
        rejects([&] { holder.m_pBehavior->score(1); });
        LO6RS_TEST_CHECK(holder.m_pBehavior->score() == 12);
        std::ostringstream roundtrip;
        write_graph(roundtrip, graph, *f_ptr, c);
        LO6RS_TEST_CHECK(roundtrip.str() == text);
        std::ostringstream denied;
        auto reject = c;
        reject.policy().m_allowUnknownGraphClass = {};
        rejects([&] { write_graph(denied, graph, *f_ptr, reject); });
        LO6RS_TEST_CHECK(denied.str().empty());
        std::istringstream denied_input(text);
        rejects([&] { read_graph(denied_input, *f_ptr, reject); });
        editor::CSession session;
        session.select(*holder.m_pBehavior);
        auto& duplicate = dynamic_cast<CBehavior&>(session.duplicate("copy"));
        LO6RS_TEST_CHECK(duplicate.m_value == 12 &&
                         duplicate.genericData()->m_pUnknownClass ==
                             holder.m_pBehavior->genericData()->m_pUnknownClass);
        rejects([&] { duplicate.score(1); });
        LO6RS_TEST_CHECK(duplicate.genericProperties().size() == 1);
        LO6RS_TEST_CHECK(class_registry().size() == count);
    }
    std::ostringstream tree;
    write_tree(tree, source, format<CText>());
    auto text = tree.str();
    replace_all(text, "\"Plain\" {", "\"Missing plain\" {");
    replace_all(text, "\"RuntimeBehavior\" {", "\"Missing behavior\" {");
    std::istringstream input(text);
    auto root_ptr = read_tree(input, format<CText>(), c);
    auto& holder = dynamic_cast<CHolder&>(*root_ptr);
    LO6RS_TEST_CHECK(holder.m_pBehavior && holder.m_pBehavior->score() == 12);
    rejects([&] { holder.m_pBehavior->score(1); });
    std::ostringstream roundtrip;
    write_tree(roundtrip, holder, format<CText>(), c);
    LO6RS_TEST_CHECK(roundtrip.str() == text);
}
int main() {
    try {
        const auto count = class_registry().size();
        auto plain_ptr = CPlain::lo6rsMakeUnknown();
        LO6RS_TEST_CHECK(dynamic_cast<CPlain*>(plain_ptr.get()));
        LO6RS_TEST_CHECK(&plain_ptr->GetClassInfo() == &CPlain::GetStaticClassInfo());
        auto b_ptr = CBehavior::lo6rsMakeUnknown();
        auto& unknown = dynamic_cast<CBehavior&>(*b_ptr);
        LO6RS_TEST_CHECK(unknown.score() == 4);
        unknown.adjust(2);
        LO6RS_TEST_CHECK(unknown.score() == 6);
        rejects([&] { unknown.score(1); });
        LO6RS_TEST_CHECK(class_registry().size() == count);
        rejects([] { CFinal::lo6rsMakeUnknown(); });
        rejects([] { CUnsupported::lo6rsMakeUnknown(); });
        rejects([] { CIncomplete::lo6rsMakeUnknown(); });
        auto missing_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"Missing", "Missing"},
                                                                  &CBehavior::GetStaticClassInfo());
        rejects([&] { register_runtime_class(std::move(missing_ptr)); });
        const auto& info = define_runtime("RuntimeBehavior", CBehavior::GetStaticClassInfo());
        auto obj_ptr = info.create();
        auto& runtime = dynamic_cast<CBehavior&>(*obj_ptr);
        LO6RS_TEST_CHECK(runtime.score(3) == 10);
        runtime.adjust(8);
        LO6RS_TEST_CHECK(runtime.score() == 12);
        LO6RS_TEST_CHECK(&runtime.GetClassInfo() == &info);
        recovery(info);
        const auto& derived_info = define_runtime("RuntimeDerived", CDerived::GetStaticClassInfo());
        auto d_ptr = derived_info.create();
        auto& derived = dynamic_cast<CDerived&>(*d_ptr);
        LO6RS_TEST_CHECK(derived.score(2) == 9 && derived.bonus() == 2);
        derived.adjust(3);
        LO6RS_TEST_CHECK(static_cast<CBehavior&>(derived).score() == 7);
        auto u_ptr = CDerived::lo6rsMakeUnknown();
        LO6RS_TEST_CHECK(dynamic_cast<CDerived&>(*u_ptr).bonus() == 2);
        rejects([&] { dynamic_cast<CBehavior&>(*u_ptr).score(3); });
        auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
            CName{"RuntimePlain", "Runtime plain"}, &CPlain::GetStaticClassInfo());
        const auto* pinfo_ptr = &register_runtime_class(std::move(definition_ptr));
        LO6RS_TEST_CHECK(dynamic_cast<CPlain*>(pinfo_ptr->create().get()));
        for (const auto* base_ptr :
             {&CFinal::GetStaticClassInfo(), &CUnsupported::GetStaticClassInfo(),
              &CIncomplete::GetStaticClassInfo(), &CUnknownObject::GetStaticClassInfo()}) {
            auto forbidden_ptr = std::make_unique<CRuntimeDefinedClass>(
                CName{"RuntimeForbidden", "Runtime forbidden"}, base_ptr);
            rejects([&] { register_runtime_class(std::move(forbidden_ptr)); });
        }
        LO6RS_TEST_CHECK(CUnknownObject::GetStaticClassInfo().recoveryOnly());
        rejects([] { CUnknownObject::GetStaticClassInfo().create(); });
        editor::CSession session;
        rejects([&] { session.create("lo6rs::CUnknownObject", "forbidden"); });
        std::cout << "generated bridges PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
