#include <lo6rs/lo6rs.hpp>
#include <lo6rs/metadata.hpp>
#include <iostream>

namespace lo6rs_test_editor_presentation {

using namespace lo6rs;
using namespace lo6rs::editor;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CSample : CObject {
    int m_x = 1, m_y = 2, m_id = 7, m_normal = 4;
    std::vector<int> m_locked{1, 2};
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PRESENTED_PROPERTY_NAMED(m_x, "x", "X", PropertyPresentation::HIDDEN,
                               integer_type<int>(0, 10));
LO6RS_PRESENTED_PROPERTY_NAMED(m_y, "y", "Y", PropertyPresentation::HIDDEN,
                               integer_type<int>(0, 10));
LO6RS_PRESENTED_PROPERTY_NAMED(m_id, "id", "ID", PropertyPresentation::NON_EDITABLE,
                               integer_type<int>());
LO6RS_PRESENTED_PROPERTY_NAMED(m_locked, "locked", "Locked", PropertyPresentation::NON_EDITABLE,
                               sequence_type<int>(integer_type<int>()));
LO6RS_PROPERTY_NAMED(m_normal, "normal", "Normal", integer_type<int>());
LO6RS_END_CLASS()
struct CChild : CSample {
    LO6RS_DECLARE_CLASS(CChild, CSample);
};
LO6RS_BEGIN_CLASS_NAMED(CChild, "Child", "Child") LO6RS_END_CLASS() struct CTestBackend : CBackend {
    std::vector<std::optional<std::string>> m_inputs;
    std::size_t m_count = 0;
    void present(CSession&) override {}
    std::optional<std::string> prompt(const CProperty&, std::string_view) override {
        return m_inputs.at(m_count++);
    }
};
int run() try {
    CSample sample;
    CEditorRegistry registry;
    auto& cls = sample.GetClassInfo();
    registry.composite(cls, {"position"}, {"x", "y"});
    const auto inherited = registry.composites(CChild::GetStaticClassInfo());
    LO6RS_TEST_CHECK(inherited.size() == 1);
    LO6RS_TEST_CHECK(inherited.front().m_owner.accessor() == &CSample::GetStaticClassInfo);
    LO6RS_TEST_CHECK(inherited.front().m_owner.get() == &cls);
    LO6RS_TEST_THROWS(registry.composite(cls, {"position"}, {"x"}));
    LO6RS_TEST_THROWS(registry.composite(cls, {"normal"}, {"x"}));
    LO6RS_TEST_THROWS(registry.composite(cls, {"bad"}, {"id"}));
    LO6RS_TEST_THROWS(registry.composite(cls, {"bad"}, {"x", "x"}));
    LO6RS_TEST_THROWS(registry.composite(cls, {"bad"}, {}));
    LO6RS_TEST_THROWS(registry.composite(cls, {"bad"}, {"absent"}));
    bool cancel_bool = true;
    registry.composite(
        cls, {"custom"}, {"x", "y"},
        [&](const CSession& session, CBackend&) -> std::optional<std::vector<memory::any>> {
            LO6RS_TEST_CHECK(session.compositeText("custom").size() == 2);
            if (cancel_bool)
                return std::nullopt;
            return std::vector<memory::any>{3, 4};
        });
    CSession s(nullptr, &registry);
    s.select(sample);
    LO6RS_TEST_CHECK(s.fields().size() == 3 && !s.editable("id") && s.editable("normal"));
    LO6RS_TEST_THROWS(s.text("x"));
    LO6RS_TEST_THROWS(s.edit("x", 8));
    LO6RS_TEST_THROWS(s.reset("x"));
    LO6RS_TEST_THROWS(s.edit("id", 8));
    LO6RS_TEST_THROWS(s.reset("id"));
    LO6RS_TEST_THROWS(s.editText("id", "8"));
    LO6RS_TEST_THROWS(s.insertElement("locked", 0, 3));
    LO6RS_TEST_THROWS(s.eraseElement("locked", 0));
    LO6RS_TEST_THROWS(s.editPath("locked", {0}, 8));
    std::istringstream input("5 6");
    s.editCompositeText("position", input);
    LO6RS_TEST_CHECK(sample.m_x == 5 && sample.m_y == 6 && s.undo() && sample.m_x == 1 &&
                     sample.m_y == 2);
    LO6RS_TEST_CHECK(s.redo() && sample.m_x == 5 && sample.m_y == 6);
    LO6RS_TEST_THROWS(s.editComposite("position", {8, 99}));
    LO6RS_TEST_CHECK(sample.m_x == 5 && sample.m_y == 6);
    LO6RS_TEST_THROWS(s.editComposite("position", {8, 9},
                                      [] { throw std::runtime_error("application rejected"); }));
    LO6RS_TEST_CHECK(sample.m_x == 5 && sample.m_y == 6);
    LO6RS_TEST_THROWS(s.editComposite("position", {1}));
    std::istringstream extra("1 2 3");
    LO6RS_TEST_THROWS(s.editCompositeText("position", extra));
    CCommandModel commands(s);
    LO6RS_TEST_CHECK(commands.execute("set-composite position 2 3").m_message.empty());
    LO6RS_TEST_CHECK(sample.m_x == 2 && sample.m_y == 3);
    LO6RS_TEST_CHECK(!commands.execute("set x 9").m_message.empty());
    LO6RS_TEST_CHECK(s.compositeText("position") == std::vector<std::string>({"2", "3"}));
    {
        CCallStackDebugContext ctx;
        const auto field = s.textImpl("normal", ctx);
        LO6RS_TEST_CHECK(field.hasValue() && field.value() == "4");
        const auto hidden = s.textImpl("x", ctx);
        LO6RS_TEST_CHECK(hidden.encounteredError());
        const auto composite = s.compositeTextImpl("position", ctx);
        LO6RS_TEST_CHECK(composite.hasValue() &&
                         composite.value() == std::vector<std::string>({"2", "3"}));
        LO6RS_TEST_CHECK(s.compositeTextImpl("missing", ctx).encounteredError());
        // An externally invalid native component is not serialized, and the
        // presentation rejects the entire composite rather than a partial row.
        sample.m_y = 99;
        const auto unavailable = s.compositeTextImpl("position", ctx);
        LO6RS_TEST_CHECK(unavailable.encounteredError() &&
                         unavailable.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
        const auto rows = commands.rows();
        LO6RS_TEST_CHECK(std::any_of(rows.begin(), rows.end(), [](const auto& row) {
            return row.starts_with("position ") && row.ends_with("= <unavailable>");
        }));
        sample.m_y = 3;
    }
    CTestBackend backend;
    LO6RS_TEST_CHECK(!s.editCompositeInteractively("custom", backend) && sample.m_x == 2 &&
                     sample.m_y == 3);
    cancel_bool = false;
    LO6RS_TEST_CHECK(s.editCompositeInteractively("custom", backend) && sample.m_x == 3 &&
                     sample.m_y == 4);
    LO6RS_TEST_CHECK(s.undo() && sample.m_x == 2 && sample.m_y == 3);
    backend.m_inputs = {"5", std::nullopt};
    LO6RS_TEST_CHECK(!s.editCompositeInteractively("position", backend) && sample.m_x == 2 &&
                     sample.m_y == 3);
    backend.m_inputs = {"5", "6"};
    backend.m_count = 0;
    LO6RS_TEST_CHECK(s.editCompositeInteractively("position", backend) && sample.m_x == 5 &&
                     sample.m_y == 6);
    LO6RS_TEST_CHECK(s.undo() && sample.m_x == 2 && sample.m_y == 3);
    s.select(std::as_const(sample));
    LO6RS_TEST_THROWS(s.editComposite("position", {8, 9}));
    LO6RS_TEST_THROWS(s.editCompositeInteractively("custom", backend));
    LO6RS_TEST_CHECK(!s.editable("normal"));
    CChild child;
    s.select(child);
    s.editComposite("position", {9, 10});
    LO6RS_TEST_CHECK(child.m_x == 9 && child.m_y == 10);
    cls.property("id").set(sample, 42);
    cls.property("x").set(sample, 7);
    scripting::CSession script;
    auto t = script.bind(sample);
    script.set(t, "x", 8.0);
    for (auto f_ptr : serialization::formats()) {
        std::stringstream bytes;
        serialization::write_object(bytes, sample, *f_ptr);
        CSample copy;
        serialization::read_object(bytes, copy, *f_ptr);
        LO6RS_TEST_CHECK(copy.m_x == 8 && copy.m_y == 3 && copy.m_id == 42 &&
                         copy.m_locked == sample.m_locked);
    }
    auto e_ptr = enum_type<int>({{0, {"seekingFood"}}, {1, {"maxHP", "Maximum HP"}}}, 1);
    LO6RS_TEST_CHECK(e_ptr->choices()[0].m_human == "Seeking Food" &&
                     e_ptr->choices()[1].m_human == "Maximum HP");
    LO6RS_TEST_THROWS(enum_type<int>({{0, {"idle"}}, {1, {"other", "Idle"}}}));
    LO6RS_TEST_THROWS(CName(""));
    for (auto f_ptr : serialization::formats()) {
        std::stringstream bytes;
        int n = 0;
        e_ptr->write(bytes, &n, *f_ptr, {});
        n = 1;
        e_ptr->read(bytes, &n, *f_ptr, {});
        LO6RS_TEST_CHECK(n == 0);
    }
    std::vector<CParameter> signature{
        {integer_type<int>(0, 10), Passing::VALUE, "a", {}},
        {integer_type<int>(0, 10), Passing::VALUE, "b", memory::any(3)}};
    int called = 0;
    auto callback = [&](const scripting::Array& a) -> scripting::CValue {
        ++called;
        return std::get<double>(a[0]) + std::get<double>(a[1]);
    };
    LO6RS_TEST_CHECK(memory::any_cast<int>(script.invokeCallable(
                         callback, *integer_type<int>(0, 20), signature, {4})) == 7);
    LO6RS_TEST_THROWS(script.invokeCallable(callback, *integer_type<int>(), signature, {}));
    LO6RS_TEST_THROWS(script.invokeCallable(callback, *integer_type<int>(), signature, {11}));
    LO6RS_TEST_CHECK(called == 1);
    LO6RS_TEST_THROWS(script.invokeCallable(callback, *integer_type<int>(0, 5), signature, {4}));
    LO6RS_TEST_THROWS(script.invokeCallable({}, *integer_type<int>(), signature, {4}));
    LO6RS_TEST_THROWS(script.invokeCallable(callback, *void_type(), signature, {4}));
    LO6RS_TEST_CHECK(
        !script
             .invokeCallable(
                 [](const scripting::Array&) -> scripting::CValue { return std::monostate{}; },
                 *void_type(), {}, {})
             .has_value());
    auto broken = signature;
    broken[1].m_passing = Passing::MUTABLE_REFERENCE;
    LO6RS_TEST_THROWS(script.invokeCallable(callback, *integer_type<int>(), broken, {4}));
    broken = signature;
    broken[1].m_internalName = "a";
    LO6RS_TEST_THROWS(script.invokeCallable(callback, *integer_type<int>(), broken, {4}));
    broken = signature;
    broken[0].m_defaultValue = 1;
    broken[1].m_defaultValue.reset();
    LO6RS_TEST_THROWS(script.invokeCallable(callback, *integer_type<int>(), broken, {4}));
    std::cout << "presentation and composites PASS\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
} // namespace lo6rs_test_editor_presentation

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_editor_presentation::run();
}
#endif
