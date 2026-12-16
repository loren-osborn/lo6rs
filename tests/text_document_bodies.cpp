#include <lo6rs/reflected_geometry.hpp>
#include <lo6rs/polygon.hpp>
#include <lo6rs/maps.hpp>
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
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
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
    CReflectedRecordLayout point(Point::GetStaticClassInfo());
    auto coordinate = record_scalar<std::int32_t, CText>();
    point.textDelimitedFields('(', ')', ',')
        .value("m_x", coordinate)
        .value("m_y", coordinate)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    registry.registerClassLayout(Mode::TEXT, point);
    const auto plan_ptr = registry.lookup(Mode::TEXT);
    const auto options = registry.textDocumentContext(Mode::TEXT);
    CEnvelope source;
    source.m_point = Point{-3, 4};
    source.m_point.addDynamicProperty("Label", "string", std::string("Start"));
    source.m_tail = 17;
    const auto original = plan_ptr->encodeObject(source);
    const auto specialized = plan_ptr->encodeObject(source, options);
    check(specialized.find("(-3, 4) + {") != std::string::npos && specialized != original,
          "selected embedded Text body not used");
    CEnvelope target;
    std::istringstream input(specialized + "!");
    plan_ptr->readObject(input, specialized.size(), target, options);
    check(target.m_point == source.m_point && target.m_tail == 17 && input.get() == '!',
          "ordinary direct round trip");
    check(target.m_point.dynamicProperty("Label").m_value.get<std::string>() == "Start",
          "embedded metadata dropped");
    check(specialized.find("\n        \"Label\"") != std::string::npos,
          "selected body did not inherit indentation");
    auto named = specialized;
    const auto name_pos = named.find("(-3, 4)");
    named.insert(name_pos, "\"lo6rs::CPoint<std::int32_t>\" ");
    std::istringstream named_in(named);
    plan_ptr->readObject(named_in, named.size(), target, options);
    check(target.m_point == source.m_point, "explicit direct embedded name");
    auto bad_name = specialized;
    bad_name.insert(name_pos, "WrongClass ");
    std::istringstream bad_name_in(bad_name);
    rejects([&] { plan_ptr->readObject(bad_name_in, bad_name.size(), target, options); });
    std::istringstream wrong(specialized + "!");
    rejects([&] { plan_ptr->readObject(wrong, specialized.size() + 1, target, options); });
    check(target.m_tail == 17 && target.m_point == source.m_point,
          "direct extent rejection changed target");
    const auto direct_point = plan_ptr->encodeObject(source.m_point, options);
    check(direct_point == point.encodeObject(source.m_point), "root body selection");
    Point restored{10, 11};
    std::istringstream root_bad(direct_point + "!");
    rejects([&] { plan_ptr->readObject(root_bad, direct_point.size() + 1, restored, options); });
    check(restored == Point(10, 11), "root extent failure committed");
    std::istringstream root_good(direct_point);
    plan_ptr->readObject(root_good, direct_point.size(), restored, options);
    check(restored == source.m_point && restored.dynamicProperties().size() == 1,
          "root reconstruction");
    rejects([&] { (void)point.encodeObject(source.m_point, options); });
    registry.replaceClassDocument(Mode::TEXT, Point::GetStaticClassInfo(),
                                  CDocumentConfiguration::wire());
    rejects(
        [&] { (void)plan_ptr->encodeObject(source, registry.textDocumentContext(Mode::TEXT)); });
    registry.removeClassMode(Mode::TEXT, Point::GetStaticClassInfo());
    registry.registerOrdinaryClassMode(Mode::TEXT, Point::GetStaticClassInfo());
    check(plan_ptr->encodeObject(source, options) == specialized, "policy snapshot changed");
    check(plan_ptr->encodeObject(source, registry.textDocumentContext(Mode::TEXT)) == original,
          "ordinary override ignored");
    auto binary_ptr = registry.lookup(Mode::BINARY);
    rejects([&] { (void)binary_ptr->encodeObject(source, options); });
    rejects([&] { (void)registry.lookup(Mode::WIRE)->encodeObject(source, options); });
    rejects([&] { (void)registry.textDocumentContext(Mode::WIRE); });
    auto custom = CStreamConfiguration::native(StreamGrammar::TEXT);
    custom.m_textSyntax->m_separator = ',';
    CPreparedSerializationPlan non_native(CDocumentConfiguration{custom});
    rejects([&] { (void)non_native.encodeObject(source, options); });
    auto permissive = options;
    permissive.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    rejects([&] { (void)plan_ptr->encodeObject(source, permissive); });
}
using Line = CLine<std::int32_t>;
struct CTreeHolder : CObject {
    Line m_line;
    std::shared_ptr<CObject> m_pChild, m_pAlias;
    std::vector<Point> m_points;
    LO6RS_DECLARE_CLASS(CTreeHolder, CObject);
};
LO6RS_BEGIN_CLASS(CTreeHolder, "Tree Holder")
LO6RS_PROPERTY(m_line, "Line", object_type<Line>());
LO6RS_PROPERTY(m_pChild, "Child", shared_object_type<CObject>());
LO6RS_PROPERTY(m_pAlias, "Alias", shared_object_type<CObject>());
LO6RS_PROPERTY(m_points, "Points", sequence_type<Point>(object_type<Point>()));
LO6RS_END_CLASS()
void tree() {
    CSerializationRegistry registry;
    using Mode = DefaultSerializationTypes;
    CReflectedRecordLayout point(Point::GetStaticClassInfo());
    auto coordinate = record_scalar<std::int32_t, CText>();
    point.textDelimitedFields('(', ')', ',')
        .value("m_x", coordinate)
        .value("m_y", coordinate)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    registry.registerClassLayout(Mode::TEXT, point);
    const auto plan_ptr = registry.lookup(Mode::TEXT);
    const auto options = registry.textDocumentContext(Mode::TEXT);
    CTreeHolder source;
    source.m_line = Line{{-3, 4}, {1, -2}};
    source.m_line.m_start.addDynamicProperty("Label", "string", std::string("Start"));
    source.m_line.addDynamicProperty("Label", "string", std::string("Line"));
    source.m_points = {Point{11, 22}, Point{33, 44}};
    source.m_pChild = memory::make_shared<Point>(55, 66);
    std::ostringstream out;
    plan_ptr->writeTree(out, source, options);
    const auto bytes = out.str();
    check(bytes.find("(-3, 4) + {") != std::string::npos, "tree did not select endpoint body");
    check(bytes.find("\"Line\" = [") != std::string::npos, "embedded class header not omitted");
    check(bytes.find("\"Child\" = \"Point (std::int32_t)\" (55, 66)") != std::string::npos,
          "factory class header missing");
    auto verify = [&](const CTreeHolder& target) {
        check(target.m_line == source.m_line && target.m_points == source.m_points,
              "tree geometry mismatch");
        check(target.m_line.m_start.dynamicProperty("Label").m_value.get<std::string>() ==
                      "Start" &&
                  target.m_line.dynamicProperty("Label").m_value.get<std::string>() == "Line",
              "tree metadata mismatch");
        auto child_ptr = dynamic_cast<const Point*>(target.m_pChild.get());
        check(child_ptr && *child_ptr == Point(55, 66), "tree factory mismatch");
    };
    std::istringstream in(bytes);
    auto restored_ptr = plan_ptr->readTree(in, options, CTreeHolder::GetStaticClassInfo());
    verify(dynamic_cast<const CTreeHolder&>(*restored_ptr));
    auto named = bytes;
    auto pos = named.find("(11, 22)");
    check(pos != std::string::npos, "missing vector point");
    named.insert(pos, "\"lo6rs::CPoint<std::int32_t>\" ");
    std::istringstream optional_name(named);
    verify(dynamic_cast<const CTreeHolder&>(*plan_ptr->readTree(optional_name, options)));
    auto mismatched = bytes;
    mismatched.insert(pos, "\"WrongClass\" ");
    std::istringstream bad(mismatched);
    rejects([&] { (void)plan_ptr->readTree(bad, options); });
    auto missing = bytes;
    auto name_pos = missing.find("\"Point (std::int32_t)\" (55, 66)");
    missing.erase(name_pos, std::string_view("\"Point (std::int32_t)\" ").size());
    std::istringstream missing_name(missing);
    rejects([&] { (void)plan_ptr->readTree(missing_name, options); });
    // Seven definitions: root, line, two endpoints, child and two vector elements.
    auto limited = options;
    limited.limits().m_maxCollection = 6;
    std::ostringstream untouched;
    untouched << "prefix";
    rejects([&] { plan_ptr->writeTree(untouched, source, limited); });
    check(untouched.str() == "prefix", "tree limit published partial document");
    std::istringstream limited_in(bytes);
    rejects([&] { (void)plan_ptr->readTree(limited_in, limited); });
    auto denied = options;
    denied.policy().m_allowGraphClass = [](const CClassInfo& cls) {
        return &cls != &Point::GetStaticClassInfo();
    };
    rejects([&] { plan_ptr->writeTree(untouched, source, denied); });
    std::istringstream denied_in(bytes);
    rejects([&] { (void)plan_ptr->readTree(denied_in, denied); });
    // Addressable aliases to a point inside a selected line are still tree errors.
    source.m_pChild = std::shared_ptr<CObject>(&source.m_line.m_start, [](CObject*) {});
    rejects([&] { plan_ptr->writeTree(untouched, source, options); });
    check(untouched.str() == "prefix", "tree alias published partial document");
    source.m_pChild.reset();
    const Line independent = source.m_line;
    const CObject* roots[] = {&independent, &source};
    std::ostringstream line_tree;
    plan_ptr->writeTree(line_tree, independent, options);
    auto boundary = options;
    boundary.limits().m_maxGraphBytes = line_tree.str().rfind(" + {");
    std::istringstream exhausted(line_tree.str());
    rejects([&] { (void)plan_ptr->readTree(exhausted, boundary); });
    const auto forest = plan_ptr->encodeTreeSection(roots, options);
    std::istringstream section(forest + "!");
    auto nodes = plan_ptr->readTreeSection(section, forest.size(), options);
    check(nodes.size() == 2 && section.get() == '!' &&
              dynamic_cast<const Line&>(*nodes[0]) == source.m_line,
          "selected forest boundaries");
    std::ostringstream null_out;
    plan_ptr->writeTree(null_out, source, options);
    std::istringstream null_in(null_out.str());
    auto null_ptr = plan_ptr->readTree(null_in, options);
    check(!dynamic_cast<const CTreeHolder&>(*null_ptr).m_pChild, "null edge changed");
}
class CNonseekableInput final : public std::streambuf {
public:
    explicit CNonseekableInput(std::string& bytes) {
        setg(bytes.data(), bytes.data(), bytes.data() + bytes.size());
    }
};
void graph() {
    CSerializationRegistry registry;
    using Mode = DefaultSerializationTypes;
    CReflectedRecordLayout point(Point::GetStaticClassInfo());
    auto coordinate = record_scalar<std::int32_t, CText>();
    point.textDelimitedFields('(', ')', ',')
        .value("m_x", coordinate)
        .value("m_y", coordinate)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    registry.registerClassLayout(Mode::TEXT, point);
    const auto plan_ptr = registry.lookup(Mode::TEXT);
    const auto options = registry.textDocumentContext(Mode::TEXT);
    CTreeHolder source;
    source.m_line = Line{{-3, 4}, {1, -2}};
    source.m_line.m_start.addDynamicProperty("Label", "string", std::string("Start"));
    source.m_line.addDynamicProperty("Label", "string", std::string("Line"));
    auto child_ptr = memory::make_shared<Point>(55, 66);
    child_ptr->addDynamicProperty("Label", "string", std::string("Child"));
    source.m_pChild = source.m_pAlias = child_ptr;
    source.m_points = {Point{11, 22}, Point{33, 44}};
    std::ostringstream out;
    plan_ptr->writeGraph(out, source, options);
    const auto bytes = out.str();
    check(bytes.find("(55, 66) + {") != std::string::npos, "graph selected definition absent");
    check(bytes.find("\"Line\" = [") != std::string::npos,
          "graph embedded class header not omitted");
    auto verify = [&](const CObjectGraph& restored) {
        const auto& target = dynamic_cast<const CTreeHolder&>(restored.root());
        check(restored.size() == 2 && target.m_pChild == target.m_pAlias,
              "graph shared identity lost");
        check(target.m_line == source.m_line && target.m_points == source.m_points,
              "graph geometry mismatch");
        check(target.m_line.m_start.dynamicProperty("Label").m_value.get<std::string>() ==
                      "Start" &&
                  target.m_line.dynamicProperty("Label").m_value.get<std::string>() == "Line",
              "graph embedded metadata mismatch");
        auto target_ptr = dynamic_cast<const Point*>(target.m_pChild.get());
        check(target_ptr && *target_ptr == *child_ptr &&
                  target_ptr->dynamicProperty("Label").m_value.get<std::string>() == "Child",
              "graph definition metadata mismatch");
    };
    std::istringstream in(bytes);
    auto reconstructed = plan_ptr->readGraph(in, options);
    verify(reconstructed);
    std::ostringstream replay;
    plan_ptr->writeGraph(replay, reconstructed, options);
    check(replay.str() == bytes, "graph replay changed selected representation");
    std::istringstream wrong_policy(bytes);
    rejects([&] { (void)plan_ptr->readGraph(wrong_policy); });
    auto named = bytes;
    const auto position = named.find("(11, 22)");
    check(position != std::string::npos, "graph collection point missing");
    named.insert(position, "\"lo6rs::CPoint<std::int32_t>\" ");
    std::istringstream named_in(named);
    verify(plan_ptr->readGraph(named_in, options));
    auto mismatched = bytes;
    mismatched.insert(position, "\"Wrong class\" ");
    std::istringstream bad(mismatched);
    rejects([&] { (void)plan_ptr->readGraph(bad, options); });
    std::ostringstream root;
    plan_ptr->writeGraph(root, source.m_line, options);
    const auto root_bytes = root.str();
    auto consecutive = root_bytes + bytes;
    CNonseekableInput transport(consecutive);
    std::istream roots(&transport);
    auto line_graph = plan_ptr->readGraph(roots, options);
    const auto& line = dynamic_cast<const Line&>(line_graph.root());
    check(line_graph.size() == 1 && line == source.m_line &&
              line.dynamicProperty("Label").m_value.get<std::string>() == "Line",
          "selected graph root lost extension");
    verify(plan_ptr->readGraph(roots, options));
    auto forward = bytes;
    const auto first_header =
        forward.find("\"Child\" = ") + std::string_view("\"Child\" = ").size();
    const auto first_end =
        forward.find("\n    };", first_header) + std::string_view("\n    }").size();
    const auto identity_end = forward.find(" (55, 66)", first_header);
    const auto definition = forward.substr(first_header, first_end - first_header);
    const auto reference = forward.substr(first_header, identity_end - first_header);
    forward.replace(first_header, first_end - first_header, reference);
    const auto alias_header =
        forward.find("\"Alias\" = ") + std::string_view("\"Alias\" = ").size();
    forward.replace(alias_header, reference.size(), definition);
    std::istringstream forward_in(forward);
    verify(plan_ptr->readGraph(forward_in, options));
    auto conflict = bytes;
    const auto alias_pos = conflict.find("\"Alias\" = \"Point (std::int32_t)\"");
    check(alias_pos != std::string::npos, "missing graph alias");
    conflict.replace(alias_pos + std::string_view("\"Alias\" = ").size(),
                     std::string_view("\"Point (std::int32_t)\"").size(), "\"Wrong class\"");
    std::istringstream conflicting(conflict);
    rejects([&] { (void)plan_ptr->readGraph(conflicting, options); });
    auto boundary = options;
    const auto marker = root_bytes.rfind(" + {");
    check(marker != std::string::npos, "root extension marker missing");
    boundary.limits().m_maxGraphBytes = marker;
    std::istringstream exhausted(root_bytes);
    rejects([&] { (void)plan_ptr->readGraph(exhausted, boundary); });
    auto malformed = root_bytes;
    malformed.erase(malformed.rfind('}'));
    std::istringstream truncated(malformed);
    rejects([&] { (void)plan_ptr->readGraph(truncated, options); });
    std::ostringstream untouched;
    untouched << "prefix";
    source.m_pChild = std::shared_ptr<CObject>(&source.m_line.m_start, [](CObject*) {});
    rejects([&] { plan_ptr->writeGraph(untouched, source, options); });
    check(untouched.str() == "prefix", "graph embedded alias published output");
}
struct CCollections : CObject {
    CFixedList<Point, 2> m_fixed{object_type<Point>(), {{Point{1, 2}, Point{3, 4}}}};
    CVariableList<Point> m_list{object_type<Point>(), {Point{5, 6}}};
    std::optional<Point> m_optional{Point{7, 8}};
    CMap<int, Point> m_map{integer_type<int>(), object_type<Point>()};
    CPolygon<std::int32_t> m_polygon;
    LO6RS_DECLARE_CLASS(CCollections, CObject);
};
LO6RS_BEGIN_CLASS(CCollections, "Collection Holder")
LO6RS_PROPERTY(m_fixed, "Fixed", (fixed_list_type<Point, 2>(object_type<Point>())));
LO6RS_PROPERTY(m_list, "List", variable_list_type(object_type<Point>()));
LO6RS_PROPERTY(m_optional, "Optional", optional_type(object_type<Point>()));
LO6RS_PROPERTY(m_map, "Map", map_value_type(integer_type<int>(), object_type<Point>()));
LO6RS_PROPERTY(m_polygon, "Polygon", object_type<CPolygon<std::int32_t>>());
LO6RS_END_CLASS()
void collections() {
    CSerializationRegistry registry;
    using Mode = DefaultSerializationTypes;
    const auto plan_ptr = registry.lookup(Mode::TEXT);
    const auto options = registry.textDocumentContext(Mode::TEXT);
    CCollections source;
    Point decorated{9, 10};
    decorated.addDynamicProperty("Label", "string", std::string("Decorated"));
    source.m_map.set(7, decorated);
    source.m_list.insertAt(1, decorated);
    source.m_polygon.m_vertices.insertAt(0, decorated);
    source.m_optional = decorated;
    source.m_fixed.assignItem(1, decorated);
    auto verify = [&](const CCollections& target) {
        for (auto ptr : {&target.m_fixed.at(1), &target.m_list.at(1), &*target.m_optional,
                         &target.m_map.at(7), &target.m_polygon.m_vertices.at(0)})
            check(*ptr == decorated &&
                      ptr->dynamicProperty("Label").m_value.get<std::string>() == "Decorated",
                  "collection selected body lost metadata");
    };
    auto direct_bytes = plan_ptr->encodeObject(source, options);
    CCollections decoded;
    std::istringstream direct_in(direct_bytes);
    plan_ptr->readObject(direct_in, direct_bytes.size(), decoded, options);
    verify(decoded);
    std::ostringstream tree_out;
    plan_ptr->writeTree(tree_out, source, options);
    std::istringstream tree_in(tree_out.str());
    verify(dynamic_cast<const CCollections&>(*plan_ptr->readTree(tree_in, options)));
    std::ostringstream graph_out;
    plan_ptr->writeGraph(graph_out, source, options);
    std::istringstream graph_in(graph_out.str());
    verify(dynamic_cast<const CCollections&>(plan_ptr->readGraph(graph_in, options).root()));
    Point unsupported;
    unsupported.addDynamicProperty("Target", "reference", std::shared_ptr<CObject>{});
    const auto standalone = registry.select(unsupported, Mode::TEXT)->encodeObject(unsupported);
    rejects([&] { (void)plan_ptr->encodeObject(unsupported, options); });
    Point restored{1, 2};
    std::istringstream unsupported_in(standalone);
    rejects([&] { plan_ptr->readObject(unsupported_in, standalone.size(), restored, options); });
    check(restored == Point(1, 2), "unsupported dynamic reference changed target");
    std::ostringstream untouched;
    untouched << "prefix";
    rejects([&] { plan_ptr->writeGraph(untouched, unsupported, options); });
    check(untouched.str() == "prefix", "unsupported dynamic reference published graph");
    // An ordinary body can still carry a dynamic reference through the normal
    // graph identity services. Only a detached structural suffix restricts it.
    auto shared_ptr = memory::make_shared<Point>(decorated);
    source.addDynamicProperty("Target", "reference", std::static_pointer_cast<CObject>(shared_ptr));
    std::ostringstream dynamic_out;
    plan_ptr->writeGraph(dynamic_out, source, options);
    std::istringstream dynamic_in(dynamic_out.str());
    auto dynamic_graph = plan_ptr->readGraph(dynamic_in, options);
    const auto* value_ptr = dynamic_graph.root()
                                .dynamicProperty("Target")
                                .m_value.get<std::shared_ptr<CObject>>()
                                .get();
    check(value_ptr && dynamic_graph.size() == 2 &&
              dynamic_cast<const Point&>(*value_ptr) == decorated,
          "ordinary dynamic reference did not use selected graph definition");
}
void prefix() {
    CReflectedRecordLayout layout(Point::GetStaticClassInfo());
    auto coordinate = record_scalar<std::int32_t, CText>();
    layout.textDelimitedFields('(', ')', ',')
        .value("m_x", coordinate)
        .value("m_y", coordinate)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    Point source{-3, 4}, target{7, 8};
    source.addDynamicProperty("Label", "string", std::string("Start"));
    auto body = layout.encodeObject(source);
    std::istringstream in(body + ";next");
    layout.readTextPrefix(in, target);
    check(target == source && target.dynamicProperty("Label").m_value.get<std::string>() == "Start",
          "prefix reconstruction");
    check(in.get() == ';', "prefix consumed enclosing separator");
    std::istringstream rejected(body + "!");
    target = Point{7, 8};
    rejects([&] {
        layout.readTextPrefix(rejected, target, {},
                              [] { throw CLegacyException("outer extent mismatch"); });
    });
    check(target == Point(7, 8) && target.dynamicProperties().empty(),
          "extent check committed partial record");
    CContext limited;
    limited.limits().m_maxGraphBytes = body.find(" + {");
    std::istringstream exhausted(body);
    rejects([&] { layout.readTextPrefix(exhausted, target, limited); });
    check(target == Point(7, 8), "budget exhaustion dropped dynamic suffix");
    std::istringstream truncated(body.substr(0, body.size() - 1));
    rejects([&] { layout.readTextPrefix(truncated, target); });
    check(target == Point(7, 8), "truncated prefix replaced target");
    CReflectedRecordLayout binary(Point::GetStaticClassInfo());
    binary.sequenceFields<CBinary>()
        .value("m_x", record_scalar<std::int32_t, CBinary>())
        .value("m_y", record_scalar<std::int32_t, CBinary>());
    std::istringstream wrong(body);
    rejects([&] { binary.readTextPrefix(wrong, target); });
    check(wrong.tellg() == 0, "non-Text prefix consumed input");
}
} // namespace
int main() {
    try {
        configure_dynamic_properties(
            {{"string", string_type()}, {"reference", shared_object_type<CObject>()}});
        prefix();
        direct();
        tree();
        graph();
        collections();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
