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
struct CSample : CObject {
    int a = 1, b = 2;
    bool handleUnknownProperty(std::string_view key, const CGenericValue& value) override {
        if (key == "Magic") {
            b = std::stoi(value.render());
            return true;
        }
        return false;
    }
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample") LO6RS_PROPERTY(a, "A", integer_type<int>());
LO6RS_PROPERTY(b, "B", integer_type<int>());
LO6RS_END_CLASS()
static void read(std::string_view text, CSample& x, CContext c = {}) {
    std::istringstream in{std::string(text)};
    read_object(in, x, format<CLegacyText>(), c);
}
int main() {
    try {
        const std::string text =
            R"({"A" = 4; "Extra" = [2; {"nested" = "semi; } ] \"";}; 3;]; "B" = 5;})";
        CSample x;
        THROWS(read(text, x));
        CHECK(x.a == 1 && x.b == 2 && x.genericProperties().empty());
        CContext ignore;
        ignore.m_unknownFields = UnknownFieldPolicy::IGNORE;
        read(text, x, ignore);
        CHECK(x.a == 4 && x.b == 5 && x.genericProperties().empty());
        CContext preserve;
        preserve.m_unknownFields = UnknownFieldPolicy::PRESERVE;
        read(text, x, preserve);
        CHECK(x.genericProperties().size() == 1);
        auto& item = x.genericProperties().front();
        CHECK(item.m_key == "Extra" && item.m_value.m_children.size() == 1 &&
              item.m_value.m_children[0].m_kind == CGenericValue::Kind::SEQUENCE);
        CHECK(item.m_value.render().find("nested") != std::string::npos);
        auto old = item.m_value.render();
        std::stringstream out;
        write_object(out, x, format<CLegacyText>());
        CHECK(out.str().find("\"Extra\"") < out.str().find("\"B\""));
        CSample round;
        read(out.str(), round, preserve);
        CHECK(round.genericProperties().front().m_value.render() == old);
        std::stringstream again;
        write_object(again, round, format<CLegacyText>());
        CHECK(out.str() == again.str());
        std::stringstream binary;
        THROWS(write_object(binary, x, format<CBinary>()));
        CHECK(binary.str().empty());
        CContext delegate;
        delegate.m_unknownFields = UnknownFieldPolicy::DELEGATE;
        delegate.m_unknownFallback = UnknownFieldPolicy::PRESERVE;
        read(R"({"A" = 7; "B" = 8; "Magic" = 9; "Other" = "value";})", x, delegate);
        CHECK(x.a == 7 && x.b == 9 && x.genericProperties().size() == 1 &&
              x.genericProperties()[0].m_key == "Other");
        auto saved = x.genericProperties()[0].m_value.render();
        THROWS(read(R"({"A" = 0; "B" = 0; "Other" = [1; "unterminated;})", x, preserve));
        CHECK(x.a == 7 && x.b == 9 && x.genericProperties()[0].m_value.render() == saved);
        THROWS(read(R"({"A" = 1; "B" = 2; "Other" = 3; "Other" = 4;})", x, preserve));
        THROWS(read(R"({"A" = 1; "Other" = 3;})", x, preserve));
        auto limited = preserve;
        limited.m_maxDepth = 2;
        THROWS(read(R"({"A" = 1; "B" = 2; "Other" = [[[4]]];})", x, limited));
        editor::CSession session(nullptr, nullptr, &format<CLegacyText>());
        session.select(x);
        CHECK(session.genericFields().size() == 1);
        session.editGenericText("Other", "[1; 10;]");
        CHECK(x.genericProperties()[0].m_value.render() == "[1; 10;]");
        THROWS(session.editGenericText("Other", "3; injection"));
        CHECK(x.genericProperties()[0].m_value.render() == "[1; 10;]");
        CHECK(session.undo() && x.genericProperties()[0].m_value.render() == saved);
        CHECK(session.redo() && x.genericProperties()[0].m_value.render() == "[1; 10;]");
        auto& duplicate = dynamic_cast<CSample&>(session.duplicate("duplicate"));
        CHECK(duplicate.genericProperties().size() == 1 &&
              duplicate.genericProperties()[0].m_value.render() == "[1; 10;]");
        session.editGenericText("Other", "42");
        CHECK(x.genericProperties()[0].m_value.render() == "[1; 10;]");
        session.select(x);
        const std::string lexical = R"({"A"=4; "Ex\x74ra"  =	 [2;  1; 3;] 	; "B"=5;})";
        CSample lex;
        read(lexical, lex, preserve);
        std::stringstream lexical_out;
        write_object(lexical_out, lex, format<CLegacyText>());
        CHECK(lexical_out.str().find(R"("Ex\x74ra"  =	 [2;  1; 3;] 	;)") != std::string::npos);
        // Preserve field layout, including noncanonical whitespace surrounding opaque fields.
        const std::string layout =
            "{\t\"A\"=4;\r\n\t\t\"Ex\\x74ra\"  =\t [2;  1; 3;] \t;\n  \n\"B\" = 5;\r\n\t}\n";
        CSample spaced;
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
        editor::CSession layout_editor(nullptr, nullptr, &format<CLegacyText>());
        layout_editor.select(spaced);
        layout_editor.eraseGeneric("Extra");
        layout_editor.undo();
        std::stringstream restored_layout;
        write_object(restored_layout, spaced, format<CLegacyText>());
        CHECK(restored_layout.str() == changed_layout);
        auto bad_spacing = std::make_unique<CGenericData>(*spaced.genericData());
        bad_spacing->m_layout->m_fields.at("Extra").m_prefix = "; injected";
        spaced.replaceGenericData(std::move(bad_spacing));
        std::stringstream injected_layout;
        THROWS(write_object(injected_layout, spaced, format<CLegacyText>()));
        auto layout_limit = preserve;
        layout_limit.m_maxGraphBytes = 16;
        CSample limited_layout;
        THROWS(read(layout, limited_layout, layout_limit));
        CHECK(limited_layout.a == 1 && limited_layout.genericProperties().empty());
        auto poisoned = std::make_unique<CGenericData>(*lex.genericData());
        poisoned->m_properties[0].m_headerSpelling = "\"Other\" = ";
        lex.replaceGenericData(std::move(poisoned));
        std::stringstream bad_header;
        THROWS(write_object(bad_header, lex, format<CLegacyText>()));
        CSample copy = x;
        CHECK(copy.genericProperties()[0].m_value.render() == "[1; 10;]");
        read(R"({"A" = 1; "B" = 2;})", x, preserve);
        CHECK(x.genericProperties().empty());
        // Generic field membership can be changed explicitly, including on a fresh object.
        CSample fresh;
        editor::CSession membership(nullptr, nullptr, &format<CLegacyText>());
        membership.select(fresh);
        editor::CCommandModel commands(membership);
        CHECK(commands.execute("add-generic \"Future field\" [1; 2;]").m_message.empty());
        CHECK(fresh.genericProperties().size() == 1 &&
              fresh.genericProperties()[0].m_key == "Future field");
        CHECK(commands.execute("add-generic A 7").m_message.starts_with("Error:"));
        CHECK(commands.execute("add-generic a 7").m_message.starts_with("Error:"));
        CHECK(commands.execute("add-generic \"Future field\" 7").m_message.starts_with("Error:"));
        CHECK(commands.execute("add-generic Inject 3; injected").m_message.starts_with("Error:"));
        CHECK(commands.execute("erase-generic \"Future field\" trailing")
                  .m_message.starts_with("Error:"));
        CHECK(commands.execute("erase-generic \"Future field\"").m_message.empty());
        CHECK(fresh.genericProperties().empty());
        CHECK(membership.undo() && fresh.genericProperties().size() == 1);
        CHECK(membership.undo() && !fresh.genericData());
        CHECK(membership.redo() && fresh.genericProperties()[0].m_value.render() == "[1; 2;]");
        std::stringstream new_field;
        write_object(new_field, fresh, format<CLegacyText>());
        CSample reopened;
        read(new_field.str(), reopened, preserve);
        CHECK(reopened.genericProperties().size() == 1 &&
              reopened.genericProperties()[0].m_key == "Future field" &&
              reopened.genericProperties()[0].m_value == fresh.genericProperties()[0].m_value);
        CHECK(membership.redo() && fresh.genericProperties().empty());
        membership.transaction([](editor::CSession& e) {
            e.addGenericText("First", "1");
            e.addGenericText("Second", "2");
            e.editGenericText("First", "3");
            e.eraseGeneric("Second");
        });
        CHECK(fresh.genericProperties().size() == 1 &&
              fresh.genericProperties()[0].m_value.render() == "3");
        CHECK(membership.undo() && !fresh.genericData());
        CHECK(membership.redo() && fresh.genericProperties().size() == 1);
        THROWS(membership.transaction([](editor::CSession& e) {
            e.eraseGeneric("First");
            e.addGenericText("a", "5");
        }));
        CHECK(fresh.genericProperties().size() == 1 &&
              fresh.genericProperties()[0].m_key == "First");
        membership.select(std::as_const(fresh));
        CHECK(commands.execute("add-generic X 1").m_message.starts_with("Error:"));
        std::cout << "unknown fields PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
