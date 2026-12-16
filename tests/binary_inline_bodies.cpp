#include <lo6rs/reflected_geometry.hpp>
#include <lo6rs/polygon.hpp>
#include <lo6rs/color.hpp>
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
    } catch (const CLegacyException&) {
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
    std::string m_label;
    LO6RS_DECLARE_CLASS(CEnvelope, CObject);
};
LO6RS_BEGIN_CLASS(CEnvelope, "Envelope")
LO6RS_PROPERTY(m_point, "Point", object_type<Point>());
LO6RS_PROPERTY(m_points, "Points", sequence_type<Point>(object_type<Point>()));
LO6RS_PROPERTY(m_optional, "Optional", optional_type(object_type<Point>()));
LO6RS_PROPERTY(m_line, "Line", object_type<CLine<std::int32_t>>());
LO6RS_PROPERTY(m_tail, "Tail", integer_type<int>());
LO6RS_PROPERTY(m_label, "Label", string_type());
LO6RS_END_CLASS()

struct CConditional : CObject {
    int m_value{};
    LO6RS_DECLARE_CLASS(CConditional, CObject);
    CSerializationRegistry::Plan
    selectSerialization(unsigned int mode, const CSerializationRegistry&,
                        CSerializationRegistry::Plan plan_ptr) const override {
        if (mode == Mode::BINARY && m_value != 0) {
            CReflectedRecordLayout layout(GetStaticClassInfo());
            layout.value("m_value", record_scalar<int, CBinary>());
            return std::make_shared<const CPreparedSerializationPlan>(layout);
        }
        return plan_ptr;
    }
};
LO6RS_BEGIN_CLASS(CConditional, "Conditional")
LO6RS_PROPERTY(m_value, "Value", integer_type<int>());
LO6RS_END_CLASS()
struct CConditionalEnvelope : CObject {
    std::vector<CConditional> m_values;
    LO6RS_DECLARE_CLASS(CConditionalEnvelope, CObject);
};
LO6RS_BEGIN_CLASS(CConditionalEnvelope, "Conditional Envelope")
LO6RS_PROPERTY(m_values, "Values", sequence_type<CConditional>(object_type<CConditional>()));
LO6RS_END_CLASS()
struct CCompoundEnvelope : CObject {
    CPolygon<int> m_polygon;
    CRectangle<int> m_rectangle;
    CColor m_color;
    LO6RS_DECLARE_CLASS(CCompoundEnvelope, CObject);
};
LO6RS_BEGIN_CLASS(CCompoundEnvelope, "Compound Envelope")
LO6RS_PROPERTY(m_polygon, "Polygon", object_type<CPolygon<int>>());
LO6RS_PROPERTY(m_rectangle, "Rectangle", object_type<CRectangle<int>>());
LO6RS_PROPERTY(m_color, "Color", object_type<CColor>());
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
    CReflectedRecordLayout swapped(Point::GetStaticClassInfo());
    swapped.sequenceFields<CBinary>()
        .value("m_y", record_scalar<std::int32_t, CBinary>())
        .value("m_x", record_scalar<std::int32_t, CBinary>());
    check(swapped.binaryDescription() != native, "record order not described");
    CReflectedRecordLayout unknown(Point::GetStaticClassInfo());
    unknown.value("m_x", record_integer<std::int32_t>(little_endian_integer()))
        .value("m_y", record_scalar<std::int32_t, CBinary>());
    check(!unknown.binaryDescription(), "unknown codec advertised as described");
    check(registry.selectInlineLayout(CLine<std::int32_t>{}, Mode::BINARY)
              ->binaryDescription()
              .has_value(),
          "nested record evidence missing");
    check(registry.selectInlineLayout(CPolygon<std::int32_t>{}, Mode::BINARY)
              ->binaryDescription()
              .has_value(),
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
    const auto body =
        registry.selectInlineLayout(source.m_point, mode)->encodeObject(source.m_point);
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
    limited.limits().m_maxBlobBytes = body.size() - 1;
    rejects([&] { (void)plan_ptr->encodeObject(source, limited); });
    rejects([&] { (void)read(bytes, bytes.size(), limited); });
    unchanged();
    limited = options;
    limited.limits().m_maxDepth = 1;
    rejects([&] { (void)plan_ptr->encodeObject(source, limited); });
    rejects([&] { (void)read(bytes, bytes.size(), limited); });
    unchanged();
    registry.registerOrdinaryClassMode(mode, Point::GetStaticClassInfo());
    registry.registerOrdinaryClassMode(mode, CLine<std::int32_t>::GetStaticClassInfo());
    check(plan_ptr->encodeObject(source, options) == bytes, "registry snapshot changed");
    check(plan_ptr->encodeObject(source, registry.binaryInlineContext(mode)) == original,
          "ordinary application override ignored");
    registry.removeClassMode(mode, Point::GetStaticClassInfo());
    registry.registerClassDocument(mode, Point::GetStaticClassInfo(),
                                   CDocumentConfiguration::text());
    rejects([&] { (void)plan_ptr->encodeObject(source, registry.binaryInlineContext(mode)); });
    registry.removeClassMode(mode, Point::GetStaticClassInfo());
    CReflectedRecordLayout text(Point::GetStaticClassInfo());
    text.sequenceFields<CText>()
        .value("m_x", record_scalar<std::int32_t, CText>())
        .value("m_y", record_scalar<std::int32_t, CText>());
    registry.registerClassLayout(mode, text);
    rejects([&] { (void)plan_ptr->encodeObject(source, registry.binaryInlineContext(mode)); });
    check(plan_ptr->encodeObject(source) == original, "historical default changed");
    // A configured Wire sibling retains the configured fixed integer codec,
    // while the selected point body retains its explicitly chosen Wire codec.
    if (custom_bool) {
        std::ostringstream tail;
        CBinary::scalarWrite(tail, source.m_tail);
        CWire::stringWrite(tail, source.m_label);
        CWire::sequenceBeginWrite(tail, 0); // root dynamic-property count
        check(bytes.ends_with(tail.str()), "configured sibling codec was lost");
    }
    source.m_point.addDynamicProperty("Label", "string", std::string("metadata"));
    rejects([&] { (void)plan_ptr->encodeObject(source, options); });
    source.m_point = Point{-3, 4};
    auto recovery = options;
    recovery.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    rejects([&] { (void)plan_ptr->encodeObject(source, recovery); });
    CSerializationRegistry ordinary;
    rejects([&] { (void)ordinary.lookup(Mode::TEXT)->encodeObject(source, options); });
    rejects([&] { (void)ordinary.lookup(Mode::BINARY)->encodeObject(source, options); });
}
void dictionary() {
    CSerializationRegistry registry;
    const auto plan_ptr = registry.lookup(Mode::BINARY);
    const auto options = registry.binaryInlineContext(Mode::BINARY);
    CEnvelope source;
    source.m_point = {1, -2};
    source.m_points = {{3, 4}, {5, 6}};
    source.m_optional = Point{7, 8};
    source.m_line = CLine<std::int32_t>{{9, 10}, {11, 12}};
    source.m_tail = 123;
    source.m_label = "shared dictionary string";
    source.addDynamicProperty("Extra Label", "string", source.m_label);
    const auto original = plan_ptr->encodeObject(source);
    const auto bytes = plan_ptr->encodeObject(source, options);
    check(bytes != original, "dictionary selection did not change bytes");
    CEnvelope target;
    auto read = [&](const std::string& input, const CContext& c) {
        std::istringstream in(input);
        plan_ptr->readObject(in, input.size(), target, c);
    };
    read(bytes, options);
    auto unchanged = [&] {
        check(target.m_point == source.m_point && target.m_points == source.m_points &&
                  target.m_optional == source.m_optional &&
                  target.m_line.m_start == source.m_line.m_start &&
                  target.m_line.m_end == source.m_line.m_end && target.m_tail == source.m_tail &&
                  target.m_label == source.m_label && target.dynamicProperties().size() == 1,
              "dictionary round trip or rollback failed");
    };
    unchanged();
    std::istringstream inspection(bytes);
    const auto info = default_binary_format().inspect(inspection);
    const auto found = std::find_if(info.m_classes.begin(), info.m_classes.end(),
                                    [](const auto& cls) { return cls.m_name == "CEnvelope"; });
    check(found != info.m_classes.end(), "root class evidence missing");
    const auto& point = found->m_properties.at(0).m_type;
    check(point.m_tag == "bounded-record" && point.m_settings.at(1) == "uint32-le-byte-count" &&
              point.m_children.at(0) ==
                  *registry.selectInlineLayout(source.m_point, Mode::BINARY)->binaryDescription(),
          "dictionary does not describe actual selected body");
    check(found->m_properties.at(1).m_type.m_children.at(0) == point &&
              found->m_properties.at(2).m_type.m_children.at(0) == point,
          "collection/optional schema lacks selected body");
    check(std::count(info.m_strings.begin(), info.m_strings.end(), source.m_label) == 1,
          "surrounding string dictionary not used");
    rejects([&] { read(bytes, {}); });
    unchanged();
    rejects([&] { read(original, options); });
    unchanged();
    // Keep the complete outer envelope valid but corrupt the fourth field's
    // embedded record extent. Earlier fields contain different valid values.
    CEnvelope replacement = source;
    replacement.m_point = {-41, 42};
    const auto replacement_bytes = plan_ptr->encodeObject(replacement, options);
    std::istringstream replacement_info_input(replacement_bytes);
    const auto replacement_info = default_binary_format().inspect(replacement_info_input);
    std::istringstream fields(replacement_bytes.substr(replacement_info.m_sectionOffsets[2]));
    (void)varuint_index()->read(fields); // root class index
    for (int i = 0; i < 3; ++i) {
        const auto n = varuint_index()->read(fields);
        fields.ignore(static_cast<std::streamsize>(n));
    }
    (void)varuint_index()->read(fields); // fourth field's enclosing byte extent
    const auto offset = static_cast<std::size_t>(replacement_info.m_sectionOffsets[2]) +
                        static_cast<std::size_t>(fields.tellg());
    const auto extent = CBinary::sequenceBeginRead(fields);
    for (auto n : {extent - 1, extent + 1}) {
        std::ostringstream prefix;
        CBinary::sequenceBeginWrite(prefix, n);
        auto bad = replacement_bytes;
        bad.replace(offset, 4, prefix.str());
        rejects([&] { read(bad, options); });
        unchanged();
    }
    auto limited = options;
    limited.limits().m_maxBlobBytes = 1;
    rejects([&] { read(bytes, limited); });
    unchanged();
    rejects([&] { (void)plan_ptr->encodeObject(source, limited); });
    source.m_point.addDynamicProperty("Label", "string", std::string("unrepresented"));
    rejects([&] { (void)plan_ptr->encodeObject(source, options); });
    source.m_point = Point{1, -2};
    auto recovery = options;
    recovery.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    rejects([&] { (void)plan_ptr->encodeObject(source, recovery); });
    CSerializationRegistry packed;
    packed.replaceMode(Mode::BINARY, CDocumentConfiguration::packed());
    rejects([&] { (void)packed.lookup(Mode::BINARY)->encodeObject(source, options); });
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        rejects([&] { read(bytes.substr(0, n), options); });
        unchanged();
    }
    // Exact schema reconciliation must reject same-class, different physical order.
    CReflectedRecordLayout swapped(Point::GetStaticClassInfo());
    swapped.sequenceFields<CBinary>()
        .value("m_y", record_scalar<std::int32_t, CBinary>())
        .value("m_x", record_scalar<std::int32_t, CBinary>());
    registry.registerClassLayout(Mode::BINARY, swapped);
    rejects([&] { read(bytes, registry.binaryInlineContext(Mode::BINARY)); });
    unchanged();
    check(plan_ptr->encodeObject(source, options) == bytes, "dictionary snapshot changed");
    read(plan_ptr->encodeObject(source, registry.binaryInlineContext(Mode::BINARY)),
         registry.binaryInlineContext(Mode::BINARY));
    unchanged();
    check(plan_ptr->encodeObject(source) == original, "dictionary default changed");
}
void dictionary_compounds_and_policy() {
    CSerializationRegistry registry;
    const auto plan_ptr = registry.lookup(Mode::BINARY);
    const auto options = registry.binaryInlineContext(Mode::BINARY);
    CCompoundEnvelope source;
    source.m_polygon = CPolygon<int>{{{1, 2}, {3, 4}, {-5, 6}}};
    source.m_rectangle = CRectangle<int>{{1, 2}, {7, 9}};
    source.m_color = CColor{11, 22, 33, 44};
    const auto bytes = plan_ptr->encodeObject(source, options);
    CCompoundEnvelope target;
    std::istringstream input(bytes);
    plan_ptr->readObject(input, bytes.size(), target, options);
    check(target.m_polygon == source.m_polygon &&
              target.m_rectangle.m_first == source.m_rectangle.m_first &&
              target.m_rectangle.m_second == source.m_rectangle.m_second &&
              target.m_color == source.m_color,
          "compound dictionary selection failed");
    CConditionalEnvelope conditional;
    auto original = plan_ptr->encodeObject(conditional, options);
    // No actual elements are present: the schema must still describe the
    // declared element type and reject an incompatible selection on read.
    CReflectedRecordLayout qualified(CConditional::GetStaticClassInfo());
    qualified.value("m_value", record_scalar<int, CBinary>());
    registry.registerClassLayout(Mode::BINARY, qualified);
    const auto selected = registry.binaryInlineContext(Mode::BINARY);
    const auto empty = plan_ptr->encodeObject(conditional, selected);
    check(empty != original, "empty collection lost selected element schema");
    std::istringstream old_input(original);
    rejects([&] { plan_ptr->readObject(old_input, original.size(), conditional, selected); });
    std::istringstream empty_input(empty);
    plan_ptr->readObject(empty_input, empty.size(), conditional, selected);
    conditional.m_values.emplace_back().m_value = 7;
    rejects([&] { (void)plan_ptr->encodeObject(conditional, options); });
    const auto qualified_bytes = plan_ptr->encodeObject(conditional, selected);
    std::istringstream qualified_input(qualified_bytes);
    CConditionalEnvelope result;
    plan_ptr->readObject(qualified_input, qualified_bytes.size(), result, selected);
    check(result.m_values.size() == 1 && result.m_values[0].m_value == 7,
          "exact class override did not suppress value-dependent policy");
    CReflectedRecordLayout undescribed(CConditional::GetStaticClassInfo());
    undescribed.value("m_value", record_integer<int>(little_endian_integer()));
    registry.replaceClassLayout(Mode::BINARY, undescribed);
    conditional.m_values.clear();
    rejects([&] {
        (void)plan_ptr->encodeObject(conditional, registry.binaryInlineContext(Mode::BINARY));
    });
}
struct CTraversalEnvelope : CObject {
    std::shared_ptr<CObject> m_pBefore;
    CLine<std::int32_t> m_line;
    std::vector<Point> m_points;
    std::shared_ptr<CObject> m_pAfter;
    std::string m_label;
    LO6RS_DECLARE_CLASS(CTraversalEnvelope, CObject);
};
LO6RS_BEGIN_CLASS(CTraversalEnvelope, "Traversal Envelope")
LO6RS_PROPERTY(m_pBefore, "Before", shared_object_type<CObject>());
LO6RS_PROPERTY(m_line, "Line", object_type<CLine<std::int32_t>>());
LO6RS_PROPERTY(m_points, "Points", sequence_type<Point>(object_type<Point>()));
LO6RS_PROPERTY(m_pAfter, "After", shared_object_type<CObject>());
LO6RS_PROPERTY(m_label, "Label", string_type());
LO6RS_END_CLASS()

