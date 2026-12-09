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
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n'; return 1;
    }
}
