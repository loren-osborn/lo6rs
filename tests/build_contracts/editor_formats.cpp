#include <lo6rs/editor.hpp>
#include <lo6rs/scripting.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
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
    int value = 2;
    std::vector<int> values{1, 2};
    int sum(int n) const {
        return value + n;
    }
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_PROPERTY(values, "Values", sequence_type<int>(integer_type<int>(0, 10)));
LO6RS_METHOD(sum, "Sum", integer_type<int>(), integer_type<int>());
LO6RS_END_CLASS()
struct CPrompt : CBackend {
    std::string current;
    void present(CSession&) override {}
    std::optional<std::string> prompt(const CProperty&, std::string_view text) override {
        current = text;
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
        CHECK(session.text("value") == "@2");
        session.editText("value", "@4");
        CHECK(s.value == 4);
        THROWS(session.editText("value", "4"));
        CHECK(s.value == 4);
        CHECK(session.editInteractively("value") && s.value == 6 && backend.current == "@4");
        CCommandModel commands(session, &backend);
        CHECK(commands.execute("set-at values 0 @7").m_message.empty());
        CHECK(commands.execute("insert-at values . 2 @8").m_message.empty());
        CHECK(s.values == std::vector<int>({7, 2, 8}));
        CHECK(session.undo() && s.values == std::vector<int>({7, 2}));
        CHECK(session.redo());
        CHECK(commands.execute("call sum @3").m_message == "@9");
        CHECK(commands.execute("add-generic Future @5").m_message.empty());
        CHECK(s.genericData()->m_format == "alternate");
        CHECK(commands.execute("set-generic Future @9").m_message.empty());
        CHECK(s.genericProperties().front().m_value.render() == "@9");
        CHECK(commands.execute("set-generic Future @3; injected").m_message.starts_with("Error:"));
        std::stringstream file;
        write_object(file, s, format<CAlternate>());
        CSample copy;
        CContext preserve;
        preserve.m_unknownFields = UnknownFieldPolicy::PRESERVE;
        read_object(file, copy, format<CAlternate>(), preserve);
        CHECK(copy.value == 6 && copy.values == s.values &&
              copy.genericProperties().front().m_value.render() == "@9");
        CSession alternate(&backend, nullptr, &format<COtherReadable>());
        alternate.select(s);
        CHECK(alternate.text("value") == "#6");
        alternate.editText("value", "#9");
        CHECK(s.value == 9);
        THROWS(alternate.editText("value", "@9"));
        // Opaque fields remain editable using their originating format.
        alternate.editGenericText("Future", "@8");
        CHECK(s.genericProperties().front().m_value.render() == "@8");
        scripting::CSession script(&format<COtherReadable>());
        auto token = script.bind(s);
        CHECK(script.genericGet(token, "Future") == "@8");
        script.genericSet(token, "Future", "@6");
        CHECK(s.genericProperties().front().m_value.render() == "@6");
        script.genericAdd(token, "Another", "@7");
        CHECK(s.genericData()->m_format == "alternate");
        script.genericErase(token, "Another");
        CSample fresh;
        auto fresh_token = script.bind(fresh);
        script.genericAdd(fresh_token, "Future", "#9");
        CHECK(fresh.genericData()->m_format == format<COtherReadable>().m_id);
        CHECK(script.genericGet(fresh_token, "Future") == "#9");
        THROWS(script.genericSet(token, "Future", "@3; injected"));
        CHECK(script.genericGet(token, "Future") == "@6");
#else
        THROWS(session.text("value"));
        THROWS(session.editText("value", "4"));
        session.edit("value", 4);
        CHECK(s.value == 4);
        scripting::CSession script;
        auto token = script.bind(s);
        CHECK(std::get<double>(script.get(token, "value")) == 4);
        THROWS(script.genericAdd(token, "Future", "5"));
        CHECK(!s.genericData());
        CEditorRegistry registry;
        registry.type(integer_type<int>(0, 10),
                      [](CSession& editor, CBackend&, const CProperty& field) {
                          editor.edit(field.name().m_programmatic, 7);
                          return true;
                      });
        CSession specialized(&backend, &registry);
        specialized.select(s);
        CHECK(specialized.editInteractively("value") && s.value == 7);
        THROWS(session.editInteractively("value"));
#endif
        THROWS(CSession(&backend, nullptr, &format<CBinary>()));
        THROWS(CSession(&backend, nullptr, &format<CText>()));
        std::cout << "editor formats PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
