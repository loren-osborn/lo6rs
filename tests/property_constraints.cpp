#include <lo6rs/lo6rs.hpp>
#include <lo6rs_example/legacy_geometry.hpp>
#include <lo6rs/editor.hpp>
#include <lo6rs/scripting.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
using Point = CPoint<std::int32_t>;

namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected property constraint rejection");
}
void require_point(const Point& point, std::int32_t maximum) {
    if (point.m_x < 0 || point.m_x > maximum || point.m_y < 0 || point.m_y > maximum)
        throw std::invalid_argument("coordinate outside property bounds");
}
void require_limit(const int& value) {
    if (value < 0 || value > 10)
        throw std::invalid_argument("limit outside property bounds");
}
} // namespace

struct CConstrainedGeometry : CObject {
    int m_limit = 2;
    Point m_cell{1, 2}, m_edge{3, 4};
    std::vector<int> m_numbers{1, 2};
    LO6RS_DECLARE_CLASS(CConstrainedGeometry, CObject);
};
LO6RS_BEGIN_CLASS(CConstrainedGeometry, "Constrained geometry")
LO6RS_PROPERTY(m_limit, "Limit", value_type<int>());
LO6RS_PROPERTY(m_cell, "Cell", object_type<Point>());
LO6RS_PROPERTY(m_edge, "Edge", object_type<Point>());
LO6RS_PROPERTY(m_numbers, "Numbers", sequence_type<int>(integer_type<int>()));
LO6RS_PROPERTY_CONSTRAINT(m_limit, require_limit);
LO6RS_PROPERTY_CONSTRAINT(m_cell, [](const Point& point) { require_point(point, 63); });
LO6RS_PROPERTY_CONSTRAINT(m_edge, [](const Point& point) { require_point(point, 64); });
LO6RS_PROPERTY_CONSTRAINT(m_numbers, [](const std::vector<int>& values) {
    for (int value : values)
        require_limit(value);
});
LO6RS_PROFILE("legacy", "Historical coordinates",
              {{"m_limit", "Limit"},
               legacy_geometry_field("Cell", &Lo6rsSelf::m_cell,
                                     point_type(integer_type<std::int32_t>(0, 100))),
               legacy_geometry_field("Edge", &Lo6rsSelf::m_edge,
                                     point_type(integer_type<std::int32_t>(0, 100))),
               {"m_numbers", "Numbers"}});
LO6RS_END_CLASS()

// Deliberately unconstrained source with identical physical fields. It can
// manufacture invalid documents independently of the reader under test.
struct CUncheckedGeometry : CObject {
    int m_limit = 2;
    Point m_cell{1, 2}, m_edge{3, 4};
    std::vector<int> m_numbers{1, 2};
    LO6RS_DECLARE_CLASS(CUncheckedGeometry, CObject);
};
LO6RS_BEGIN_CLASS(CUncheckedGeometry, "Unchecked geometry")
LO6RS_PROPERTY(m_limit, "Limit", value_type<int>());
LO6RS_PROPERTY(m_cell, "Cell", object_type<Point>());
LO6RS_PROPERTY(m_edge, "Edge", object_type<Point>());
LO6RS_PROPERTY(m_numbers, "Numbers", sequence_type<int>(integer_type<int>()));
LO6RS_PROFILE("legacy", "Historical coordinates",
              {{"m_limit", "Limit"},
               legacy_geometry_field("Cell", &Lo6rsSelf::m_cell,
                                     point_type(integer_type<std::int32_t>(0, 100))),
               legacy_geometry_field("Edge", &Lo6rsSelf::m_edge,
                                     point_type(integer_type<std::int32_t>(0, 100))),
               {"m_numbers", "Numbers"}});
LO6RS_END_CLASS()

