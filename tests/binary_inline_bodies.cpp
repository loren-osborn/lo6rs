#include <lo6rs/reflected_geometry.hpp>
#include <lo6rs/polygon.hpp>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
using Point = CPoint<std::int32_t>;
using Mode = DefaultSerializationTypes;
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
    throw std::runtime_error("expected bounded binary inline body error");
}
struct CEnvelope : CObject {
    Point m_point;
    std::vector<Point> m_points;
    std::optional<Point> m_optional;
    CLine<std::int32_t> m_line;
    int m_tail{};
    LO6RS_DECLARE_CLASS(CEnvelope, CObject);
};
LO6RS_BEGIN_CLASS(CEnvelope, "Envelope")
LO6RS_PROPERTY(m_point, "Point", object_type<Point>());
LO6RS_PROPERTY(m_points, "Points", sequence_type<Point>(object_type<Point>()));
LO6RS_PROPERTY(m_optional, "Optional", optional_type(object_type<Point>()));
LO6RS_PROPERTY(m_line, "Line", object_type<CLine<std::int32_t>>());
LO6RS_PROPERTY(m_tail, "Tail", integer_type<int>());
LO6RS_END_CLASS()

void record_descriptions() {
    CSerializationRegistry registry;
    const Point point{1, 2};
    const auto native = registry.selectInlineLayout(point, Mode::BINARY)->binaryDescription();
    const auto wire = registry.selectInlineLayout(point, Mode::WIRE)->binaryDescription();
    check(native && wire && native != wire, "missing scalar framing evidence");
    check(!registry.selectInlineLayout(point, Mode::TEXT)->binaryDescription(),
          "Text advertised as a binary record");
    const auto& fields = native->m_children.at(0).m_children;
    check(fields.size() == 2 && fields[0].m_settings.at(0) == "m_x" &&
              fields[0].m_children.at(0).m_settings.at(0) == "little-endian",
          "record evidence does not describe physical fields");
    CReflectedRecordLayout swapped(Point::staticClassInfo());
    swapped.sequenceFields<CBinary>().value("m_y", record_scalar<std::int32_t, CBinary>())
        .value("m_x", record_scalar<std::int32_t, CBinary>());
    check(swapped.binaryDescription() != native, "record order not described");
    CReflectedRecordLayout unknown(Point::staticClassInfo());
    unknown.value("m_x", record_integer<std::int32_t>(little_endian_integer()))
        .value("m_y", record_scalar<std::int32_t, CBinary>());
    check(!unknown.binaryDescription(), "unknown codec advertised as described");
    check(registry.selectInlineLayout(CLine<std::int32_t>{}, Mode::BINARY)->binaryDescription().has_value(),
          "nested record evidence missing");
    check(registry.selectInlineLayout(CPolygon<std::int32_t>{}, Mode::BINARY)->binaryDescription().has_value(),
          "counted nested list evidence missing");
}
template <class F> void direct(unsigned int mode, bool custom_bool = false) {
    CSerializationRegistry registry;
    if constexpr (std::same_as<F, CBinary>)
        registry.replaceMode(mode, CDocumentConfiguration::packed());
    else if (custom_bool) {
        auto config = CStreamConfiguration::native(StreamGrammar::WIRE);
        config.m_values.m_pIntegers = little_endian_integer();
        registry.replaceMode(mode, CDocumentConfiguration{config});
    }
    const auto plan_ptr = registry.lookup(mode);
    const auto options = registry.binaryInlineContext(mode);
    CEnvelope source;
    source.m_point = {-3, 4};
    source.m_points = {{11, -2}, {33, 44}};
    source.m_optional = Point{7, 8};
    source.m_line = CLine<std::int32_t>{{1, 2}, {3, 4}};
    source.m_tail = 17;
    const auto original = plan_ptr->encodeObject(source);
    const auto bytes = plan_ptr->encodeObject(source, options);
    const auto body = registry.selectInlineLayout(source.m_point, mode)->encodeObject(source.m_point);
    std::ostringstream prefix;
    F::sequenceBeginWrite(prefix, body.size());
    check(bytes.starts_with(prefix.str() + body) && bytes != original,
          "selected embedded body framing not used");
    CEnvelope target;
    auto read = [&](const std::string& input, std::size_t size, const CContext& c) {
        std::istringstream in(input);
        plan_ptr->readObject(in, size, target, c);
        return in.get();
    };
    check(read(bytes + "!", bytes.size(), options) == '!', "following input consumed");
    auto unchanged = [&] {
        check(target.m_point == source.m_point && target.m_points == source.m_points &&
                  target.m_optional == source.m_optional &&
                  target.m_line.m_start == source.m_line.m_start &&
                  target.m_line.m_end == source.m_line.m_end && target.m_tail == source.m_tail,
              "embedded round trip or rollback failed");
    };
    unchanged();
    // A valid prefix must not publish even if the destination differs.
    CEnvelope replacement = source;
    replacement.m_point = {101, 102};
    replacement.m_tail = 99;
    const auto replacement_bytes = plan_ptr->encodeObject(replacement, options);
    rejects([&] { (void)read(replacement_bytes + "!", replacement_bytes.size() + 1, options); });
    unchanged();
    for (std::size_t n = 0; n < replacement_bytes.size(); ++n) {
        rejects([&] { (void)read(replacement_bytes.substr(0, n), n, options); });
        unchanged();
    }
    for (auto extent : {body.size() - 1, body.size() + 1}) {
        std::ostringstream bad_prefix;
        F::sequenceBeginWrite(bad_prefix, extent);
        auto bad = bad_prefix.str() + bytes.substr(prefix.str().size());
        rejects([&] { (void)read(bad, bad.size(), options); });
        unchanged();
    }
    rejects([&] { (void)read(bytes + "!", bytes.size() + 1, options); });
    unchanged();
    auto limited = options;
    limited.m_maxBlobBytes = body.size() - 1;
    rejects([&] { (void)plan_ptr->encodeObject(source, limited); });
    rejects([&] { (void)read(bytes, bytes.size(), limited); });
    unchanged();
    limited = options;
    limited.m_maxDepth = 1;
    rejects([&] { (void)plan_ptr->encodeObject(source, limited); });
    rejects([&] { (void)read(bytes, bytes.size(), limited); });
    unchanged();
    registry.registerClassMode(mode, Point::staticClassInfo());
    registry.registerClassMode(mode, CLine<std::int32_t>::staticClassInfo());
    check(plan_ptr->encodeObject(source, options) == bytes, "registry snapshot changed");
    check(plan_ptr->encodeObject(source, registry.binaryInlineContext(mode)) == original,
          "ordinary application override ignored");
    registry.removeClassMode(mode, Point::staticClassInfo());
    registry.registerClassMode(mode, Point::staticClassInfo(), CDocumentConfiguration::text());
    rejects([&] { (void)plan_ptr->encodeObject(source, registry.binaryInlineContext(mode)); });
    registry.removeClassMode(mode, Point::staticClassInfo());
    CReflectedRecordLayout text(Point::staticClassInfo());
    text.sequenceFields<CText>().value("m_x", record_scalar<std::int32_t, CText>())
        .value("m_y", record_scalar<std::int32_t, CText>());
    registry.registerClassMode(mode, text);
    rejects([&] { (void)plan_ptr->encodeObject(source, registry.binaryInlineContext(mode)); });
    check(plan_ptr->encodeObject(source) == original, "historical default changed");
    // A configured Wire sibling retains the configured fixed integer codec,
    // while the selected point body retains its explicitly chosen Wire codec.
    if (custom_bool) {
        std::ostringstream tail;
        CBinary::scalarWrite(tail, source.m_tail);
        CWire::sequenceBeginWrite(tail, 0); // root dynamic-property count
        check(bytes.ends_with(tail.str()), "configured sibling codec was lost");
    }
    source.m_point.addDynamicProperty("Label", "string", std::string("metadata"));
    rejects([&] { (void)plan_ptr->encodeObject(source, options); });
    source.m_point = Point{-3, 4};
    std::ostringstream tree;
    rejects([&] { plan_ptr->writeTree(tree, source, options); });
    check(tree.str().empty(), "unsupported tree emitted bytes");
    std::ostringstream graph;
    rejects([&] { plan_ptr->writeGraph(graph, source, options); });
    check(graph.str().empty(), "unsupported graph emitted bytes");
    std::istringstream bad_tree(bytes), bad_graph(bytes);
    rejects([&] { (void)plan_ptr->readTree(bad_tree, options); });
    rejects([&] { (void)plan_ptr->readGraph(bad_graph, options); });
    check(bad_tree.tellg() == 0 && bad_graph.tellg() == 0,
          "unsupported traversal consumed input");
    auto recovery = options;
    recovery.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    rejects([&] { (void)plan_ptr->encodeObject(source, recovery); });
    CSerializationRegistry ordinary;
    rejects([&] { (void)ordinary.lookup(Mode::TEXT)->encodeObject(source, options); });
    rejects([&] { (void)ordinary.lookup(Mode::BINARY)->encodeObject(source, options); });
}
} // namespace
int main() {
    try {
        configure_dynamic_properties({{"string", string_type()}});
        CSerializationRegistry registry;
        rejects([&] { (void)registry.binaryInlineContext(Mode::BINARY); });
        rejects([&] { (void)registry.binaryInlineContext(Mode::TEXT); });
        record_descriptions();
        direct<CBinary>(Mode::BINARY);
        direct<CWire>(Mode::WIRE);
        direct<CWire>(Mode::WIRE, true);
        std::cout << "bounded binary inline bodies passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