void traversal(unsigned int mode, bool packed_bool) {
    CSerializationRegistry registry;
    if (packed_bool)
        registry.replaceMode(mode, CDocumentConfiguration::packed());
    const auto plan_ptr = registry.lookup(mode);
    const auto options = registry.binaryInlineContext(mode);
    CTraversalEnvelope source;
    source.m_line = {{-3, 4}, {7, 8}};
    source.m_points = {{11, 22}, {33, 44}};
    source.m_label = "shared dictionary label";
    source.m_pBefore = memory::make_shared<Point>(55, 66);
    auto verify = [&](const CTraversalEnvelope& target) {
        check(target.m_line == source.m_line && target.m_points == source.m_points &&
                  target.m_label == source.m_label,
              "traversal embedded round trip failed");
        check(target.m_pBefore && dynamic_cast<const Point&>(*target.m_pBefore) == Point(55, 66),
              "traversal factory child failed");
    };
    std::ostringstream ordinary, selected;
    plan_ptr->writeTree(ordinary, source);
    plan_ptr->writeTree(selected, source, options);
    const auto tree = selected.str();
    check(tree != ordinary.str(), "tree did not select embedded record");
    std::istringstream tree_in(tree + "!");
    auto result_ptr =
        plan_ptr->readTree(tree_in, options, CTraversalEnvelope::GetStaticClassInfo());
    verify(dynamic_cast<const CTraversalEnvelope&>(*result_ptr));
    check(tree_in.get() == '!', "tree consumed following byte");
    const Point independent{99, 100};
    const CObject* roots[] = {&source, &independent};
    const auto forest = plan_ptr->encodeTreeSection(roots, options);
    std::istringstream forest_in(forest + "!");
    const auto restored = plan_ptr->readTreeSection(forest_in, forest.size(), options);
    check(restored.size() == 2 && forest_in.get() == '!', "forest extent mismatch");
    verify(dynamic_cast<const CTraversalEnvelope&>(*restored.at(0)));
    check(dynamic_cast<const Point&>(*restored.at(1)) == independent, "forest root mismatch");
    // Caller-injected observers cannot impersonate the operation's traversal.
    auto external = options;
    lo6rs::serialization::detail::context_execution(external).m_observeStructuralEmbedded =
        [](const CObject&, const CContext&) {};
    rejects([&] { (void)registry.binaryInlineContext(mode, external); });
    rejects([&] { (void)plan_ptr->encodeObject(source, external); });
    std::istringstream external_tree(tree);
    rejects([&] { (void)plan_ptr->readTree(external_tree, external); });
    check(external_tree.tellg() == 0, "external traversal consumed input");
    auto denied = options;
    denied.policy().m_allowGraphClass = [](const CClassInfo& cls) {
        return &cls != &CLine<std::int32_t>::GetStaticClassInfo();
    };
    std::ostringstream untouched;
    untouched << "prefix";
    rejects([&] { plan_ptr->writeTree(untouched, source, denied); });
    std::istringstream denied_tree(tree);
    rejects([&] { (void)plan_ptr->readTree(denied_tree, denied); });
    auto limited = options;
    limited.limits().m_maxCollection = 6; // Seven definitions including nested endpoints.
    rejects([&] { plan_ptr->writeTree(untouched, source, limited); });
    std::istringstream limited_tree(tree);
    rejects([&] { (void)plan_ptr->readTree(limited_tree, limited); });
    // All truncated prefixes of a tree must reject; no partial tree is returned.
    for (std::size_t n = 0; n < tree.size(); ++n) {
        std::istringstream truncated(tree.substr(0, n));
        rejects([&] { (void)plan_ptr->readTree(truncated, options); });
    }
    auto metadata = source.m_line;
    source.m_line.m_start.addDynamicProperty("Label", "string", std::string("not representable"));
    rejects([&] { plan_ptr->writeTree(untouched, source, options); });
    rejects([&] { plan_ptr->writeGraph(untouched, source, options); });
    source.m_line = metadata;
    source.m_pAfter = source.m_pBefore;
    rejects([&] { plan_ptr->writeTree(untouched, source, options); });
    std::ostringstream graph_out;
    plan_ptr->writeGraph(graph_out, source, options);
    const auto graph = graph_out.str();
    std::istringstream graph_in(graph + "!");
    auto population = plan_ptr->readGraph(graph_in, options);
    const auto& root = dynamic_cast<const CTraversalEnvelope&>(population.root());
    verify(root);
    check(population.size() == 2 && root.m_pBefore == root.m_pAfter && graph_in.get() == '!',
          "graph identity or extent mismatch");
    std::ostringstream replay;
    plan_ptr->writeGraph(replay, population, options);
    check(replay.str() == graph, "graph selected replay changed");
    rejects([&] { plan_ptr->writeGraph(untouched, source, denied); });
    std::istringstream denied_graph(graph);
    rejects([&] { (void)plan_ptr->readGraph(denied_graph, denied); });
    for (std::size_t n = 0; n < graph.size(); ++n) {
        std::istringstream truncated(graph.substr(0, n));
        rejects([&] { (void)plan_ptr->readGraph(truncated, options); });
    }
    auto alias_ptr = std::shared_ptr<CObject>(&source.m_line.m_start, [](CObject*) {});
    source.m_pBefore = alias_ptr;
    source.m_pAfter.reset();
    rejects([&] { plan_ptr->writeGraph(untouched, source, options); });
    rejects([&] { plan_ptr->writeTree(untouched, source, options); });
    source.m_pBefore.reset();
    source.m_pAfter = alias_ptr;
    rejects([&] { plan_ptr->writeGraph(untouched, source, options); });
    rejects([&] { plan_ptr->writeTree(untouched, source, options); });
    check(untouched.str() == "prefix", "failed traversal published partial output");
}
struct CTraversalCycle : CObject {
    static inline int sm_living = 0;
    std::shared_ptr<CTraversalCycle> m_pNext;
    std::shared_ptr<CTraversalCycle> m_pExtra;
    Point m_point;
    CTraversalCycle() {
        ++sm_living;
    }
    ~CTraversalCycle() override {
        --sm_living;
    }
    LO6RS_DECLARE_CLASS(CTraversalCycle, CObject);
};
LO6RS_BEGIN_CLASS(CTraversalCycle, "Traversal Cycle")
LO6RS_PROPERTY(m_pNext, "Next", shared_object_type<CTraversalCycle>());
LO6RS_PROPERTY(m_pExtra, "Extra", shared_object_type<CTraversalCycle>());
LO6RS_PROPERTY(m_point, "Point", object_type<Point>());
LO6RS_END_CLASS()

