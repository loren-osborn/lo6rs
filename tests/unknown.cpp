#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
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
    int a = 1, b = 2;
    bool handle_unknown_property(std::string_view key, const CGenericValue& value) override {
        if (key == "Magic") {
            b = std::stoi(value.render());
            return true;
        }
        return false;
    }
    LO6RS_DECLARE_CLASS(Sample, CObject);
};
LO6RS_BEGIN_CLASS(Sample, "Sample") LO6RS_PROPERTY(a, "A", integer_type<int>());
LO6RS_PROPERTY(b, "B", integer_type<int>());
LO6RS_END_CLASS()
static void read(std::string_view text, Sample& x, Context c = {}) {
    std::istringstream in{std::string(text)};
    read_object(in, x, format<CLegacyText>(), c);
}
int main() {
    try {
        const std::string text =
            R"({"A" = 4; "Extra" = [2; {"nested" = "semi; } ] \"";}; 3;]; "B" = 5;})";
        Sample x;
        THROWS(read(text, x));
        CHECK(x.a == 1 && x.b == 2 && x.generic_properties().empty());
        Context ignore;
        ignore.unknown_fields = UnknownFieldPolicy::IGNORE;
        read(text, x, ignore);
        CHECK(x.a == 4 && x.b == 5 && x.generic_properties().empty());
        Context preserve;
        preserve.unknown_fields = UnknownFieldPolicy::PRESERVE;
        read(text, x, preserve);
        CHECK(x.generic_properties().size() == 1);
        auto& item = x.generic_properties().front();
        CHECK(item.key == "Extra" && item.value.children.size() == 1 &&
              item.value.children[0].kind == CGenericValue::Kind::sequence);
        CHECK(item.value.render().find("nested") != std::string::npos);
        auto old = item.value.render();
        std::stringstream out;
        write_object(out, x, format<CLegacyText>());
        CHECK(out.str().find("\"Extra\"") < out.str().find("\"B\""));
        Sample round;
        read(out.str(), round, preserve);
        CHECK(round.generic_properties().front().value.render() == old);
        std::stringstream again;
        write_object(again, round, format<CLegacyText>());
        CHECK(out.str() == again.str());
        std::stringstream binary;
        THROWS(write_object(binary, x, format<Binary>()));
        CHECK(binary.str().empty());
        Context delegate;
        delegate.unknown_fields = UnknownFieldPolicy::DELEGATE;
        delegate.unknown_fallback = UnknownFieldPolicy::PRESERVE;
        read(R"({"A" = 7; "B" = 8; "Magic" = 9; "Other" = "value";})", x, delegate);
        CHECK(x.a == 7 && x.b == 9 && x.generic_properties().size() == 1 &&
              x.generic_properties()[0].key == "Other");
        auto saved = x.generic_properties()[0].value.render();
        THROWS(read(R"({"A" = 0; "B" = 0; "Other" = [1; "unterminated;})", x, preserve));
        CHECK(x.a == 7 && x.b == 9 && x.generic_properties()[0].value.render() == saved);
        THROWS(read(R"({"A" = 1; "B" = 2; "Other" = 3; "Other" = 4;})", x, preserve));
        THROWS(read(R"({"A" = 1; "Other" = 3;})", x, preserve));
        auto limited = preserve;
        limited.max_depth = 2;
        THROWS(read(R"({"A" = 1; "B" = 2; "Other" = [[[4]]];})", x, limited));
        editor::Session session(nullptr, nullptr, &format<CLegacyText>());
        session.select(x);
        CHECK(session.generic_fields().size() == 1);
        session.edit_generic_text("Other", "[1; 10;]");
        CHECK(x.generic_properties()[0].value.render() == "[1; 10;]");
        THROWS(session.edit_generic_text("Other", "3; injection"));
        CHECK(x.generic_properties()[0].value.render() == "[1; 10;]");
        CHECK(session.undo() && x.generic_properties()[0].value.render() == saved);
        CHECK(session.redo() && x.generic_properties()[0].value.render() == "[1; 10;]");
        auto& duplicate = dynamic_cast<Sample&>(session.duplicate("duplicate"));
        CHECK(duplicate.generic_properties().size() == 1 &&
              duplicate.generic_properties()[0].value.render() == "[1; 10;]");
        session.edit_generic_text("Other", "42");
        CHECK(x.generic_properties()[0].value.render() == "[1; 10;]");
        session.select(x);
        const std::string lexical = R"({"A"=4; "Ex\x74ra"  =	 [2;  1; 3;] 	; "B"=5;})";
        Sample lex;
        read(lexical, lex, preserve);
        std::stringstream lexical_out;
        write_object(lexical_out, lex, format<CLegacyText>());
        CHECK(lexical_out.str().find(R"("Ex\x74ra"  =	 [2;  1; 3;] 	;)") != std::string::npos);
        // Preserve field layout, including noncanonical whitespace surrounding opaque fields.
        const std::string layout =
            "{\t\"A\"=4;\r\n\t\t\"Ex\\x74ra\"  =\t [2;  1; 3;] \t;\n  \n\"B\" = 5;\r\n\t}\n";
        Sample spaced;
        read(layout, spaced, preserve);
        std::stringstream layout_out;
        write_object(layout_out, spaced, format<CLegacyText>());
        CHECK(layout_out.str() == layout);
        spaced.a = 9;
        auto changed_layout = layout;
        changed_layout.replace(changed_layout.find("=4"), 2, "=9");
        std::stringstream edited_layout;
        write_object(edited_layout, spaced, format<CLegacyText>());
        CHECK(edited_layout.str() == changed_layout);
        editor::Session layout_editor(nullptr, nullptr, &format<CLegacyText>());
        layout_editor.select(spaced);
        layout_editor.erase_generic("Extra");
        layout_editor.undo();
        std::stringstream restored_layout;
        write_object(restored_layout, spaced, format<CLegacyText>());
        CHECK(restored_layout.str() == changed_layout);
        auto bad_spacing = std::make_unique<CGenericData>(*spaced.generic_data());
        bad_spacing->layout->fields.at("Extra").prefix = "; injected";
        spaced.replace_generic_data(std::move(bad_spacing));
        std::stringstream injected_layout;
        THROWS(write_object(injected_layout, spaced, format<CLegacyText>()));
        auto layout_limit = preserve;
        layout_limit.max_graph_bytes = 16;
        Sample limited_layout;
        THROWS(read(layout, limited_layout, layout_limit));
        CHECK(limited_layout.a == 1 && limited_layout.generic_properties().empty());
        auto poisoned = std::make_unique<CGenericData>(*lex.generic_data());
        poisoned->properties[0].header_spelling = "\"Other\" = ";
        lex.replace_generic_data(std::move(poisoned));
        std::stringstream bad_header;
        THROWS(write_object(bad_header, lex, format<CLegacyText>()));
        Sample copy = x;
        CHECK(copy.generic_properties()[0].value.render() == "[1; 10;]");
        read(R"({"A" = 1; "B" = 2;})", x, preserve);
        CHECK(x.generic_properties().empty());
        // Generic field membership can be changed explicitly, including on a fresh object.
        Sample fresh;
        editor::Session membership(nullptr, nullptr, &format<CLegacyText>());
        membership.select(fresh);
        editor::CCommandModel commands(membership);
        CHECK(commands.execute("add-generic \"Future field\" [1; 2;]").message.empty());
        CHECK(fresh.generic_properties().size() == 1 &&
              fresh.generic_properties()[0].key == "Future field");
        CHECK(commands.execute("add-generic A 7").message.starts_with("Error:"));
        CHECK(commands.execute("add-generic a 7").message.starts_with("Error:"));
        CHECK(commands.execute("add-generic \"Future field\" 7").message.starts_with("Error:"));
        CHECK(commands.execute("add-generic Inject 3; injected").message.starts_with("Error:"));
        CHECK(commands.execute("erase-generic \"Future field\" trailing")
                  .message.starts_with("Error:"));
        CHECK(commands.execute("erase-generic \"Future field\"").message.empty());
        CHECK(fresh.generic_properties().empty());
        CHECK(membership.undo() && fresh.generic_properties().size() == 1);
        CHECK(membership.undo() && !fresh.generic_data());
        CHECK(membership.redo() && fresh.generic_properties()[0].value.render() == "[1; 2;]");
        std::stringstream new_field;
        write_object(new_field, fresh, format<CLegacyText>());
        Sample reopened;
        read(new_field.str(), reopened, preserve);
        CHECK(reopened.generic_properties().size() == 1 &&
              reopened.generic_properties()[0].key == "Future field" &&
              reopened.generic_properties()[0].value == fresh.generic_properties()[0].value);
        CHECK(membership.redo() && fresh.generic_properties().empty());
        membership.transaction([](editor::Session& e) {
            e.add_generic_text("First", "1");
            e.add_generic_text("Second", "2");
            e.edit_generic_text("First", "3");
            e.erase_generic("Second");
        });
        CHECK(fresh.generic_properties().size() == 1 &&
              fresh.generic_properties()[0].value.render() == "3");
        CHECK(membership.undo() && !fresh.generic_data());
        CHECK(membership.redo() && fresh.generic_properties().size() == 1);
        THROWS(membership.transaction([](editor::Session& e) {
            e.erase_generic("First");
            e.add_generic_text("a", "5");
        }));
        CHECK(fresh.generic_properties().size() == 1 &&
              fresh.generic_properties()[0].key == "First");
        membership.select(std::as_const(fresh));
        CHECK(commands.execute("add-generic X 1").message.starts_with("Error:"));
        std::cout << "unknown fields PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
