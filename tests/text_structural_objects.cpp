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
struct CFactoryProbe : CObject {
    inline static int s_constructed = 0;
    int m_value{};
    CFactoryProbe() {
        ++s_constructed;
    }
    LO6RS_DECLARE_CLASS(CFactoryProbe, CObject);
};
LO6RS_BEGIN_CLASS(CFactoryProbe, "Factory probe")
LO6RS_PROPERTY(m_value, "Value", integer_type<int>());
LO6RS_PROFILE("game", "Game", {{"m_value", "Historical value"}});
LO6RS_END_CLASS()
struct CDerivedFactoryProbe : CFactoryProbe {
    LO6RS_DECLARE_CLASS(CDerivedFactoryProbe, CFactoryProbe);
};
LO6RS_BEGIN_CLASS(CDerivedFactoryProbe, "Derived factory probe")
LO6RS_END_CLASS()
struct CPointList : CObject {
    std::vector<Point> m_points;
    LO6RS_DECLARE_CLASS(CPointList, CObject);
};
LO6RS_BEGIN_CLASS(CPointList, "Point list")
LO6RS_PROPERTY(m_points, "Points", sequence_type<Point>(object_type<Point>()));
LO6RS_END_CLASS()
void check(bool condition, const char* message_ptr) {
    if (!condition)
        throw std::runtime_error(message_ptr);
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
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
    CReflectedRecordLayout layout(Point::GetStaticClassInfo());
    const auto scalar = record_scalar<std::int32_t, CText>();
    layout.textDelimitedFields('(', ')', ',')
        .value("m_x", scalar)
        .value("m_y", scalar)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    return layout;
}
CReflectedRecordLayout lineLayout(const CReflectedRecordLayout& point,
                                  bool emit_points_bool = false) {
    CReflectedRecordLayout layout(Line::GetStaticClassInfo());
    layout.textDelimitedFields('(', ')', '-')
        .inlineTextObject<Point>("m_start", point, {"CPoint", emit_points_bool})
        .inlineTextObject<Point>("m_end", point, {"CPoint", emit_points_bool})
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    return layout;
}
void checkDecorated(const Line& line) {
    check(line == Line{{-3, 4}, {1, -2}}, "line coordinate round trip");
    check(line.dynamicProperty("Description").m_value.get<std::string>() == "A line property" &&
              line.m_start.dynamicProperty("Label").m_value.get<std::string>() ==
                  "A point property" &&
              line.m_end.dynamicProperties().empty(),
          "typed metadata round trip");
}
void testExact() {
    const auto point = pointLayout();
    const auto layout = lineLayout(point);
    const CTextKnownClassName name{"CLine", true};
    Line line{{-3, 4}, {1, -2}};
    check(encode_text_object(layout, line, name) == "CLine((-3, 4) - (1, -2))",
          "plain line golden");
    check(layout.encodeObject(line) == "((-3, 4) - (1, -2))", "body contains no class prefix");
    line.addDynamicProperty("Description", "string", std::string("A line property"));
    line.m_start.addDynamicProperty("Label", "string", std::string("A point property"));
    const auto bytes = encode_text_object(layout, line, name);
    const std::string golden =
        "CLine((-3, 4) + {\n    \"Label\" = string(\"A point property\");\n} - (1, -2)) + {\n"
        "    \"Description\" = string(\"A line property\");\n}";
    check(bytes == golden, "owner's specialized grammar golden");
    Line target;
    std::istringstream input(bytes + ";!");
    read_text_object(layout, input, bytes.size(), target, name);
    checkDecorated(target);
    check(input.get() == ';' && input.get() == '!', "enclosing separator retained");
    const auto named = encode_text_object(lineLayout(point, true), line, name);
    check(named.find("CPoint(-3, 4)") != std::string::npos &&
              named.find("CPoint(1, -2)") != std::string::npos,
          "emit optional matching class names");
    const auto bare = layout.encodeObject(line);
    for (const auto& spelling : {named, bare}) {
        std::istringstream valid(spelling);
        read_text_object(layout, valid, spelling.size(), target, name);
        checkDecorated(target);
    }
    const auto canonical = encode_text_object(layout, line, {{}, true});
    check(canonical.starts_with("\"lo6rs::CLine<std::int32_t>\""),
          "canonical template name quoted");
    std::istringstream canonical_input(canonical);
    read_text_object(layout, canonical_input, canonical.size(), target, name);
    checkDecorated(target);
    for (const std::string malformed :
         {"CColor((-3,4)-(1,-2))", "CLine(CColor(-3,4)-(1,-2))", "CLine(CPoint(-3,4)-CLine(1,-2))",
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
    budget.limits().m_maxGraphBytes = bytes.size() - 1;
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
    CReflectedRecordLayout binary(Point::GetStaticClassInfo());
    auto scalar = record_scalar<std::int32_t, CWire>();
    binary.sequenceFields<CWire>().value("m_x", scalar).value("m_y", scalar);
    rejects([&] { (void)lineLayout(binary); });
    rejects([&] { (void)encode_text_object(binary, Point{}, {}); });
}
void testEmbeddedCollection() {
    const auto point = pointLayout();
    CReflectedRecordLayout layout(CPointList::GetStaticClassInfo());
    layout.textDelimitedFields('(', ')', ',')
        .inlineTextObjects<Point>("m_points", text_collection(TextCollectionLayout::COMPACT), point,
                                  {"CPoint", false});
    CPointList source;
    source.m_points = {{1, 2}, {3, 4}};
    check(layout.encodeObject(source) == "([(1, 2);(3, 4);])", "embedded collection golden");
    source.m_points[0].addDynamicProperty("Label", "string", std::string("First"));
    auto bytes = layout.encodeObject(source);
    CPointList target;
    std::istringstream in(bytes);
    layout.readObject(in, bytes.size(), target);
    check(target.m_points == source.m_points &&
              target.m_points[0].dynamicProperty("Label").m_value.get<std::string>() == "First",
          "decorated embedded collection round trip");
    auto named = bytes;
    named.insert(named.find("(3, 4)"), "CPoint");
    std::istringstream named_in(named);
    layout.readObject(named_in, named.size(), target);
    check(target.m_points == source.m_points, "optional element class accepted");
    auto wrong = named;
    wrong.replace(wrong.find("CPoint"), 6, "CColor");
    std::istringstream wrong_in(wrong);
    rejects([&] { layout.readObject(wrong_in, wrong.size(), target); });
    check(target.m_points == source.m_points &&
              target.m_points[0].dynamicProperty("Label").m_value.get<std::string>() == "First",
          "mismatched element class does not publish collection");
    CContext limit;
    limit.limits().m_maxCollection = 1;
    rejects([&] { (void)layout.encodeObject(source, limit); });
    std::istringstream too_many(bytes);
    rejects([&] { layout.readObject(too_many, bytes.size(), target, limit); });
    check(target.m_points.size() == 2, "collection limit rollback");
    CReflectedRecordLayout wrong_boundary(CPointList::GetStaticClassInfo());
    rejects([&] {
        wrong_boundary.inlineTextObjects<Point>("m_points", counted_collection(varuint_index()),
                                                point);
    });
}
void testDefinition() {
    using Mode = DefaultSerializationTypes;
    const auto point = pointLayout();
    const auto layout = lineLayout(point);
    CSerializationRegistry registry;
    registry.registerClassLayout(Mode::TEXT, point);
    registry.registerClassLayout(Mode::TEXT, layout);
    CReflectedRecordLayout probe_layout(CFactoryProbe::GetStaticClassInfo());
    probe_layout.textDelimitedFields('(', ')', ',').value("m_value", record_scalar<int, CText>());
    registry.registerClassLayout(Mode::TEXT, probe_layout);
    Line source{{-3, 4}, {1, -2}};
    source.addDynamicProperty("Description", "string", std::string("A line property"));
    source.m_start.addDynamicProperty("Label", "string", std::string("A point property"));
    const auto bytes = encode_text_definition(source, registry, Mode::TEXT);
    check(bytes.starts_with("\"lo6rs::CLine<std::int32_t>\"("),
          "definition has canonical class name");
    std::istringstream in(bytes + ";!");
    auto restored_ptr = read_text_definition(in, bytes.size(), registry, Mode::TEXT);
    check(&restored_ptr->GetClassInfo() == &Line::GetStaticClassInfo(),
          "factory selects concrete line class");
    checkDecorated(dynamic_cast<const Line&>(*restored_ptr));
    check(in.get() == ';' && in.get() == '!', "definition preserves enclosing delimiter");
    std::istringstream wrong_base(bytes);
    rejects([&] {
        (void)read_text_definition(wrong_base, bytes.size(), registry, Mode::TEXT,
                                   Point::GetStaticClassInfo());
    });
    CFactoryProbe probe;
    probe.m_value = 42;
    const auto probe_bytes = encode_text_definition(probe, registry, Mode::TEXT);
    CFactoryProbe::s_constructed = 0;
    for (const std::string& malformed :
         {std::string("(42)"), std::string("Unknown(42)"), std::string("CLine((-3,4)-(1,-2))")}) {
        std::istringstream bad(malformed);
        rejects([&] { (void)read_text_definition(bad, malformed.size(), registry, Mode::TEXT); });
    }
    std::istringstream denied(probe_bytes);
    CContext policy;
    policy.policy().m_allowGraphClass = [](const CClassInfo&) { return false; };
    rejects([&] {
        (void)read_text_definition(denied, probe_bytes.size(), registry, Mode::TEXT,
                                   CObject::GetStaticClassInfo(), policy);
    });
    std::istringstream incompatible(probe_bytes);
    rejects([&] {
        (void)read_text_definition(incompatible, probe_bytes.size(), registry, Mode::TEXT,
                                   Line::GetStaticClassInfo());
    });
    check(CFactoryProbe::s_constructed == 0,
          "reject missing, unknown or disallowed class before factory");
    std::istringstream valid(probe_bytes);
    auto probe_ptr = read_text_definition(valid, probe_bytes.size(), registry, Mode::TEXT);
    check(CFactoryProbe::s_constructed == 1 &&
              dynamic_cast<CFactoryProbe&>(*probe_ptr).m_value == 42,
          "factory exactly once, correct body");
    auto truncated = bytes.substr(0, bytes.size() - 1);
    std::istringstream bad(truncated);
    rejects([&] { (void)read_text_definition(bad, bytes.size(), registry, Mode::TEXT); });
    rejects([&] { (void)encode_text_definition(source, registry, Mode::WIRE); });
    CSerializationRegistry ordinary;
    ordinary.registerOrdinaryClassMode(Mode::TEXT, Line::GetStaticClassInfo());
    rejects([&] { (void)encode_text_definition(source, ordinary, Mode::TEXT); });
    std::istringstream ordinary_input(bytes);
    rejects(
        [&] { (void)read_text_definition(ordinary_input, bytes.size(), ordinary, Mode::TEXT); });
}
void testInheritedProfileDefinition() {
    using Mode = DefaultSerializationTypes;
    CSerializationRegistry registry;
    CReflectedRecordLayout layout(CDerivedFactoryProbe::GetStaticClassInfo());
    layout.textDelimitedFields('(', ')', ',').value("m_value", record_scalar<int, CText>());
    registry.registerClassLayout(Mode::TEXT, layout);
    CDerivedFactoryProbe original;
    original.m_value = 17;
    const auto bytes = encode_text_definition(original, registry, Mode::TEXT);
    CContext selected;
    selected.select(CFactoryProbe::GetStaticClassInfo(), "game");
    CFactoryProbe::s_constructed = 0;
    int authorization_calls = 0;
    selected.policy().m_allowGraphClass = [&](const CClassInfo&) {
        ++authorization_calls;
        return true;
    };
    std::istringstream denied(bytes);
    rejects([&] {
        (void)read_text_definition(denied, bytes.size(), registry, Mode::TEXT,
                                   CObject::GetStaticClassInfo(), selected);
    });
    check(CFactoryProbe::s_constructed == 0 && authorization_calls == 0,
          "inherited profile reached native definition factory");
    rejects([&] { (void)encode_text_definition(original, registry, Mode::TEXT, selected); });
    std::istringstream allowed(bytes);
    auto restored_ptr = read_text_definition(allowed, bytes.size(), registry, Mode::TEXT);
    check(CFactoryProbe::s_constructed == 1 &&
              dynamic_cast<CDerivedFactoryProbe&>(*restored_ptr).m_value == 17,
          "unshimmed structural definition changed");
}

} // namespace
int main() {
    try {
        configure_dynamic_properties({{"string", string_type()}});
        testExact();
        testDefinition();
        testInheritedProfileDefinition();
        testEmbeddedCollection();
        std::cout << "Text structural objects passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