template <class F> void traversal_rollback(unsigned int mode, bool packed_bool) {
    CSerializationRegistry registry;
    if (packed_bool)
        registry.replaceMode(mode, CDocumentConfiguration::packed());
    const auto plan_ptr = registry.lookup(mode);
    const auto options = registry.binaryInlineContext(mode);
    const Point marker{123456789, -987654321};
    std::string bytes;
    {
        auto first_ptr = memory::make_shared<CTraversalCycle>();
        auto second_ptr = memory::make_shared<CTraversalCycle>();
        auto third_ptr = memory::make_shared<CTraversalCycle>();
        first_ptr->m_pNext = second_ptr;
        first_ptr->m_pExtra = third_ptr;
        second_ptr->m_pNext = first_ptr;
        third_ptr->m_point = marker;
        std::ostringstream out;
        plan_ptr->writeGraph(out, *first_ptr, options);
        bytes = out.str();
        second_ptr->m_pNext.reset();
    }
    check(CTraversalCycle::sm_living == 0, "source cycle leaked");
    {
        std::istringstream input(bytes);
        auto graph = plan_ptr->readGraph(input, options);
        auto& root = dynamic_cast<CTraversalCycle&>(graph.root());
        check(graph.size() == 3 && root.m_pNext->m_pNext.get() == &root &&
                  root.m_pExtra->m_point == marker,
              "selected cycle reconstruction failed");
        const auto owner_ptr = graph.sharedRoot();
        check(!owner_ptr.owner_before(root.m_pNext->m_pNext) &&
                  !root.m_pNext->m_pNext.owner_before(owner_ptr),
              "cycle owner changed");
        root.m_pNext->m_pNext.reset();
    }
    check(CTraversalCycle::sm_living == 0, "successful cycle leaked");
    // Corrupt the final node's selected extent, after the earlier bodies
    // have established an owning cycle in the graph reconstruction session.
    const auto body = registry.selectInlineLayout(marker, mode)->encodeObject(marker);
    std::ostringstream prefix, longer;
    F::sequenceBeginWrite(prefix, body.size());
    F::sequenceBeginWrite(longer, body.size() + 1);
    const auto position = bytes.rfind(prefix.str() + body);
    check(position != std::string::npos, "missing selected final body");
    bytes.replace(position, prefix.str().size(), longer.str());
    std::istringstream malformed(bytes);
    rejects([&] { (void)plan_ptr->readGraph(malformed, options); });
    check(CTraversalCycle::sm_living == 0, "failed selected cycle reconstruction leaked");
}
} // namespace
int main() {
    try {
        configure_dynamic_properties({{"string", string_type()}});
        CSerializationRegistry registry;
        rejects([&] { (void)registry.binaryInlineContext(Mode::TEXT); });
        record_descriptions();
        dictionary();
        dictionary_compounds_and_policy();
        direct<CBinary>(Mode::BINARY);
        direct<CWire>(Mode::WIRE);
        direct<CWire>(Mode::WIRE, true);
        traversal(Mode::BINARY, true);
        traversal(Mode::BINARY, false);
        traversal(Mode::WIRE, false);
        traversal_rollback<CBinary>(Mode::BINARY, true);
        traversal_rollback<CBinary>(Mode::BINARY, false);
        traversal_rollback<CWire>(Mode::WIRE, false);
        std::cout << "bounded binary inline bodies passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
