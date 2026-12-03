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
struct Sample : CObject {
    int x = 1, y = 2, id = 7, normal = 4;
    std::vector<int> locked{1, 2};
    LO6RS_DECLARE_CLASS(Sample, CObject);
};
LO6RS_BEGIN_CLASS(Sample, "Sample")
LO6RS_PRESENTED_PROPERTY(x, "X", PropertyPresentation::hidden, integer_type<int>(0, 10));
LO6RS_PRESENTED_PROPERTY(y, "Y", PropertyPresentation::hidden, integer_type<int>(0, 10));
LO6RS_PRESENTED_PROPERTY(id, "ID", PropertyPresentation::non_editable, integer_type<int>());
LO6RS_PRESENTED_PROPERTY(locked, "Locked", PropertyPresentation::non_editable,
                         sequence_type<int>(integer_type<int>()));
LO6RS_PROPERTY(normal, "Normal", integer_type<int>());
LO6RS_END_CLASS()
struct Child : Sample {
    LO6RS_DECLARE_CLASS(Child, Sample);
};
LO6RS_BEGIN_CLASS(Child, "Child") LO6RS_END_CLASS() struct TestBackend : Backend {
    std::vector<std::optional<std::string>> inputs;
    std::size_t count = 0;
    void present(Session&) override {}
    std::optional<std::string> prompt(const CProperty&, std::string_view) override {
        return inputs.at(count++);
    }
};
int main() try {
    Sample sample;
    EditorRegistry registry;
    auto& cls = sample.class_info();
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
        [&](const Session& session, Backend&) -> std::optional<std::vector<memory::any>> {
            CHECK(session.composite_text("custom").size() == 2);
            if (cancel)
                return std::nullopt;
            return std::vector<memory::any>{3, 4};
        });
    Session s(nullptr, &registry);
    s.select(sample);
    CHECK(s.fields().size() == 3 && !s.editable("id") && s.editable("normal"));
    THROWS(s.text("x"));
    THROWS(s.edit("x", 8));
    THROWS(s.reset("x"));
    THROWS(s.edit("id", 8));
    THROWS(s.reset("id"));
    THROWS(s.edit_text("id", "8"));
    THROWS(s.insert_element("locked", 0, 3));
    THROWS(s.erase_element("locked", 0));
    THROWS(s.edit_path("locked", {0}, 8));
    std::istringstream input("5 6");
    s.edit_composite_text("position", input);
    CHECK(sample.x == 5 && sample.y == 6 && s.undo() && sample.x == 1 && sample.y == 2);
    CHECK(s.redo() && sample.x == 5 && sample.y == 6);
    THROWS(s.edit_composite("position", {8, 99}));
    CHECK(sample.x == 5 && sample.y == 6);
    THROWS(s.edit_composite("position", {8, 9},
                            [] { throw std::runtime_error("application rejected"); }));
    CHECK(sample.x == 5 && sample.y == 6);
    THROWS(s.edit_composite("position", {1}));
    std::istringstream extra("1 2 3");
    THROWS(s.edit_composite_text("position", extra));
    CommandModel commands(s);
    CHECK(commands.execute("set-composite position 2 3").message.empty());
    CHECK(sample.x == 2 && sample.y == 3);
    CHECK(!commands.execute("set x 9").message.empty());
    CHECK(s.composite_text("position") == std::vector<std::string>({"2", "3"}));
    TestBackend backend;
    CHECK(!s.edit_composite_interactively("custom", backend) && sample.x == 2 && sample.y == 3);
    cancel = false;
    CHECK(s.edit_composite_interactively("custom", backend) && sample.x == 3 && sample.y == 4);
    CHECK(s.undo() && sample.x == 2 && sample.y == 3);
    backend.inputs = {"5", std::nullopt};
    CHECK(!s.edit_composite_interactively("position", backend) && sample.x == 2 && sample.y == 3);
    backend.inputs = {"5", "6"};
    backend.count = 0;
    CHECK(s.edit_composite_interactively("position", backend) && sample.x == 5 && sample.y == 6);
    CHECK(s.undo() && sample.x == 2 && sample.y == 3);
    s.select(std::as_const(sample));
    THROWS(s.edit_composite("position", {8, 9}));
    THROWS(s.edit_composite_interactively("custom", backend));
    CHECK(!s.editable("normal"));
    Child child;
    s.select(child);
    s.edit_composite("position", {9, 10});
    CHECK(child.x == 9 && child.y == 10);
    cls.property("id").set(sample, 42);
    cls.property("x").set(sample, 7);
    scripting::Session script;
    auto t = script.bind(sample);
    script.set(t, "x", 8.0);
    for (auto f : serialization::formats()) {
        std::stringstream bytes;
        serialization::write_object(bytes, sample, *f);
        Sample copy;
        serialization::read_object(bytes, copy, *f);
        CHECK(copy.x == 8 && copy.y == 3 && copy.id == 42 && copy.locked == sample.locked);
    }
    auto e = enum_type<int>({{0, {"seekingFood"}}, {1, {"maxHP", "Maximum HP"}}}, 1);
    CHECK(e->choices()[0].human == "Seeking Food" && e->choices()[1].human == "Maximum HP");
    THROWS(enum_type<int>({{0, {"idle"}}, {1, {"other", "Idle"}}}));
    THROWS(Name(""));
    for (auto f : serialization::formats()) {
        std::stringstream bytes;
        int n = 0;
        e->write(bytes, &n, *f, {});
        n = 1;
        e->read(bytes, &n, *f, {});
        CHECK(n == 0);
    }
    std::vector<Parameter> signature{{integer_type<int>(0, 10), Passing::value, "a", {}},
                                     {integer_type<int>(0, 10), Passing::value, "b", memory::any(3)}};
    int called = 0;
    auto callback = [&](const scripting::Array& a) -> scripting::Value {
        ++called;
        return std::get<double>(a[0]) + std::get<double>(a[1]);
    };
    CHECK(memory::any_cast<int>(
              script.invoke_callable(callback, *integer_type<int>(0, 20), signature, {4})) == 7);
    THROWS(script.invoke_callable(callback, *integer_type<int>(), signature, {}));
    THROWS(script.invoke_callable(callback, *integer_type<int>(), signature, {11}));
    CHECK(called == 1);
    THROWS(script.invoke_callable(callback, *integer_type<int>(0, 5), signature, {4}));
    THROWS(script.invoke_callable({}, *integer_type<int>(), signature, {4}));
    THROWS(script.invoke_callable(callback, *void_type(), signature, {4}));
    CHECK(!script
               .invoke_callable(
                   [](const scripting::Array&) -> scripting::Value { return std::monostate{}; },
                   *void_type(), {}, {})
               .has_value());
    auto broken = signature;
    broken[1].passing = Passing::mutable_reference;
    THROWS(script.invoke_callable(callback, *integer_type<int>(), broken, {4}));
    broken = signature;
    broken[1].internal_name = "a";
    THROWS(script.invoke_callable(callback, *integer_type<int>(), broken, {4}));
    broken = signature;
    broken[0].default_value = 1;
    broken[1].default_value.reset();
    THROWS(script.invoke_callable(callback, *integer_type<int>(), broken, {4}));
    std::cout << "presentation and composites PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
