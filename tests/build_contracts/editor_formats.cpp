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
struct Sample : CObject {
    int value = 2;
    std::vector<int> values{1, 2};
    int sum(int n) const {
        return value + n;
    }
    LO6RS_DECLARE_CLASS(Sample, CObject);
};
LO6RS_BEGIN_CLASS(Sample, "Sample")
LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_PROPERTY(values, "Values", sequence_type<int>(integer_type<int>(0, 10)));
LO6RS_METHOD(sum, "Sum", integer_type<int>(), integer_type<int>());
LO6RS_END_CLASS()
struct Prompt : Backend {
    std::string current;
    void present(Session&) override {}
    std::optional<std::string> prompt(const CProperty&, std::string_view text) override {
        current = text;
        return "@6";
    }
};
int main() {
    try {
        Sample s;
        Prompt backend;
        Session session(&backend);
        session.select(s);
#ifndef LO6RS_EDITOR_BINARY_ONLY
        CHECK(session.text("value") == "@2");
        session.edit_text("value", "@4");
        CHECK(s.value == 4);
        THROWS(session.edit_text("value", "4"));
        CHECK(s.value == 4);
        CHECK(session.edit_interactively("value") && s.value == 6 && backend.current == "@4");
        CCommandModel commands(session, &backend);
        CHECK(commands.execute("set-at values 0 @7").message.empty());
        CHECK(commands.execute("insert-at values . 2 @8").message.empty());
        CHECK(s.values == std::vector<int>({7, 2, 8}));
        CHECK(session.undo() && s.values == std::vector<int>({7, 2}));
        CHECK(session.redo());
        CHECK(commands.execute("call sum @3").message == "@9");
        CHECK(commands.execute("add-generic Future @5").message.empty());
        CHECK(s.generic_data()->format == "alternate");
        CHECK(commands.execute("set-generic Future @9").message.empty());
        CHECK(s.generic_properties().front().value.render() == "@9");
        CHECK(commands.execute("set-generic Future @3; injected").message.starts_with("Error:"));
        std::stringstream file;
        write_object(file, s, format<Alternate>());
        Sample copy;
        Context preserve;
        preserve.unknown_fields = UnknownFieldPolicy::preserve;
        read_object(file, copy, format<Alternate>(), preserve);
        CHECK(copy.value == 6 && copy.values == s.values &&
              copy.generic_properties().front().value.render() == "@9");
        Session alternate(&backend, nullptr, &format<OtherReadable>());
        alternate.select(s);
        CHECK(alternate.text("value") == "#6");
        alternate.edit_text("value", "#9");
        CHECK(s.value == 9);
        THROWS(alternate.edit_text("value", "@9"));
        // Opaque fields remain editable using their originating format.
        alternate.edit_generic_text("Future", "@8");
        CHECK(s.generic_properties().front().value.render() == "@8");
        scripting::Session script(&format<OtherReadable>());
        auto token = script.bind(s);
        CHECK(script.generic_get(token, "Future") == "@8");
        script.generic_set(token, "Future", "@6");
        CHECK(s.generic_properties().front().value.render() == "@6");
        script.generic_add(token, "Another", "@7");
        CHECK(s.generic_data()->format == "alternate");
        script.generic_erase(token, "Another");
        Sample fresh;
        auto fresh_token = script.bind(fresh);
        script.generic_add(fresh_token, "Future", "#9");
        CHECK(fresh.generic_data()->format == format<OtherReadable>().id);
        CHECK(script.generic_get(fresh_token, "Future") == "#9");
        THROWS(script.generic_set(token, "Future", "@3; injected"));
        CHECK(script.generic_get(token, "Future") == "@6");
#else
        THROWS(session.text("value"));
        THROWS(session.edit_text("value", "4"));
        session.edit("value", 4);
        CHECK(s.value == 4);
        scripting::Session script;
        auto token = script.bind(s);
        CHECK(std::get<double>(script.get(token, "value")) == 4);
        THROWS(script.generic_add(token, "Future", "5"));
        CHECK(!s.generic_data());
        CEditorRegistry registry;
        registry.type(integer_type<int>(0, 10),
                      [](Session& editor, Backend&, const CProperty& field) {
                          editor.edit(field.name().programmatic, 7);
                          return true;
                      });
        Session specialized(&backend, &registry);
        specialized.select(s);
        CHECK(specialized.edit_interactively("value") && s.value == 7);
        THROWS(session.edit_interactively("value"));
#endif
        THROWS(Session(&backend, nullptr, &format<Binary>()));
        THROWS(Session(&backend, nullptr, &format<Text>()));
        std::cout << "editor formats PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
