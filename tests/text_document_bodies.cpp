#include <lo6rs/reflected_geometry.hpp>
#include <lo6rs/serialization/text_object.hpp>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
using Point = CPoint<std::int32_t>;
void check(bool condition, const char* message_ptr) {
    if (!condition)
        throw std::runtime_error(message_ptr);
}
template <class Action> void rejects(Action action) {
    try { action(); } catch (const CError&) { return; }
    throw std::runtime_error("expected Text document body error");
}
struct CEnvelope : CObject {
    Point m_point;
    int m_tail{};
    LO6RS_DECLARE_CLASS(CEnvelope, CObject);
};
LO6RS_BEGIN_CLASS(CEnvelope, "Envelope")
LO6RS_PROPERTY(m_point, "Point", object_type<Point>());
LO6RS_PROPERTY(m_tail, "Tail", integer_type<int>());
LO6RS_END_CLASS()
void direct() {
    CSerializationRegistry registry;
    using Mode = DefaultSerializationTypes;
    CReflectedRecordLayout point(Point::staticClassInfo());
    auto coordinate = record_scalar<std::int32_t, CText>();
    point.textDelimitedFields('(', ')', ',').value("m_x", coordinate).value("m_y", coordinate)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    registry.registerClassMode(Mode::TEXT, point);
    const auto plan_ptr = registry.lookup(Mode::TEXT);
    const auto options = registry.textDocumentContext(Mode::TEXT);
    CEnvelope source;
    source.m_point = Point{-3, 4};
    source.m_point.addDynamicProperty("Label", "string", std::string("Start"));
    source.m_tail = 17;
    const auto original = plan_ptr->encodeObject(source);
    const auto specialized = plan_ptr->encodeObject(source, options);
    check(specialized.find("(-3, 4) + {") != std::string::npos && specialized != original, "selected embedded Text body not used");
    CEnvelope target;
    std::istringstream input(specialized + "!");
    plan_ptr->readObject(input, specialized.size(), target, options);
    check(target.m_point == source.m_point && target.m_tail == 17 && input.get() == '!', "ordinary direct round trip");
    check(target.m_point.dynamicProperty("Label").m_value.get<std::string>() == "Start", "embedded metadata dropped");
    std::istringstream wrong(specialized + "!");
    rejects([&] { plan_ptr->readObject(wrong, specialized.size() + 1, target, options); });
    check(target.m_tail == 17 && target.m_point == source.m_point, "direct extent rejection changed target");
    const auto direct_point = plan_ptr->encodeObject(source.m_point, options);
    check(direct_point == point.encodeObject(source.m_point), "root body selection");
    Point restored{10, 11};
    std::istringstream root_bad(direct_point + "!");
    rejects([&] { plan_ptr->readObject(root_bad, direct_point.size() + 1, restored, options); });
    check(restored == Point(10, 11), "root extent failure committed");
    std::istringstream root_good(direct_point);
    plan_ptr->readObject(root_good, direct_point.size(), restored, options);
    check(restored == source.m_point && restored.dynamicProperties().size() == 1, "root reconstruction");
    rejects([&] { (void)point.encodeObject(source.m_point, options); });
    registry.replaceClassMode(Mode::TEXT, Point::staticClassInfo(), CDocumentConfiguration::wire());
    rejects([&] { (void)plan_ptr->encodeObject(source, registry.textDocumentContext(Mode::TEXT)); });
    registry.removeClassMode(Mode::TEXT, Point::staticClassInfo());
    registry.registerClassMode(Mode::TEXT, Point::staticClassInfo());
    check(plan_ptr->encodeObject(source, options) == specialized, "policy snapshot changed");
    check(plan_ptr->encodeObject(source, registry.textDocumentContext(Mode::TEXT)) == original, "ordinary override ignored");
    auto binary_ptr = registry.lookup(Mode::BINARY);
    rejects([&] { (void)binary_ptr->encodeObject(source, options); });
    rejects([&] { (void)registry.lookup(Mode::WIRE)->encodeObject(source, options); });
    rejects([&] { (void)registry.textDocumentContext(Mode::WIRE); });
    std::ostringstream untouched;
    untouched << "prefix";
    rejects([&] { plan_ptr->writeGraph(untouched, source, options); });
    check(untouched.str() == "prefix", "unsupported graph wrote output");
    std::istringstream graph_input(specialized);
    rejects([&] { (void)plan_ptr->readGraph(graph_input, options); });
    check(graph_input.tellg() == 0, "unsupported graph consumed input");
    auto custom = CStreamConfiguration::native(StreamGrammar::TEXT);
    custom.m_textSyntax->m_separator = ',';
    CCompiledDocumentFormat non_native(CDocumentConfiguration{custom});
    rejects([&] { (void)non_native.encodeObject(source, options); });
    auto permissive = options;
    permissive.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    rejects([&] { (void)plan_ptr->encodeObject(source, permissive); });
}
void prefix() {
    CReflectedRecordLayout layout(Point::staticClassInfo());
    auto coordinate = record_scalar<std::int32_t, CText>();
    layout.textDelimitedFields('(', ')', ',').value("m_x", coordinate).value("m_y", coordinate)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    Point source{-3, 4}, target{7, 8};
    source.addDynamicProperty("Label", "string", std::string("Start"));
    auto body = layout.encodeObject(source);
    std::istringstream in(body + ";next");
    layout.readTextPrefix(in, target);
    check(target == source && target.dynamicProperty("Label").m_value.get<std::string>() == "Start", "prefix reconstruction");
    check(in.get() == ';', "prefix consumed enclosing separator");
    std::istringstream rejected(body + "!");
    target = Point{7, 8};
    rejects([&] { layout.readTextPrefix(rejected, target, {}, [] { throw CError("outer extent mismatch"); }); });
    check(target == Point(7, 8) && target.dynamicProperties().empty(), "extent check committed partial record");
    std::istringstream truncated(body.substr(0, body.size() - 1));
    rejects([&] { layout.readTextPrefix(truncated, target); });
    check(target == Point(7, 8), "truncated prefix replaced target");
    CReflectedRecordLayout binary(Point::staticClassInfo());
    binary.sequenceFields<CBinary>().value("m_x", record_scalar<std::int32_t, CBinary>()).value("m_y", record_scalar<std::int32_t, CBinary>());
    std::istringstream wrong(body);
    rejects([&] { binary.readTextPrefix(wrong, target); });
    check(wrong.tellg() == 0, "non-Text prefix consumed input");
}
} // namespace
int main() {
    try {
        configure_dynamic_properties({{"string", string_type()}});
        prefix();
        direct();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n'; return 1;
    }
}
