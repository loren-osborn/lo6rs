#include <lo6rs/reflected_geometry.hpp>
#include <lo6rs/serialization/text_object.hpp>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
using Point = CPoint<std::int32_t>;
using Line = CLine<std::int32_t>;
void check(bool condition, const char* message_ptr) {
    if (!condition)
        throw std::runtime_error(message_ptr);
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CError&) {
        return;
    }
    throw std::runtime_error("expected Text object error");
}
class CNonseekableInput final : public std::streambuf {
public:
    explicit CNonseekableInput(std::string& bytes) {
        setg(bytes.data(), bytes.data(), bytes.data() + bytes.size());
    }
};
CReflectedRecordLayout pointLayout() {
    CReflectedRecordLayout layout(Point::staticClassInfo());
    const auto scalar = record_scalar<std::int32_t, CText>();
    layout.textDelimitedFields('(', ')', ',').value("m_x", scalar).value("m_y", scalar)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    return layout;
}
CReflectedRecordLayout lineLayout(const CReflectedRecordLayout& point, bool emit_points_bool = false) {
    CReflectedRecordLayout layout(Line::staticClassInfo());
    layout.textDelimitedFields('(', ')', '-')
        .inlineTextObject<Point>("m_start", point, {"CPoint", emit_points_bool})
        .inlineTextObject<Point>("m_end", point, {"CPoint", emit_points_bool})
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    return layout;
}
void checkDecorated(const Line& line) {
    check(line == Line{{-3, 4}, {1, -2}}, "line coordinate round trip");
    check(line.dynamicProperty("Description").m_value.get<std::string>() == "A line property" &&
          line.m_start.dynamicProperty("Label").m_value.get<std::string>() == "A point property" &&
          line.m_end.dynamicProperties().empty(), "typed metadata round trip");
}
void testExact() {
    const auto point = pointLayout();
    const auto layout = lineLayout(point);
    const CTextKnownClassName name{"CLine", true};
    Line line{{-3, 4}, {1, -2}};
    check(encode_text_object(layout, line, name) == "CLine((-3, 4) - (1, -2))", "plain line golden");
    check(layout.encodeObject(line) == "((-3, 4) - (1, -2))", "body contains no class prefix");
    line.addDynamicProperty("Description", "string", std::string("A line property"));
    line.m_start.addDynamicProperty("Label", "string", std::string("A point property"));
    const auto bytes = encode_text_object(layout, line, name);
    const std::string golden = "CLine((-3, 4) + {\n    \"Label\" = string(\"A point property\");\n} - (1, -2)) + {\n"
        "    \"Description\" = string(\"A line property\");\n}";
    check(bytes == golden, "owner's specialized grammar golden");
    Line target;
    std::istringstream input(bytes + ";!");
    read_text_object(layout, input, bytes.size(), target, name);
    checkDecorated(target);
    check(input.get() == ';' && input.get() == '!', "enclosing separator retained");
    const auto named = encode_text_object(lineLayout(point, true), line, name);
    check(named.find("CPoint(-3, 4)") != std::string::npos && named.find("CPoint(1, -2)") != std::string::npos,
          "emit optional matching class names");
    const auto bare = layout.encodeObject(line);
    for (const auto& spelling : {named, bare}) {
        std::istringstream valid(spelling);
        read_text_object(layout, valid, spelling.size(), target, name);
        checkDecorated(target);
    }
    const auto canonical = encode_text_object(layout, line, {{}, true});
    check(canonical.starts_with("\"lo6rs::CLine<std::int32_t>\""), "canonical template name quoted");
    std::istringstream canonical_input(canonical);
    read_text_object(layout, canonical_input, canonical.size(), target, name);
    checkDecorated(target);
    for (const std::string malformed : {
        "CColor((-3,4)-(1,-2))", "CLine(CColor(-3,4)-(1,-2))", "CLine(CPoint(-3,4)-CLine(1,-2))",
        "CLine(CPoint(-3,4)-(1,-2)) + {\"Description\"=unknown(1);}",
        "\"lo6rs::CLine<double>\"((-3,4)-(1,-2))", "CLine", "CLine((-3,4)-(1,-2))!"}) {
        std::istringstream bad(malformed);
        rejects([&] { read_text_object(layout, bad, malformed.size(), target, name); });
        checkDecorated(target);
    }
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        std::istringstream short_input(bytes.substr(0, n));
        rejects([&] { read_text_object(layout, short_input, bytes.size(), target, name); });
        checkDecorated(target);
    }
    CContext budget;
    budget.m_maxGraphBytes = bytes.size() - 1;
    rejects([&] { (void)encode_text_object(layout, line, name, budget); });
    std::istringstream over_budget(bytes);
    rejects([&] { read_text_object(layout, over_budget, bytes.size(), target, name, budget); });
    check(over_budget.tellg() == 0, "reject byte limit before input");
    auto consecutive = bytes + named + "!";
    CNonseekableInput buffer(consecutive);
    std::istream stream(&buffer);
    read_text_object(layout, stream, bytes.size(), target, name);
    read_text_object(layout, stream, named.size(), target, name);
    checkDecorated(target);
    check(stream.get() == '!', "nonseekable consecutive envelopes");
    CReflectedRecordLayout binary(Point::staticClassInfo());
    auto scalar = record_scalar<std::int32_t, CWire>();
    binary.sequenceFields<CWire>().value("m_x", scalar).value("m_y", scalar);
    rejects([&] { (void)lineLayout(binary); });
    rejects([&] { (void)encode_text_object(binary, Point{}, {}); });
}
} // namespace
int main() {
    try {
        configure_dynamic_properties({{"string", string_type()}});
        testExact();
        std::cout << "Text structural objects passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
