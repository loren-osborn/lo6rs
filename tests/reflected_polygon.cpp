#include <lo6rs/polygon.hpp>
#include <sstream>
#include <stdexcept>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition) {
    if (!condition)
        throw std::runtime_error("reflected polygon check failed");
}
template <class Action> void reject(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("invalid polygon representation accepted");
}
using Point = CPoint<std::int32_t>;
using Polygon = CPolygon<std::int32_t>;
using Mode = DefaultSerializationTypes;
static_assert(std::derived_from<Polygon, CObject>);
static_assert(std::derived_from<decltype(Polygon::m_vertices), CVirtualList>);
void defaults() {
    Polygon source({{-3, 4}, {1, -2}});
    const std::vector<CPoint2<std::int32_t>> legacy{{-3, 4}, {1, -2}};
    auto legacy_ptr = polygon_type(integer_type<std::int32_t>());
    const auto& property = source.GetClassInfo().property("m_vertices");
    check(property.type().elementType()->referencedClass() == &Point::GetStaticClassInfo());
    check(&CPolygon<double>::GetStaticClassInfo() != &Polygon::GetStaticClassInfo());
    for (auto mode : {Mode::TEXT, Mode::BINARY, Mode::WIRE}) {
        const auto& format_ref = mode == Mode::TEXT     ? format<CText>()
                                 : mode == Mode::BINARY ? format<CBinary>()
                                                        : format<CWire>();
        std::ostringstream old;
        legacy_ptr->write(old, &legacy, format_ref, {});
        const auto bytes = source.serialize(mode);
        check(bytes == old.str());
        Polygon target;
        std::istringstream in(bytes + "!");
        target.deserialize(in, bytes.size(), mode);
        check(target == source && in.get() == '!');
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            std::istringstream truncated(bytes.substr(0, i));
            reject([&] { target.deserialize(truncated, bytes.size(), mode); });
            check(target == source);
        }
        const Polygon empty;
        const auto empty_bytes = empty.serialize(mode);
        std::istringstream empty_in(empty_bytes);
        target.deserialize(empty_in, empty_bytes.size(), mode);
        check(target.m_vertices.size() == 0);
    }
    CSerializationRegistry registry;
    const auto original_ptr = registry.select(source, Mode::WIRE);
    CReflectedRecordLayout point(Point::GetStaticClassInfo());
    const auto coordinate =
        record_integer<std::int32_t>(fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER));
    point.value("m_y", coordinate).value("m_x", coordinate);
    registry.registerClassLayout(Mode::WIRE, point);
    const std::string alternate("\x02\x00\x04\xff\xfd\xff\xfe\x00\x01", 9);
    check(source.serialize(Mode::WIRE, registry) == alternate);
    check(original_ptr->encodeObject(source) == source.serialize(Mode::WIRE));
    Polygon target;
    std::istringstream in(alternate);
    target.deserialize(in, alternate.size(), Mode::WIRE, registry);
    check(target == source);
    registry.removeClassMode(Mode::WIRE, Point::GetStaticClassInfo());
    registry.registerOrdinaryClassMode(Mode::WIRE, Point::GetStaticClassInfo());
    reject([&] { (void)source.serialize(Mode::WIRE, registry); });
}
void metadata() {
    configure_dynamic_properties({{"string", string_type()}});
    Polygon source({{-3, 4}, {1, -2}});
    source.m_vertices.at(0).addDynamicProperty("Label", "string", std::string("Corner"));
    source.addDynamicProperty("Description", "string", std::string("Boundary"));
    auto bytes = source.serialize(Mode::TEXT);
    Polygon target;
    std::istringstream in(bytes + "!");
    target.deserialize(in, bytes.size(), Mode::TEXT);
    check(target == source && in.get() == '!');
    check(target.dynamicProperty("Description").m_value.get<std::string>() == "Boundary");
    check(target.m_vertices.at(0).dynamicProperty("Label").m_value.get<std::string>() == "Corner");
    check(target.serialize(Mode::TEXT) == bytes);
    reject([&] { (void)source.serialize(Mode::BINARY); });
    reject([&] { (void)source.serialize(Mode::WIRE); });
    Polygon point_only({{-3, 4}});
    point_only.m_vertices.at(0).addDynamicProperty("Label", "string", std::string("Corner"));
    reject([&] { (void)point_only.serialize(Mode::WIRE); });
    CSerializationRegistry registry;
    registry.registerOrdinaryClassMode(Mode::WIRE, Polygon::GetStaticClassInfo());
    const auto full = source.serialize(Mode::WIRE, registry);
    Polygon restored;
    std::istringstream full_in(full);
    restored.deserialize(full_in, full.size(), Mode::WIRE, registry);
    check(restored == source &&
          restored.m_vertices.at(0).dynamicProperty("Label").m_value.get<std::string>() ==
              "Corner");
    check(restored.dynamicProperty("Description").m_value.get<std::string>() == "Boundary");
}
} // namespace
int main() {
    defaults();
    metadata();
}
