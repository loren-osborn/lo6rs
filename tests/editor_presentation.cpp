#include <lo6rs/lo6rs.hpp>
#include <lo6rs/metadata.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::editor;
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
struct CSample : CObject {
    int x = 1, y = 2, id = 7, normal = 4;
    std::vector<int> locked{1, 2};
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PRESENTED_PROPERTY(x, "X", PropertyPresentation::HIDDEN, integer_type<int>(0, 10));
LO6RS_PRESENTED_PROPERTY(y, "Y", PropertyPresentation::HIDDEN, integer_type<int>(0, 10));
LO6RS_PRESENTED_PROPERTY(id, "ID", PropertyPresentation::NON_EDITABLE, integer_type<int>());
LO6RS_PRESENTED_PROPERTY(locked, "Locked", PropertyPresentation::NON_EDITABLE,
                         sequence_type<int>(integer_type<int>()));
LO6RS_PROPERTY(normal, "Normal", integer_type<int>());
LO6RS_END_CLASS()
struct CChild : CSample {
    LO6RS_DECLARE_CLASS(CChild, CSample);
};
LO6RS_BEGIN_CLASS_NAMED(CChild, "Child", "Child") LO6RS_END_CLASS() struct CTestBackend : CBackend {
    std::vector<std::optional<std::string>> inputs;
    std::size_t count = 0;
    void present(CSession&) override {}
    std::optional<std::string> prompt(const CProperty&, std::string_view) override {
        return inputs.at(count++);
    }
};
int main() try {
    CSample sample;
    CEditorRegistry registry;
    auto& cls = sample.classInfo();
    registry.composite(cls, {"position"}, {"x", "y"});
    THROWS(registry.composite(cls, {"position"}, {"x"}));
    THROWS(registry.composite(cls, {"normal"}, {"x"}));
    THROWS(registry.composite(cls, {"bad"}, {"id"}));
    THROWS(registry.composite(cls, {"bad"}, {"x", "x"}));
    THROWS(registry.composite(cls, {"bad"}, {}));
    THROWS(registry.composite(cls, {"bad"}, {"absent"}));
    bool cancel = true;
    registry.composite(
        cls, {"custom"}, {"x", "y"},
        [&](const CSession& session, CBackend&) -> std::optional<std::vector<memory::any>> {
            CHECK(session.compositeText("custom").size() == 2);
            if (cancel)
                return std::nullopt;
            return std::vector<memory::any>{3, 4};
        });
    CSession s(nullptr, &registry);
    s.select(sample);
    CHECK(s.fields().size() == 3 && !s.editable("id") && s.editable("normal"));
    THROWS(s.text("x"));
    THROWS(s.edit("x", 8));
    THROWS(s.reset("x"));
    THROWS(s.edit("id", 8));
    THROWS(s.reset("id"));
    THROWS(s.editText("id", "8"));
    THROWS(s.insertElement("locked", 0, 3));
    THROWS(s.eraseElement("locked", 0));
    THROWS(s.editPath("locked", {0}, 8));
    std::istringstream input("5 6");
    s.editCompositeText("position", input);
    CHECK(sample.x == 5 && sample.y == 6 && s.undo() && sample.x == 1 && sample.y == 2);
    CHECK(s.redo() && sample.x == 5 && sample.y == 6);
    THROWS(s.editComposite("position", {8, 99}));
    CHECK(sample.x == 5 && sample.y == 6);
    THROWS(s.editComposite("position", {8, 9},
                            [] { throw std::runtime_error("application rejected"); }));
    CHECK(sample.x == 5 && sample.y == 6);
    THROWS(s.editComposite("position", {1}));
    std::istringstream extra("1 2 3");
    THROWS(s.editCompositeText("position", extra));
    CCommandModel commands(s);
    CHECK(commands.execute("set-composite position 2 3").m_message.empty());
    CHECK(sample.x == 2 && sample.y == 3);
    CHECK(!commands.execute("set x 9").m_message.empty());
    CHECK(s.compositeText("position") == std::vector<std::string>({"2", "3"}));
    CTestBackend backend;
    CHECK(!s.editCompositeInteractively("custom", backend) && sample.x == 2 && sample.y == 3);
    cancel = false;
    CHECK(s.editCompositeInteractively("custom", backend) && sample.x == 3 && sample.y == 4);
    CHECK(s.undo() && sample.x == 2 && sample.y == 3);
    backend.inputs = {"5", std::nullopt};
    CHECK(!s.editCompositeInteractively("position", backend) && sample.x == 2 && sample.y == 3);
    backend.inputs = {"5", "6"};
    backend.count = 0;
    CHECK(s.editCompositeInteractively("position", backend) && sample.x == 5 && sample.y == 6);
    CHECK(s.undo() && sample.x == 2 && sample.y == 3);
    s.select(std::as_const(sample));
    THROWS(s.editComposite("position", {8, 9}));
    THROWS(s.editCompositeInteractively("custom", backend));
    CHECK(!s.editable("normal"));
    CChild child;
    s.select(child);
    s.editComposite("position", {9, 10});
    CHECK(child.x == 9 && child.y == 10);
    cls.property("id").set(sample, 42);
    cls.property("x").set(sample, 7);
    scripting::CSession script;
    auto t = script.bind(sample);
    script.set(t, "x", 8.0);
    for (auto f : serialization::formats()) {
        std::stringstream bytes;
        serialization::write_object(bytes, sample, *f);
        CSample copy;
        serialization::read_object(bytes, copy, *f);
        CHECK(copy.x == 8 && copy.y == 3 && copy.id == 42 && copy.locked == sample.locked);
    }
    auto e = enum_type<int>({{0, {"seekingFood"}}, {1, {"maxHP", "Maximum HP"}}}, 1);
    CHECK(e->choices()[0].m_human == "Seeking Food" && e->choices()[1].m_human == "Maximum HP");
    THROWS(enum_type<int>({{0, {"idle"}}, {1, {"other", "Idle"}}}));
    THROWS(CName(""));
    for (auto f : serialization::formats()) {
        std::stringstream bytes;
        int n = 0;
        e->write(bytes, &n, *f, {});
        n = 1;
        e->read(bytes, &n, *f, {});
        CHECK(n == 0);
    }
    std::vector<CParameter> signature{
        {integer_type<int>(0, 10), Passing::VALUE, "a", {}},
        {integer_type<int>(0, 10), Passing::VALUE, "b", memory::any(3)}};
    int called = 0;
    auto callback = [&](const scripting::Array& a) -> scripting::CValue {
        ++called;
        return std::get<double>(a[0]) + std::get<double>(a[1]);
    };
    CHECK(memory::any_cast<int>(
              script.invokeCallable(callback, *integer_type<int>(0, 20), signature, {4})) == 7);
    THROWS(script.invokeCallable(callback, *integer_type<int>(), signature, {}));
    THROWS(script.invokeCallable(callback, *integer_type<int>(), signature, {11}));
    CHECK(called == 1);
    THROWS(script.invokeCallable(callback, *integer_type<int>(0, 5), signature, {4}));
    THROWS(script.invokeCallable({}, *integer_type<int>(), signature, {4}));
    THROWS(script.invokeCallable(callback, *void_type(), signature, {4}));
    CHECK(!script
               .invokeCallable(
                   [](const scripting::Array&) -> scripting::CValue { return std::monostate{}; },
                   *void_type(), {}, {})
               .has_value());
    auto broken = signature;
    broken[1].m_passing = Passing::MUTABLE_REFERENCE;
    THROWS(script.invokeCallable(callback, *integer_type<int>(), broken, {4}));
    broken = signature;
    broken[1].m_internalName = "a";
    THROWS(script.invokeCallable(callback, *integer_type<int>(), broken, {4}));
    broken = signature;
    broken[0].m_defaultValue = 1;
    broken[1].m_defaultValue.reset();
    THROWS(script.invokeCallable(callback, *integer_type<int>(), broken, {4}));
    std::cout << "presentation and composites PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