// Ordinary native reflection with an independently selected historical field codec.
struct CBoundGeometry : CObject {
    int m_marker = 2;
    Point m_point{1, 2};
    LO6RS_DECLARE_CLASS(CBoundGeometry, CObject);
};
LO6RS_BEGIN_CLASS(CBoundGeometry, "Bound geometry")
LO6RS_PROPERTY(m_marker, "Marker", integer_type<int>(0, 10));
LO6RS_PROPERTY_FIELD_TYPE(m_marker, integer_type<int>());
LO6RS_PROPERTY(m_point, "Point", object_type<Point>());
LO6RS_PROPERTY_CONSTRAINT(m_point, [](const Point& point) { require_point(point, 63); });
LO6RS_PROPERTY_FIELD_TYPE(m_point, legacy_point_type(integer_type<std::int32_t>(0, 100)));
LO6RS_PROPERTY_INTERACTION_TYPE(m_point, legacy_point_type(integer_type<std::int32_t>(0, 63)));
LO6RS_PROFILE("renamed", "Renamed field", {{"m_marker", "Old marker"}, {"m_point", "Old point"}});
LO6RS_END_CLASS()

struct COldBoundGeometry : CObject {
    int m_marker = 2;
    Point m_point{1, 2};
    LO6RS_DECLARE_CLASS(COldBoundGeometry, CObject);
};
LO6RS_BEGIN_CLASS(COldBoundGeometry, "Old bound geometry")
LO6RS_PROPERTY(m_marker, "Marker", integer_type<int>());
LO6RS_PROPERTY(m_point, "Point", legacy_point_type(integer_type<std::int32_t>(0, 100)));
LO6RS_PROFILE("renamed", "Renamed field", {{"m_marker", "Old marker"}, {"m_point", "Old point"}});
LO6RS_END_CLASS()

struct CConstrainedRecord : CObject {
    int m_marker = 1, m_limit = 2;
    LO6RS_DECLARE_CLASS(CConstrainedRecord, CObject);
};
LO6RS_BEGIN_CLASS(CConstrainedRecord, "Constrained record")
LO6RS_PROPERTY(m_marker, "Marker", integer_type<int>());
LO6RS_PROPERTY(m_limit, "Limit", integer_type<int>());
LO6RS_PROPERTY_CONSTRAINT(m_limit, require_limit);
LO6RS_END_CLASS()

struct CUncheckedRecord : CObject {
    int m_marker = 1, m_limit = 2;
    LO6RS_DECLARE_CLASS(CUncheckedRecord, CObject);
};
LO6RS_BEGIN_CLASS(CUncheckedRecord, "Unchecked record")
LO6RS_PROPERTY(m_marker, "Marker", integer_type<int>());
LO6RS_PROPERTY(m_limit, "Limit", integer_type<int>());
LO6RS_END_CLASS()

struct CResultPropertyRecord : CObject {
    int m_marker = 1, m_limit = 2, m_managed = 3;
    unsigned m_assignments = 0;
    bool m_bRejectRestore = false;
    LO6RS_DECLARE_CLASS(CResultPropertyRecord, CObject);
};
LO6RS_BEGIN_CLASS(CResultPropertyRecord, "Result property record")
LO6RS_PROPERTY(m_marker, "Marker", integer_type<int>(0, 10));
LO6RS_PROPERTY(m_limit, "Limit", integer_type<int>(0, 20));
LO6RS_PROPERTY_CONSTRAINT(m_limit,
                          [](const int& value,
                             CCallStackDebugContext& ctx) -> CType::OperationResult {
                              if (value > 10)
                                  LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                                         "result property constraint"));
                              return std::monostate{};
                          });
builder_ptr->addManagedProperty(
    CName{"m_managed", "Managed"}, &Lo6rsSelf::m_managed, integer_type<int>(0, 20),
    [](Lo6rsSelf& owner, const int& value, CCallStackDebugContext& ctx) -> CType::OperationResult {
        if (value == 13)
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "result setter rejected"));
        if (owner.m_bRejectRestore && value == 3)
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                   "result setter restoration rejected"));
        owner.m_managed = value;
        ++owner.m_assignments;
        return std::monostate{};
    });
LO6RS_END_CLASS()

