#include <lo6rs/point.hpp>
#include <lo6rs/lists/positional_type.hpp>
#include <sstream>
#include <stdexcept>
using namespace lo6rs;
using namespace lo6rs::serialization;
using Point = CPoint<std::int32_t>;
struct CPath : CObject {
    CVariableList<Point> m_points{object_type<Point>(), {{-3, 4}, {1, -2}}};
    LO6RS_DECLARE_CLASS(CPath, CObject);
};
LO6RS_BEGIN_CLASS(CPath, "Path")
LO6RS_PROPERTY(m_points, "Points", variable_list_type(object_type<Point>()));
LO6RS_END_CLASS()
namespace {
void check(bool condition) {
    if (!condition)
        throw std::runtime_error("structural list check failed");
}
template <class Action> void reject(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("invalid structural list accepted");
}
} // namespace
int main() {
    CSerializationRegistry registry;
    using Mode = DefaultSerializationTypes;
    CPath source;
    CReflectedRecordLayout point(Point::GetStaticClassInfo());
    const auto coordinate = record_scalar<std::int32_t, CText>();
    point.textDelimitedFields('(', ')', ',')
        .value("m_x", coordinate)
        .value("m_y", coordinate)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    CReflectedRecordLayout path(CPath::GetStaticClassInfo());
    path.textListBody<Point>("m_points", point, {"CPoint", false})
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    check(path.encodeObject(source) == "[\n    (-3, 4);\n    (1, -2);\n]");
    configure_dynamic_properties({{"string", string_type()}});
    source.m_points.at(0).addDynamicProperty("Label", "string", std::string("Start"));
    source.addDynamicProperty("Description", "string", std::string("Path"));
    auto bytes = path.encodeObject(source);
    CPath decoded;
    std::istringstream in(bytes + "!");
    path.readObject(in, bytes.size(), decoded);
    check(in.get() == '!' && decoded.m_points.at(0) == Point(-3, 4));
    check(decoded.m_points.at(0).dynamicProperty("Label").m_value.get<std::string>() == "Start");
    check(decoded.dynamicProperty("Description").m_value.get<std::string>() == "Path");
    auto named = bytes;
    named.insert(named.find("(-3"), "CPoint");
    std::istringstream named_in(named);
    path.readObject(named_in, named.size(), decoded);
    auto wrong = named;
    wrong.replace(wrong.find("CPoint"), 6, "CColor");
    std::istringstream wrong_in(wrong);
    reject([&] { path.readObject(wrong_in, wrong.size(), decoded); });
    check(path.encodeObject(decoded) == bytes);
    CContext limit;
    limit.limits().m_maxCollection = 1;
    reject([&] { (void)path.encodeObject(source, limit); });
    CPath larger;
    larger.m_points.insertAt(2, Point(5, 6));
    const auto large_bytes = path.encodeObject(larger);
    limit.limits().m_maxCollection = 2;
    std::istringstream large_in(large_bytes);
    reject([&] { path.readObject(large_in, large_bytes.size(), decoded, limit); });
    check(path.encodeObject(decoded) == bytes);
    reject([&] { path.sequenceFields<CText>(); });
    reject([&] { path.constant("extra", 1, zigzag_integer()); });
    CReflectedRecordLayout already(CPath::GetStaticClassInfo());
    already.constant("marker", 1, zigzag_integer());
    reject([&] { already.textListBody<Point>("m_points", point); });
    CReflectedRecordLayout binary(CPath::GetStaticClassInfo());
    const auto child_ptr = registry.selectInlineLayout(Point{}, Mode::WIRE);
    binary.inlineList<Point>("m_points", counted_collection(varuint_index()), *child_ptr);
    reject([&] { (void)binary.encodeObject(source); });
    CPath plain;
    const std::string golden("\x02\x02\x05\x08\x02\x02\x03", 7);
    check(binary.encodeObject(plain) == golden);
    std::istringstream valid(golden);
    binary.readObject(valid, golden.size(), plain);
    check(plain.m_points.at(1) == Point(1, -2));
    std::istringstream incompatible(golden);
    reject([&] { binary.readObject(incompatible, golden.size(), decoded); });
    check(incompatible.tellg() == 0 && path.encodeObject(decoded) == bytes);
}
