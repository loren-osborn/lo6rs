#include <lo6rs/polygon.hpp>
#include <lo6rs/reflected_geometry.hpp>
#include <iostream>
#include <source_location>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
using Point = CPoint<int>;
using Polygon = CPolygon<int>;
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("supplementary metadata check failed at line " +
                                 std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected supplementary metadata rejection");
}
class CNonseekableInput final : public std::streambuf {
    std::string m_bytes;

public:
    explicit CNonseekableInput(std::string bytes) : m_bytes(std::move(bytes)) {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }
};
struct CLevel : CObject {
    Point m_first, m_second;
    std::vector<Point> m_points;
    Polygon m_polygon;
    int m_tail{};
    bool m_bStripMetadata = false;
    LO6RS_DECLARE_CLASS(CLevel, CObject);
};
LO6RS_BEGIN_CLASS(CLevel, "Level")
LO6RS_PROPERTY(m_first, "First", object_type<Point>());
builder_ptr->addManagedProperty(CName{"m_second", "Second"}, &Lo6rsSelf::m_second,
                                object_type<Point>(), [](auto& object, const Point& value) {
                                    object.m_second = value;
                                    if (object.m_bStripMetadata)
                                        object.m_second.setDynamicProperties({});
                                });
LO6RS_PROPERTY(m_points, "Points", sequence_type<Point>(object_type<Point>()));
LO6RS_PROPERTY(m_polygon, "Polygon", object_type<Polygon>());
LO6RS_PROPERTY(m_tail, "Tail", integer_type<int>(0, 100));
LO6RS_END_CLASS()