namespace {
void result_property_contract() {
    CResultPropertyRecord value;
    const auto& marker = value.GetClassInfo().property("m_marker");
    const auto& limit = value.GetClassInfo().property("m_limit");
    const auto& managed = value.GetClassInfo().property("m_managed");
    CCallStackDebugContext ctx;
    check(marker.supportsResultOperations() && limit.supportsResultOperations() &&
              managed.supportsResultOperations(),
          "native result contract not selected");
    check(limit.hasConstraint() && managed.hasManagedSetter(), "result callback metadata lost");
    const auto rejected = limit.assignImpl(value, memory::any(11), ctx);
    check(rejected.encounteredError() &&
              rejected.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION &&
              rejected.context() && rejected.context()->m_fieldName == "m_limit",
          "constraint diagnostic lost");
    check(value.m_limit == 2, "result constraint mutated property");
    check(limit.assignImpl(value, memory::any(7), ctx).hasValue() && value.m_limit == 7,
          "valid result constraint rejected");
    check(limit.assignImpl(value, memory::any(7.0), ctx).encounteredError() && value.m_limit == 7,
          "boxed type mismatch mutated property");
    check(limit.restoreImpl(value, memory::any(11), ctx).hasValue() && value.m_limit == 11,
          "restore must preserve invalid old value");
    check(limit.validateImpl(value, ctx).encounteredError(), "invalid native storage accepted");
    const auto snapshot = limit.copyImpl(value, ctx);
    check(snapshot.hasValue() && memory::any_cast<int>(snapshot.value()) == 11,
          "snapshot validated old value");
    check(managed.assignImpl(value, memory::any(13), ctx).encounteredError() &&
              value.m_managed == 3 && value.m_assignments == 0,
          "managed setter failure published value");
    check(managed.assignImpl(value, memory::any(21), ctx).encounteredError() &&
              value.m_assignments == 0,
          "semantic descriptor was bypassed");
    check(managed.assignImpl(value, memory::any(4), ctx).hasValue() && value.m_managed == 4 &&
              value.m_assignments == 1,
          "managed result setter was bypassed");
    check(managed.restoreImpl(value, memory::any(3), ctx).hasValue() && value.m_managed == 3 &&
              value.m_assignments == 2,
          "managed restoration bypassed setter");
    check(managed.restoreImpl(value, memory::any(13), ctx).encounteredError(),
          "restore failure hidden");
    CUncheckedRecord wrong_owner;
    check(marker.assignImpl(wrong_owner, memory::any(5), ctx).encounteredError() &&
              wrong_owner.m_marker == 1,
          "wrong native owner mutated");
    check(!CConstrainedRecord::GetStaticClassInfo().property("m_limit").supportsResultOperations(),
          "legacy callback incorrectly opted in");
    limit.set(value, 8);
    rejects([&] { limit.set(value, 11); });
    check(value.m_limit == 8, "legacy direct setter bypassed result constraint");
    for (const auto* format_ptr : formats()) {
        CContext c;
        CResultPropertyRecord source;
        source.m_marker = 9;
        source.m_limit = 10;
        source.m_managed = 7;
        std::stringstream good;
        write_object(good, source, *format_ptr, c);
        read_object(good, value, *format_ptr, c);
        check(value.m_marker == 9 && value.m_limit == 10 && value.m_managed == 7,
              "result property object read failed");
        // Valid physical/semantic bytes can still be rejected by a managed setter.
        source.m_marker = 5;
        source.m_limit = 6;
        source.m_managed = 13;
        std::stringstream bad;
        write_object(bad, source, *format_ptr, c);
        rejects([&] { read_object(bad, value, *format_ptr, c); });
        check(value.m_marker == 9 && value.m_limit == 10 && value.m_managed == 7,
              "result setter rejection did not roll back earlier native fields");
        // The existing reader now has a result-bearing transaction path;
        // the original managed-setter failure survives rollback unchanged.
        std::stringstream native_bad;
        write_object(native_bad, source, *format_ptr, c);
        CCallStackDebugContext transaction_context;
        const auto outcome = lo6rs::serialization::detail::read_object_checked_impl(
            native_bad, value, *format_ptr, c, transaction_context);
        check(outcome.encounteredError() &&
                  outcome.getError()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION &&
                  std::string_view(outcome.getError()->what()) == "result setter rejected" &&
                  outcome.context() && outcome.context()->m_operation == "read reflected object",
              "native object transaction lost diagnostic");
        check(value.m_marker == 9 && value.m_limit == 10 && value.m_managed == 7,
              "native object transaction published failed result");
        CResultPropertyRecord failing_restore;
        failing_restore.m_bRejectRestore = true;
        std::stringstream bad_restore;
        write_object(bad_restore, source, *format_ptr, c);
        bool reported = false;
        try {
            read_object(bad_restore, failing_restore, *format_ptr, c);
        } catch (const CLegacyException& error) {
            const auto* primary_ptr = error.error().cause();
            reported = std::string_view(error.what()).find("result setter restoration rejected") !=
                           std::string_view::npos &&
                       primary_ptr &&
                       std::string_view(primary_ptr->what()) == "result setter rejected" &&
                       primary_ptr->context() && primary_ptr->context()->m_pInner &&
                       primary_ptr->context()->m_pInner->m_fieldName == "m_managed";
        }
        check(reported, "rollback failure lost the original result diagnostic");
        check(failing_restore.m_marker == 1 && failing_restore.m_limit == 2,
              "rollback did not restore preceding properties");
    }
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)limit.assignImpl(value, memory::any(11), throwing);
    } catch (const CSpecificException<CError>& error) {
        caught = error.error().code() == ErrorCode::PROPERTY_RANGE_VIOLATION && error.context() &&
                 error.context()->m_fieldName == "m_limit";
    }
    check(caught, "source-site throwing result callback lost diagnostic");
