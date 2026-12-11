#include <lo6rs/editor.hpp>
#include <lo6rs/scripting.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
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
    int m_value = 2;
    std::vector<int> m_values{1, 2};
    int sum(int n) const {
        return m_value + n;
    }
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>(0, 10));
LO6RS_PROPERTY_NAMED(m_values, "values", "Values", sequence_type<int>(integer_type<int>(0, 10)));
LO6RS_METHOD(sum, "Sum", integer_type<int>(), integer_type<int>());
LO6RS_END_CLASS()
struct CPrompt : CBackend {
    std::string m_current;
    void present(CSession&) override {}
    std::optional<std::string> prompt(const CProperty&, std::string_view text) override {
        m_current = text;
        return "@6";
    }
};
int main() {
    try {
        CSample s;
        CPrompt backend;
        CSession session(&backend);
        session.select(s);
#ifndef LO6RS_EDITOR_BINARY_ONLY
        LO6RS_TEST_CHECK(session.text("value") == "@2");
        session.editText("value", "@4");
        LO6RS_TEST_CHECK(s.m_value == 4);
        LO6RS_TEST_THROWS(session.editText("value", "4"));
        LO6RS_TEST_CHECK(s.m_value == 4);
        LO6RS_TEST_CHECK(session.editInteractively("value") && s.m_value == 6 &&
                         backend.m_current == "@4");
        CCommandModel commands(session, &backend);
        LO6RS_TEST_CHECK(commands.execute("set-at values 0 @7").m_message.empty());
        LO6RS_TEST_CHECK(commands.execute("insert-at values . 2 @8").m_message.empty());
        LO6RS_TEST_CHECK(s.m_values == std::vector<int>({7, 2, 8}));
        LO6RS_TEST_CHECK(session.undo() && s.m_values == std::vector<int>({7, 2}));
        LO6RS_TEST_CHECK(session.redo());
        LO6RS_TEST_CHECK(commands.execute("call sum @3").m_message == "@9");
        LO6RS_TEST_CHECK(commands.execute("add-generic Future @5").m_message.empty());
        LO6RS_TEST_CHECK(s.genericData()->m_format == "alternate");
        LO6RS_TEST_CHECK(commands.execute("set-generic Future @9").m_message.empty());
        LO6RS_TEST_CHECK(s.genericProperties().front().m_value.render() == "@9");
        LO6RS_TEST_CHECK(
            commands.execute("set-generic Future @3; injected").m_message.starts_with("Error:"));
        std::stringstream file;
        write_object(file, s, format<CAlternate>());
        CSample copy;
        CContext preserve;
        preserve.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
        read_object(file, copy, format<CAlternate>(), preserve);
        LO6RS_TEST_CHECK(copy.m_value == 6 && copy.m_values == s.m_values &&
                         copy.genericProperties().front().m_value.render() == "@9");
        CSession alternate(&backend, nullptr, &format<COtherReadable>());
        alternate.select(s);
        LO6RS_TEST_CHECK(alternate.text("value") == "#6");
        alternate.editText("value", "#9");
        LO6RS_TEST_CHECK(s.m_value == 9);
        LO6RS_TEST_THROWS(alternate.editText("value", "@9"));
        // Opaque fields remain editable using their originating format.
        alternate.editGenericText("Future", "@8");
        LO6RS_TEST_CHECK(s.genericProperties().front().m_value.render() == "@8");
        scripting::CSession script(&format<COtherReadable>());
        auto token = script.bind(s);
        LO6RS_TEST_CHECK(script.genericGet(token, "Future") == "@8");
        script.genericSet(token, "Future", "@6");
        LO6RS_TEST_CHECK(s.genericProperties().front().m_value.render() == "@6");
        script.genericAdd(token, "Another", "@7");
        LO6RS_TEST_CHECK(s.genericData()->m_format == "alternate");
        script.genericErase(token, "Another");
        CSample fresh;
        auto fresh_token = script.bind(fresh);
        script.genericAdd(fresh_token, "Future", "#9");
        LO6RS_TEST_CHECK(fresh.genericData()->m_format == format<COtherReadable>().m_id);
        LO6RS_TEST_CHECK(script.genericGet(fresh_token, "Future") == "#9");
        LO6RS_TEST_THROWS(script.genericSet(token, "Future", "@3; injected"));
        LO6RS_TEST_CHECK(script.genericGet(token, "Future") == "@6");
#else
        LO6RS_TEST_THROWS(session.text("value"));
        LO6RS_TEST_THROWS(session.editText("value", "4"));
        session.edit("value", 4);
        LO6RS_TEST_CHECK(s.m_value == 4);
        scripting::CSession script;
        auto token = script.bind(s);
        LO6RS_TEST_CHECK(std::get<double>(script.get(token, "value")) == 4);
        LO6RS_TEST_THROWS(script.genericAdd(token, "Future", "5"));
        LO6RS_TEST_CHECK(!s.genericData());
        CEditorRegistry registry;
        registry.type(integer_type<int>(0, 10),
                      [](CSession& editor, CBackend&, const CProperty& field) {
                          editor.edit(field.name().m_programmatic, 7);
                          return true;
                      });
        CSession specialized(&backend, &registry);
        specialized.select(s);
        LO6RS_TEST_CHECK(specialized.editInteractively("value") && s.m_value == 7);
        LO6RS_TEST_THROWS(session.editInteractively("value"));
#endif
        LO6RS_TEST_THROWS(CSession(&backend, nullptr, &format<CBinary>()));
        LO6RS_TEST_THROWS(CSession(&backend, nullptr, &format<CText>()));
        std::cout << "editor formats PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