template <class F> CReflectedRecordLayout layout(unsigned int mode) {
    CSerializationRegistry registry;
    auto point_ptr = registry.selectInlineLayout(Point{}, mode);
    auto polygon_ptr = registry.selectInlineLayout(Polygon{}, mode);
    CReflectedRecordLayout result(CLevel::GetStaticClassInfo());
    result.inlineObject<Point>("m_first", *point_ptr)
        .inlineObject<Point>("m_second", *point_ptr)
        .inlineObjects<Point>("m_points", counted_collection(varuint_index()), *point_ptr)
        .inlineObject<Polygon>("m_polygon", *polygon_ptr)
        .value("m_tail", record_scalar<int, F>());
    return result;
}
void decorate(CObject& object, int value) {
    object.addDynamicProperty("Score", "int", value);
}
int score(const CObject& object) {
    return object.dynamicProperty("Score").m_value.get<int>();
}
// Independent writer for deliberately malformed carriers.
template <class F>
void entry(std::ostream& out, std::string_view field, std::optional<std::size_t> index,
           std::string_view cls, std::string_view key, std::string_view tag, int value) {
    F::sequenceBeginWrite(out, 1);
    F::stringWrite(out, field);
    F::template scalarWrite<bool>(out, index.has_value());
    if (index)
        F::sequenceBeginWrite(out, *index);
    F::stringWrite(out, cls);
    F::sequenceBeginWrite(out, 1);
    F::stringWrite(out, key);
    F::stringWrite(out, tag);
    F::template scalarWrite<int>(out, value);
}
template <class F> void exercise(unsigned int mode) {
    auto plan = layout<F>(mode);
    CLevel source;
    source.m_first = source.m_second = Point{1, 2};
    source.m_points = {{3, 4}, {3, 4}};
    source.m_polygon = Polygon({{5, 6}, {7, 8}});
    source.m_tail = 7;
    const auto empty = plan.template encodeSupplemented<F>(source);
    check(empty.m_primary == plan.encodeObject(source));
    decorate(source, 1);
    decorate(source.m_first, 2);
    decorate(source.m_second, 3);
    decorate(source.m_points[1], 4);
    decorate(source.m_polygon.m_vertices.at(0), 5);
    source.m_second.addDynamicProperty("Label", "string", std::string("game-specific"));
    rejects([&] { (void)plan.encodeObject(source); });
    const auto bytes = plan.template encodeSupplemented<F>(source);
    const auto checked = plan.template tryEncodeSupplemented<F>(source);
    check(checked.hasValue());
    check(checked.value().m_primary == bytes.m_primary &&
          checked.value().m_supplementary == bytes.m_supplementary);
    check(bytes.m_primary == empty.m_primary && bytes.m_supplementary != empty.m_supplementary);
    check(score(source) == 1 && score(source.m_first) == 2 && score(source.m_second) == 3 &&
          score(source.m_points[1]) == 4 && score(source.m_polygon.m_vertices.at(0)) == 5);
    CLevel target;
    target.m_first = {-9, -8};
    decorate(target.m_first, 9);
    auto read = [&](const CSupplementedRecord& data, const CContext& c = CContext{}) {
        CNonseekableInput primary_buffer(data.m_primary + "!");
        CNonseekableInput metadata_buffer(data.m_supplementary + "?");
        std::istream primary(&primary_buffer), metadata(&metadata_buffer);
        plan.template readSupplemented<F>(primary, data.m_primary.size(), metadata,
                                          data.m_supplementary.size(), target, c);
        check(primary.get() == '!' && metadata.get() == '?');
    };
    read(bytes);
    auto unchanged = [&] {
        const auto now = plan.template encodeSupplemented<F>(target);
        check(now.m_primary == bytes.m_primary && now.m_supplementary == bytes.m_supplementary);
    };
    unchanged();
    {
        std::istringstream primary(bytes.m_primary), metadata(bytes.m_supplementary);
        check(plan.template tryReadSupplemented<F>(primary, bytes.m_primary.size(), metadata,
                                                   bytes.m_supplementary.size(), target)
                  .hasValue());
        unchanged();
    }
    {
        std::istringstream primary(bytes.m_primary), metadata(bytes.m_supplementary.substr(0, 1));
        check(plan.template tryReadSupplemented<F>(primary, bytes.m_primary.size(), metadata,
                                                   bytes.m_supplementary.size(), target)
                  .encounteredError());
        unchanged();
    }
    check(score(target.m_first) == 2 && score(target.m_second) == 3 &&
          target.m_points[0].dynamicProperties().empty() && score(target.m_points[1]) == 4 &&
          score(target.m_polygon.m_vertices.at(0)) == 5 &&
          target.m_second.dynamicProperty("Label").m_value.get<std::string>() == "game-specific");
    CLevel other = source;
    other.m_first.m_x = 81;
    other.m_tail = 99;
    const auto replacement = plan.template encodeSupplemented<F>(other);
    for (std::size_t n = 0; n < replacement.m_supplementary.size(); ++n) {
        rejects([&] { read({replacement.m_primary, replacement.m_supplementary.substr(0, n)}); });
        unchanged();
    }
    for (std::size_t n = 0; n < replacement.m_primary.size(); ++n) {
        rejects([&] { read({replacement.m_primary.substr(0, n), replacement.m_supplementary}); });
        unchanged();
    }
    rejects([&] { read({replacement.m_primary, replacement.m_supplementary + "!"}); });
    unchanged();
    const auto cls = Point::GetStaticClassInfo().name().m_programmatic;
    auto malformed = [&](std::string_view field, std::optional<std::size_t> index,
                         std::string_view class_name, std::string_view key = "Score",
                         std::string_view tag = "int", int value = 4, bool duplicate = false) {
        std::ostringstream out;
        F::sequenceBeginWrite(out, duplicate ? 2 : 1);
        entry<F>(out, field, index, class_name, key, tag, value);
        if (duplicate)
            entry<F>(out, field, index, class_name, key, tag, value);
        rejects([&] { read({replacement.m_primary, out.str()}); });
        unchanged();
    };
    malformed("m_missing", {}, cls);
    malformed("m_first", 0, cls);
    malformed("m_points", {}, cls);
    malformed("m_points", 2, cls);
    malformed("m_first", {}, "wrong-class");
    malformed("m_first", {}, cls, "m_x");
    malformed("m_first", {}, cls, "X");
    malformed("m_first", {}, cls, "Score", "missing-tag");
    malformed("m_first", {}, cls, "Score", "int", 101);
    malformed("m_first", {}, cls, "Score", "int", 4, true);
    target.m_bStripMetadata = true;
    rejects([&] { read(replacement); });
    unchanged();
    target.m_bStripMetadata = false;
    CContext limited;
    limited.limits().m_maxGraphBytes = bytes.m_primary.size() + bytes.m_supplementary.size() - 1;
    rejects([&] { (void)plan.template encodeSupplemented<F>(source, limited); });
    rejects([&] { read(bytes, limited); });
    unchanged();
    limited = {};
    limited.limits().m_maxCollection = 5; // five native fields, but six metadata values
    rejects([&] { (void)plan.template encodeSupplemented<F>(source, limited); });
    rejects([&] { read(bytes, limited); });
    unchanged();
    limited = {};
    limited.limits().m_maxBlobBytes = bytes.m_supplementary.size() - 1;
    rejects([&] { (void)plan.template encodeSupplemented<F>(source, limited); });
    rejects([&] { read(bytes, limited); });
    unchanged();
    CContext selected;
    selected.knowledge().m_profiles.emplace(CClassReference(&Point::GetStaticClassInfo), "legacy");
    rejects([&] { (void)plan.template encodeSupplemented<F>(source, selected); });
    rejects([&] { read(bytes, selected); });
    unchanged();
    source.m_first.replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { (void)plan.template encodeSupplemented<F>(source); });
    source.m_first.replaceGenericData(nullptr);
    target.m_first.replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { read(empty); });
    check(target.m_first.genericData());
    target.m_first.replaceGenericData(nullptr);
    unchanged();
    source.m_first.addDynamicProperty("Compound", "vector", std::vector<int>{1, 2});
    rejects([&] { (void)plan.template encodeSupplemented<F>(source); });
    read(empty);
    const auto cleared = plan.template encodeSupplemented<F>(target);
    check(cleared.m_primary == empty.m_primary && cleared.m_supplementary == empty.m_supplementary);
    check(plan.encodeObject(target) == empty.m_primary);
}
} // namespace
int main() {
    try {
        configure_dynamic_properties({{"int", integer_type<int>(0, 100)},
                                      {"string", string_type()},
                                      {"vector", sequence_type<int>(integer_type<int>())}});
        exercise<CBinary>(DefaultSerializationTypes::BINARY);
        exercise<CWire>(DefaultSerializationTypes::WIRE);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