#endif
}
} // namespace

namespace {
void assignment_and_editing() {
    CConstrainedGeometry value;
    const auto& cls = value.GetClassInfo();
    const auto& cell = cls.property("m_cell");
    const auto& edge = cls.property("m_edge");
    const auto& limit = cls.property("m_limit");
    check(cell.typeDescriptor() == edge.typeDescriptor(), "constraints changed type identity");
    check(cell.type().referencedClass() == &Point::GetStaticClassInfo(), "lost reflected class");
    check(cell.hasConstraint() && limit.hasConstraint(), "missing property constraint");
    cell.set(value, Point(63, 63));
    edge.set(value, Point(64, 64));
    rejects([&] { cell.set(value, Point(64, 0)); });
    rejects([&] { edge.assign(value, Point(0, 65)); });
    rejects([&] { cell.assign(value, 42); });
    check(value.m_cell == Point(63, 63) && value.m_edge == Point(64, 64),
          "invalid assignment mutated storage");
    limit.set(value, 10); // Plain native descriptor's direct assignment path.
    rejects([&] { limit.set(value, 11); });
    check(value.m_limit == 10, "direct native set bypassed constraint");
    value.m_limit = -1;
    rejects([&] { limit.validate(value); });
    limit.set(value, 1);      // An edit can correct invalid native storage.
    limit.restore(value, -1); // Exact rollback is not a new semantic assignment.
    check(value.m_limit == -1, "rollback lost invalid original value");
    limit.reset(value);
    check(value.m_limit == 0, "reset did not use checked assignment");

    editor::CSession edit;
    edit.select(value);
    edit.edit("m_cell", Point(4, 5));
    rejects([&] { edit.edit("m_cell", Point(-1, 0)); });
    check(value.m_cell == Point(4, 5) && edit.undo() && value.m_cell == Point(63, 63),
          "failed edit polluted history");
    check(edit.redo() && value.m_cell == Point(4, 5), "redo failed");
    edit.editPath("m_numbers", {1}, 10);
    rejects([&] { edit.editPath("m_numbers", {0}, 11); });
    rejects([&] { edit.insertElement("m_numbers", 1, -1); });
    check(value.m_numbers == std::vector<int>({1, 10}) && edit.undo() &&
              value.m_numbers == std::vector<int>({1, 2}),
          "nested edit or rollback failed");
    value.m_limit = -1;
    rejects([&] {
        edit.transaction([](editor::CSession& session) {
            session.edit("m_limit", 3);
            session.edit("m_cell", Point(64, 0));
        });
    });
    check(value.m_limit == -1 && value.m_cell == Point(4, 5),
          "transaction did not restore invalid native baseline");
    scripting::CSession script;
    auto token = script.bind(value);
    script.set(token, "m_limit", 7.0);
    rejects([&] { script.set(token, "m_limit", 11.0); });
    check(value.m_limit == 7, "script assignment bypassed constraint");
    edit.follow("m_cell");
    check(edit.readOnly() && &edit.inspect() == &value.m_cell,
          "constrained embedded child must not bypass parent validation");
    rejects([&] { edit.edit("m_x", 64); });
    check(edit.back() && &edit.inspect() == &value && value.m_cell == Point(4, 5),
          "read-only navigation changed parent or history");
}

void serialization_contract() {
    CConstrainedGeometry value;
    CUncheckedGeometry source;
    for (const auto* format_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        for (bool historical : {false, true}) {
            CContext options, source_options;
            if (historical) {
                options.select(value.GetClassInfo(), "legacy");
                source_options.select(source.GetClassInfo(), "legacy");
            }
            std::ostringstream actual, expected;
            write_object(actual, value, *format_ptr, options);
            write_object(expected, source, *format_ptr, source_options);
            check(actual.str() == expected.str(), "constraint changed physical representation");
            CConstrainedGeometry restored;
            restored.m_cell = Point(-1, -1);
            std::istringstream good(actual.str());
            read_object(good, restored, *format_ptr, options);
            check(restored.m_cell == value.m_cell,
                  "valid read could not correct invalid old storage");
            source.m_limit = 9;
            source.m_cell = Point(64, 1);
            std::ostringstream invalid;
            write_object(invalid, source, *format_ptr, source_options);
            std::istringstream bad(invalid.str());
            rejects([&] { read_object(bad, restored, *format_ptr, options); });
            check(restored.m_limit == value.m_limit && restored.m_cell == value.m_cell,
                  "read failure did not roll back earlier fields");
            source.m_limit = 2;
            source.m_cell = Point(1, 2);
            value.m_cell = Point(64, 1);
            rejects([&] {
                std::ostringstream out;
                write_object(out, value, *format_ptr, options);
            });
            value.m_cell = Point(1, 2);
        }
    }
    for (const auto& configuration :
         {CDocumentConfiguration::text(), CDocumentConfiguration::packed(),
          CDocumentConfiguration::wire(), CDocumentConfiguration::binary()}) {
        CPreparedSerializationPlan plan(configuration);
        const auto bytes = plan.encodeObject(value);
        CConstrainedGeometry restored;
        std::istringstream input(bytes);
        plan.readObject(input, bytes.size(), restored);
        check(restored.m_cell == value.m_cell && plan.encodeObject(restored) == bytes,
              "configured round trip failed");
        value.m_edge = Point(65, 0);
        rejects([&] { (void)plan.encodeObject(value); });
        value.m_edge = Point(3, 4);
    }
    configure_dynamic_properties({{"string", string_type()}});
    value.m_cell.addDynamicProperty("Label", "string", std::string("keep"));
    CSerializationRegistry registry;
    auto plan_ptr = registry.lookup(DefaultSerializationTypes::TEXT);
    auto options = registry.textDocumentContext(DefaultSerializationTypes::TEXT);
    const auto bytes = plan_ptr->encodeObject(value, options);
    CConstrainedGeometry restored;
    std::istringstream in(bytes);
    plan_ptr->readObject(in, bytes.size(), restored, options);
    check(restored.m_cell.dynamicProperty("Label").m_value.get<std::string>() == "keep",
          "modern constraint lost metadata");
    value.m_cell.m_x = 64;
    rejects([&] { (void)plan_ptr->encodeObject(value, options); });
}

void default_field_binding() {
    CBoundGeometry value;
    COldBoundGeometry source;
    const auto& property = value.GetClassInfo().property("m_point");
    check(property.typeDescriptor() == object_type<Point>(),
          "field binding changed semantic identity");
    check(property.hasFieldType() && property.fieldType().kind() == TypeKind::ARRAY,
          "missing physical field binding");
    check(property.interactionType().kind() == TypeKind::ARRAY &&
              property.interactionType().elementType()->numericBounds()->m_maximum == 63 &&
              property.fieldType().elementType()->numericBounds()->m_maximum == 100,
          "interaction and physical representations must be independent");
    editor::CSession edit;
    edit.select(value);
    edit.editPath("m_point", {0}, std::int32_t(63));
    rejects([&] { edit.editPath("m_point", {0}, std::int32_t(64)); });
    check(value.m_point == Point(63, 2) && edit.undo() && value.m_point == Point(1, 2),
          "indexed edit or undo did not use interaction binding");
    scripting::CSession script;
    auto token = script.bind(value);
    script.set(token, "m_point", scripting::Array{4.0, 5.0});
    auto result = std::get<scripting::Array>(script.get(token, "m_point"));
    check(result.size() == 2 && value.m_point == Point(4, 5), "script array binding failed");
    rejects([&] { script.set(token, "m_point", scripting::Array{64.0, 0.0}); });
    check(value.m_point == Point(4, 5), "script array bypassed property bounds");
    property.set(value, Point(1, 2));
    for (const auto* format_ptr : {&format<CText>(), &format<CBinary>(), &format<CWire>()}) {
        for (bool renamed : {false, true}) {
            CContext options, old_options;
            if (renamed) {
                options.select(value.GetClassInfo(), "renamed");
                old_options.select(source.GetClassInfo(), "renamed");
            }
            std::ostringstream actual, expected;
            write_object(actual, value, *format_ptr, options);
            write_object(expected, source, *format_ptr, old_options);
            check(actual.str() == expected.str(), "field binding changed historical bytes");
            CBoundGeometry restored;
            restored.m_point = Point(-1, -1);
            std::istringstream good(actual.str());
            read_object(good, restored, *format_ptr, options);
            check(restored.m_point == value.m_point, "field binding did not reconstruct value");
            source.m_marker = 9;
            source.m_point = Point(64, 0);
            std::ostringstream invalid;
            write_object(invalid, source, *format_ptr, old_options);
            std::istringstream bad(invalid.str());
            rejects([&] { read_object(bad, restored, *format_ptr, options); });
            check(restored.m_marker == 2 && restored.m_point == value.m_point,
                  "field binding bypassed validation or rollback");
            source.m_marker = 2;
            source.m_point = Point(1, 2);
        }
    }
    for (const auto& configuration :
         {CDocumentConfiguration::text(), CDocumentConfiguration::packed(),
          CDocumentConfiguration::wire(), CDocumentConfiguration::binary()}) {
        CPreparedSerializationPlan plan(configuration);
        auto bytes = plan.encodeObject(value);
        CBoundGeometry restored;
        std::istringstream in(bytes);
        plan.readObject(in, bytes.size(), restored);
        check(restored.m_point == value.m_point && plan.encodeObject(restored) == bytes,
              "configured physical field round trip failed");
    }
    value.m_marker = 11;
    rejects([&] {
        std::ostringstream out;
        write_object(out, value, format<CText>());
    });
    value.m_marker = 2;
    value.m_point.addDynamicProperty("Label", "string", std::string("keep"));
    property.validate(value); // Semantic validity is not limited by legacy representations.
    rejects([&] { edit.editPath("m_point", {0}, std::int32_t(3)); });
    rejects([&] { edit.edit("m_point", Point(3, 4)); });
    rejects([&] { script.set(token, "m_point", scripting::Array{3.0, 4.0}); });
    rejects([&] {
        std::ostringstream out;
        write_object(out, value, format<CText>());
    });
    std::ostringstream clean;
    write_object(clean, source, format<CText>());
    std::istringstream replacement(clean.str());
    rejects([&] { read_object(replacement, value, format<CText>()); });
    check(value.m_point.dynamicProperty("Label").m_value.get<std::string>() == "keep",
          "physical replacement discarded metadata");
}

template <class F> void structural_record() {
    auto layout = [](const CClassInfo& cls) {
        CReflectedRecordLayout result(cls);
        auto scalar = record_scalar<int, F>();
        result.template sequenceFields<F>().value("m_marker", scalar).value("m_limit", scalar);
        return result;
    };
    CPreparedSerializationPlan plan(layout(CConstrainedRecord::GetStaticClassInfo()));
    CPreparedSerializationPlan source_plan(layout(CUncheckedRecord::GetStaticClassInfo()));
    CConstrainedRecord value;
    CUncheckedRecord source;
    check(plan.encodeObject(value) == source_plan.encodeObject(source),
          "structural constraint changed bytes");
    source.m_marker = 5;
    source.m_limit = 11;
    const auto invalid = source_plan.encodeObject(source);
    std::istringstream bad(invalid);
    rejects([&] { plan.readObject(bad, invalid.size(), value); });
    check(value.m_marker == 1 && value.m_limit == 2, "invalid structural record changed storage");
    value.m_limit = -1;
    rejects([&] { (void)plan.encodeObject(value); });
    source.m_limit = 10;
    const auto valid = source_plan.encodeObject(source);
    std::istringstream good(valid);
    plan.readObject(good, valid.size(), value);
    check(value.m_marker == 5 && value.m_limit == 10,
          "structural read could not correct invalid storage");
}

void registration_errors() {
    CClassInfo builder({"UnpublishedConstraints", "Unpublished constraints"},
                       &CObject::GetStaticClassInfo());
    builder.addProperty({"limit", "Limit"}, &CConstrainedGeometry::m_limit, value_type<int>());
    rejects([&] { builder.addPropertyConstraint<int>("missing", require_limit); });
    rejects([&] { builder.addPropertyConstraint<double>("limit", [](const double&) {}); });
    rejects([&] { builder.addPropertyConstraint<int>("limit", {}); });
    builder.addPropertyConstraint<int>("limit", require_limit);
    rejects([&] { builder.setPropertyFieldType("missing", integer_type<int>()); });
    rejects([&] { builder.setPropertyFieldType("limit", float_type<double>()); });
    rejects([&] { builder.setPropertyFieldType("limit", TypePtr{}); });
    builder.setPropertyFieldType("limit", integer_type<int>());
    rejects([&] { builder.setPropertyInteractionType("missing", integer_type<int>()); });
    rejects([&] { builder.setPropertyInteractionType("limit", float_type<double>()); });
    rejects([&] { builder.setPropertyInteractionType("limit", TypePtr{}); });
    builder.setPropertyInteractionType("limit", integer_type<int>());
    rejects([&] { builder.setPropertyInteractionType("limit", integer_type<int>()); });
    rejects([&] { builder.setPropertyFieldType("limit", integer_type<int>()); });
    rejects([&] { builder.addPropertyConstraint<int>("limit", require_limit); });
    builder.addManagedProperty(
        {"managed", "Managed"}, &CConstrainedGeometry::m_limit, value_type<int>(),
        [](CConstrainedGeometry& owner, const int& value) { owner.m_limit = value; });
    rejects([&] { builder.addPropertyConstraint<int>("managed", require_limit); });
    CClassInfo derived({"DerivedConstraints", "Derived constraints"},
                       &CConstrainedGeometry::GetStaticClassInfo());
    rejects([&] { derived.addPropertyConstraint<int>("m_limit", require_limit); });
}
} // namespace

int main() {
    try {
        result_property_contract();
        assignment_and_editing();
        serialization_contract();
        default_field_binding();
        structural_record<CText>();
        structural_record<CBinary>();
        structural_record<CWire>();
        registration_errors();
        std::cout << "property constraints: PASS\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
