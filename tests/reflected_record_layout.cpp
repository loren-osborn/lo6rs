#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/serialization/modes.hpp>
#include <iostream>
#include <lo6rs/stream/record_blob.hpp>
#include <sstream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition_bool, std::source_location where = std::source_location::current()) {
    if (!condition_bool)
        throw std::runtime_error("reflected record check failed at line " +
                                 std::to_string(where.line()));
}
template <class F> void rejects(F action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected reflected record rejection");
}
struct CCoordinates : CObject {
    std::int32_t m_x = 1, m_y = 2;
    bool m_bReject = false;
    unsigned int m_assignments = 0;
    LO6RS_DECLARE_CLASS(CCoordinates, CObject);
    CSerializationRegistry::Plan
    selectSerialization(unsigned int mode, const CSerializationRegistry& registry,
                        CSerializationRegistry::Plan plan_ptr) const override;
};
LO6RS_BEGIN_CLASS(CCoordinates, "Coordinates")
LO6RS_PROPERTY(m_x, "X", integer_type<std::int32_t>(-100, 100));
builder_ptr->addManagedProperty(CName{"m_y", "Y"}, &Lo6rsSelf::m_y,
                                integer_type<std::int32_t>(-100, 100),
                                [](auto& object, const std::int32_t& value) {
                                    if (object.m_bReject && value == 9)
                                        throw CLegacyException("setter rejected value");
                                    object.m_y = value;
                                    ++object.m_assignments;
                                });
LO6RS_END_CLASS()
struct COther : CObject {
    std::int32_t m_x = 1;
    LO6RS_DECLARE_CLASS(COther, CObject);
};
LO6RS_BEGIN_CLASS(COther, "Other")
LO6RS_PROPERTY(m_x, "X", integer_type<std::int32_t>());
LO6RS_END_CLASS()
struct CReference : CObject {
    CCoordinates* m_pPoint = nullptr;
    LO6RS_DECLARE_CLASS(CReference, CObject);
};
LO6RS_BEGIN_CLASS(CReference, "Reference")
LO6RS_PROPERTY(m_pPoint, "Point", object_pointer_type<CCoordinates>());
LO6RS_END_CLASS()

auto coordinate_codec() {
    return record_integer<std::int32_t>(fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER));
}
CReflectedRecordLayout layout() {
    CReflectedRecordLayout result(CCoordinates::GetStaticClassInfo());
    result.value("m_y", coordinate_codec()).value("m_x", coordinate_codec());
    return result;
}
CSerializationRegistry::Plan
CCoordinates::selectSerialization(unsigned int mode, const CSerializationRegistry& registry,
                                  CSerializationRegistry::Plan plan_ptr) const {
    if (mode == DefaultSerializationTypes::WIRE) {
        static const auto custom_ptr = std::make_shared<const CPreparedSerializationPlan>(layout());
        return custom_ptr;
    }
    return CObject::selectSerialization(mode, registry, std::move(plan_ptr));
}
struct CRecordRollback : CObject {
    std::int32_t m_first = 1, m_middle = 2, m_last = 3;
    bool m_bReject = false, m_bRejectRestore = false;
    std::shared_ptr<const CError> m_pFailure;
    LO6RS_DECLARE_CLASS(CRecordRollback, CObject);
};
LO6RS_BEGIN_CLASS(CRecordRollback, "Record Rollback")
builder_ptr->addManagedProperty(CName{"m_first", "First"}, &Lo6rsSelf::m_first,
                                integer_type<std::int32_t>(),
                                [](auto& object, const std::int32_t& value,
                                   CCallStackDebugContext& ctx) -> CResult<std::monostate> {
                                    if (object.m_bRejectRestore && value == 1)
                                        LO6RS_FAIL(ctx, CError("injected restoration failure"));
                                    object.m_first = value;
                                    return std::monostate{};
                                });
LO6RS_PROPERTY(m_middle, "Middle", integer_type<std::int32_t>());
builder_ptr->addManagedProperty(
    CName{"m_last", "Last"}, &Lo6rsSelf::m_last, integer_type<std::int32_t>(),
    [](auto& object, const std::int32_t& value,
       CCallStackDebugContext& ctx) -> CResult<std::monostate> {
        if (object.m_bReject && value == 9) {
            CResult<std::monostate> failure = lo6rs::detail::prepare_failure(
                ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "injected record failure"));
            object.m_pFailure = failure.shareError();
            return failure;
        }
        object.m_last = value;
        return std::monostate{};
    });
LO6RS_END_CLASS()
void resultPublication() {
    CReflectedRecordLayout builder(CRecordRollback::GetStaticClassInfo());
    builder.value("m_first", coordinate_codec())
        .value("m_middle", coordinate_codec())
        .value("m_last", coordinate_codec());
    CRecordRollback source;
    source.m_first = 7;
    source.m_middle = 8;
    source.m_last = 9;
    const auto bytes = builder.encodeObject(source);
    for (bool reject_restore : {false, true}) {
        CRecordRollback target;
        target.m_bReject = true;
        target.m_bRejectRestore = reject_restore;
        std::istringstream input(bytes);
        bool rejected = false;
        try {
            builder.readObject(input, bytes.size(), target);
        } catch (const CLegacyException& error) {
            rejected = true;
            check(bool(target.m_pFailure));
            if (!reject_restore)
                check(error.shareError() == target.m_pFailure);
            else
                check(std::string(error.what()).find("rollback failed") != std::string::npos);
        }
        check(rejected && target.m_middle == 2 && target.m_last == 3);
        check(target.m_first == (reject_restore ? 7 : 1));
    }
    CRecordRollback target;
    std::istringstream input(bytes);
    builder.readObject(input, bytes.size(), target);
    check(target.m_first == 7 && target.m_middle == 8 && target.m_last == 9);
}
void direct() {
    check(layout().tryValidateBindings().hasValue());
    check(CReflectedRecordLayout(CCoordinates::GetStaticClassInfo())
              .tryValidateBindings()
              .encounteredError());
    CReflectedRecordLayout checked(CCoordinates::GetStaticClassInfo());
    check(checked.tryValue("missing", coordinate_codec()).encounteredError());
    check(checked
              .tryValue("m_x", record_integer<std::uint16_t>(
                                   fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER)))
              .encounteredError());
    check(checked.tryValue("m_y", coordinate_codec()).hasValue());
    check(checked.tryValue("m_y", coordinate_codec()).encounteredError());
    check(checked.tryValue("m_x", coordinate_codec()).hasValue());
    check(checked.tryValidateBindings().hasValue());
    check(checked.tryValidateEffectiveDefinition(CContext{}).hasValue());
    check(checked.tryCheckValues({}).encounteredError());
    check(checked
              .tryCheckValues([](const auto& values,
                                 CCallStackDebugContext& ctx) -> CResult<std::monostate> {
                  auto x = values.template getImpl<std::int32_t>("m_x", ctx);
                  auto y = values.template getImpl<std::int32_t>("m_y", ctx);
                  check(x.hasValue() && y.hasValue());
                  check(values.template getImpl<std::int32_t>("missing", ctx).encounteredError());
                  check(values.template getImpl<std::uint16_t>("m_x", ctx).encounteredError());
                  if (*x.value() >= *y.value())
                      LO6RS_FAIL(ctx,
                                 CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "coordinate order"));
                  return std::monostate{};
              })
              .hasValue());
    CCoordinates checked_object;
    const auto checked_bytes = checked.encodeObject(checked_object);
    auto native_bytes = checked.tryEncodeObject(checked_object);
    check(native_bytes.hasValue() && native_bytes.value() == checked_bytes);
    CRecordRollback wrong_record_object;
    check(checked.tryEncodeObject(wrong_record_object).encounteredError());
    CContext no_depth;
    no_depth.limits().m_maxDepth = 0;
    check(checked.tryEncodeObject(checked_object, no_depth).encounteredError());
    checked_object.m_x = 4;
    check(checked.tryEncodeObject(checked_object).encounteredError());
    rejects([&] { (void)checked.encodeObject(checked_object); });
    std::istringstream accepted(checked_bytes);
    check(checked.tryReadObject(accepted, checked_bytes.size(), checked_object).hasValue());
    check(checked_object.m_x == 1 && checked_object.m_y == 2);
    // Physical order is y then x; reject the decoded invariant before any setter.
    std::string invalid_bytes("\x00\x02\x00\x04", 4);
    std::istringstream rejected(invalid_bytes);
    const auto setter_calls = checked_object.m_assignments;
    check(checked.tryReadObject(rejected, invalid_bytes.size(), checked_object).encounteredError());
    std::istringstream truncated(checked_bytes.substr(0, 1));
    check(
        checked.tryReadObject(truncated, checked_bytes.size(), checked_object).encounteredError());
    check(checked.tryAsValue<CCoordinates>().hasValue());
    check(checked.tryAsValue<CRecordRollback>().encounteredError());
    check(checked.tryAsUniqueValue().hasValue());
    check(checked.tryAsSharedValue<CCoordinates>().hasValue());
    check(checked.tryAsSharedValue<CRecordRollback>().encounteredError());
    check(checked_object.m_x == 1 && checked_object.m_y == 2 &&
          checked_object.m_assignments == setter_calls);
    CClassInfo local({"Local", "Local"}, nullptr);
    check(local.tryMarkRuntimeExtensible("absent", RuntimeOverride::REQUIRED).encounteredError());
    check(local.tryAddPropertyMetadata("absent", "key", memory::any(1)).encounteredError());
    check(!local.findMetadata("key"));
    check(serialization::detail::tryRetainSerializationClass(local).encounteredError());
    CContext operation_limits;
    operation_limits.limits().m_maxCollection = 0;
    check(layout().tryValidateOperation(operation_limits).encounteredError());
    check(layout().tryValidateOperation(CContext{}).hasValue());
    check(serialization::detail::tryRetainSerializationClass(CCoordinates::GetStaticClassInfo())
              .hasValue());
    check(local.tryAddProperty({"x", "X"}, &CCoordinates::m_x, TypedType<std::int32_t>{})
              .encounteredError());
    check(local
              .tryAddProperty({"x", "X"}, static_cast<std::int32_t CCoordinates::*>(nullptr),
                              integer_type<std::int32_t>())
              .encounteredError());
    check(local.tryAddProperty({"x", "X"}, &CCoordinates::m_x, integer_type<std::int32_t>())
              .hasValue());
    check(local.tryAddProperty({"x", "X2"}, &CCoordinates::m_y, integer_type<std::int32_t>())
              .encounteredError());
    check(local.tryAddProperty({"other", "X"}, &CCoordinates::m_y, integer_type<std::int32_t>())
              .encounteredError());
    check(local.ownProperties().size() == 1);
    CRuntimeDefinedClass runtime({"LocalRuntime", "Local Runtime"},
                                 &CCoordinates::GetStaticClassInfo());
    check(
        runtime.tryAddRuntimeProperty({"extra", "Extra"}, integer_type<std::int32_t>()).hasValue());
    check(runtime.tryAddRuntimeProperty({"extra", "Extra Again"}, integer_type<std::int32_t>())
              .encounteredError());
    check(runtime.ownProperties().size() == 1);
    ilcpl::CObjectRegistry native_registry;
    CCoordinates native;
    check(native.GetClassInfo()
              .tryBorrowNativeObject(native_registry, CObjectView(native))
              .hasValue());
    check(local.tryBorrowNativeObject(native_registry, CObjectView(native)).encounteredError());
    check(CCoordinates::GetStaticClassInfo()
              .tryBorrowNativeObject(native_registry, CObjectView{})
              .encounteredError());
    auto constraint = [](const std::int32_t&, CCallStackDebugContext&) -> CType::OperationResult {
        return std::monostate{};
    };
    check(local.tryAddPropertyConstraint<std::int32_t>("missing", constraint).encounteredError());
    check(local.tryAddPropertyConstraint<std::int32_t>("x", constraint).hasValue());
    check(local.tryAddPropertyConstraint<std::int32_t>("x", constraint).encounteredError());
    check(local.tryAddPropertyMetadata("x", "key", memory::any(1)).hasValue());
    check(local.tryAddPropertyMetadata("x", "key", memory::any(2)).encounteredError());
    check(local.trySetPropertyFieldType("x", string_type()).encounteredError());
    check(local.trySetPropertyFieldType("x", integer_type<std::int32_t>()).hasValue());
    check(local.trySetPropertyFieldType("x", integer_type<std::int32_t>()).encounteredError());
    check(local.trySetPropertyInteractionType("missing", string_type()).encounteredError());
    check(local.trySetPropertyInteractionType("x", integer_type<std::int32_t>()).hasValue());
    check(local.tryAddMetadata("class-key", memory::any(4)).hasValue());
    check(local.tryAddMetadata("class-key", memory::any(5)).encounteredError());
    check(local.tryMarkInspectionOnly().encounteredError() && !local.inspectionOnly());
    CClassInfo inspection({"Inspect", "Inspect"}, nullptr);
    check(inspection.tryMarkInspectionOnly().hasValue() && inspection.inspectionOnly());
    check(inspection.tryAddProperty({"x", "X"}, &CCoordinates::m_x, integer_type<std::int32_t>())
              .encounteredError());
    check(inspection.trySetFactory<CCoordinates>().encounteredError());
    check(inspection
              .tryAddReadOnlyProperty<CCoordinates, std::int32_t>(
                  {"x", "X"}, integer_type<std::int32_t>(),
                  [](const CCoordinates& value) -> const std::int32_t& { return value.m_x; })
              .hasValue());

    CCallStackDebugContext slot_context;
    const auto point = std::make_shared<CCoordinates>();
    std::vector<std::shared_ptr<CCoordinates>> objects{point, nullptr};
    std::vector<std::string> names{"point", ""};
    auto packed = serialization::detail::pack_named_shared_slots_impl(names, objects, CContext{},
                                                                      slot_context);
    check(packed.hasValue() && packed.value().size() == 2);
    check(serialization::detail::pack_named_shared_slots_impl(std::vector<std::string>{"point"},
                                                              objects, CContext{}, slot_context)
              .encounteredError());
    check(serialization::detail::pack_named_shared_slots_impl(
              std::vector<std::string>{"point", "hole"}, objects, CContext{}, slot_context)
              .encounteredError());
    auto slots = lo6rs::detail::take_fresh_success(std::move(packed));
    slots[1] = CNamedRecordItem<std::shared_ptr<CCoordinates>>{"invalid", nullptr};
    std::vector<std::string> out_names;
    std::vector<std::shared_ptr<CCoordinates>> out_objects;
    check(serialization::detail::unpack_named_shared_slots_impl(slots, out_names, out_objects,
                                                                CContext{}, slot_context)
              .encounteredError());
    check(out_names.empty() && out_objects.empty() && slots[0]->m_value == point);
    slots[1].reset();
    check(serialization::detail::unpack_named_shared_slots_impl(slots, out_names, out_objects,
                                                                CContext{}, slot_context)
              .hasValue());
    check(out_names == names && out_objects == objects);
    auto builder = layout();
    auto plan_ptr = builder.prepare();
    CCoordinates source, target;
    source.m_x = -4;
    source.m_y = 9;
    const std::string golden("\x00\x09\xff\xfc", 4);
    check(plan_ptr->encodeObject(source) == golden);
    std::istringstream input(golden + "!");
    plan_ptr->readObject(input, golden.size(), target);
    check(target.m_x == -4 && target.m_y == 9 && target.m_assignments == 1 && input.get() == '!');
    for (std::size_t size = 0; size < golden.size(); ++size) {
        std::istringstream truncated(golden.substr(0, size));
        target.m_x = 3;
        target.m_y = 5;
        auto assignments = target.m_assignments;
        rejects([&] { plan_ptr->readObject(truncated, golden.size(), target); });
        check(target.m_x == 3 && target.m_y == 5 && target.m_assignments == assignments);
    }
    std::istringstream trailing(golden + "!");
    rejects([&] { plan_ptr->readObject(trailing, golden.size() + 1, target); });
    check(target.m_x == 3 && target.m_y == 5);
    // A valid first field and invalid second field must not invoke the setter.
    std::istringstream invalid(std::string("\x00\x09\x00\x65", 4));
    auto assignments = target.m_assignments;
    rejects([&] { plan_ptr->readObject(invalid, 4, target); });
    check(target.m_x == 3 && target.m_y == 5 && target.m_assignments == assignments);
    // Reverse field order so a failure in a managed setter follows assignment.
    CReflectedRecordLayout reversed(CCoordinates::GetStaticClassInfo());
    reversed.value("m_x", coordinate_codec()).value("m_y", coordinate_codec());
    std::istringstream setter_failure(reversed.encodeObject(source));
    target.m_bReject = true;
    rejects([&] { reversed.readObject(setter_failure, 4, target); });
    check(target.m_x == 3 && target.m_y == 5);
    target.m_bReject = false;
    source.m_x = 101;
    rejects([&] { (void)plan_ptr->encodeObject(source); });
    source.m_x = -4;
    CContext limited;
    limited.limits().m_maxGraphBytes = 3;
    rejects([&] { (void)plan_ptr->encodeObject(source, limited); });
    std::istringstream too_big(golden);
    rejects([&] { plan_ptr->readObject(too_big, 4, target, limited); });
    check(too_big.tellg() == 0);
    COther other;
    rejects([&] { (void)plan_ptr->encodeObject(other); });
    std::istringstream wrong_class(golden);
    rejects([&] { plan_ptr->readObject(wrong_class, 4, other); });
    check(wrong_class.tellg() == 0);
    rejects([&] { builder.value("m_x", coordinate_codec()); });
    rejects([&] { builder.value("missing", coordinate_codec()); });
    CReflectedRecordLayout incomplete(CCoordinates::GetStaticClassInfo());
    rejects([&] {
        incomplete.value("m_x", record_integer<std::uint32_t>(
                                    fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER)));
    });
    incomplete.value("m_x", coordinate_codec());
    rejects([&] { (void)incomplete.prepare(); });
    CReflectedRecordLayout unsupported(CReference::GetStaticClassInfo());
    rejects([&] { (void)unsupported.prepare(); });
    builder.constant("suffix", std::uint8_t(0x42),
                     fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER));
    check(builder.encodeObject(source) == golden + "B" && plan_ptr->encodeObject(source) == golden);
}
void dispatch() {
    CSerializationRegistry registry;
    CCoordinates source, target;
    constexpr auto mode = DefaultSerializationTypes::WIRE;
    source.m_x = -4;
    source.m_y = 9;
    const auto bytes = source.serialize(mode, registry);
    check(bytes == layout().encodeObject(source));
    auto plan_ptr = registry.select(source, mode);
    check(plan_ptr->directOnly());
    std::ostringstream out;
    rejects([&] { plan_ptr->writeTree(out, source); });
    check(out.str().empty());
    std::istringstream graph(bytes);
    rejects([&] { (void)plan_ptr->readGraph(graph); });
    check(graph.tellg() == 0);
    std::istringstream input(bytes);
    target.deserialize(input, bytes.size(), mode, registry);
    check(target.m_x == -4 && target.m_y == 9);
    registry.registerOrdinaryClassMode(mode, CCoordinates::GetStaticClassInfo());
    check(source.serialize(mode, registry) == default_stream_wire().encodeObject(source));
    registry.removeClassMode(mode, CCoordinates::GetStaticClassInfo());
    CReflectedRecordLayout alternative(CCoordinates::GetStaticClassInfo());
    alternative.value("m_x", coordinate_codec()).value("m_y", coordinate_codec());
    registry.registerClassLayout(mode, alternative);
    check(source.serialize(mode, registry) == std::string("\xff\xfc\x00\x09", 4));
    check(plan_ptr->encodeObject(source) == bytes);
}
// Removed overload names must not silently resolve to a different policy.
template <class Registry>
concept HasObsoleteClassPolicy = requires(Registry& r, const CClassInfo& cls) {
    r.registerClassMode(0u, cls);
} || requires(Registry& r, const CReflectedRecordLayout& layout) {
    r.registerClassMode(0u, layout);
} || requires(Registry& r, const CClassInfo& cls, CDocumentConfiguration config) {
    r.registerClassMode(0u, cls, config);
} || requires(Registry& r, const CReflectedRecordLayout& layout) {
    r.replaceClassMode(0u, layout);
} || requires(Registry& r, const CClassInfo& cls, CDocumentConfiguration config) {
    r.replaceClassMode(0u, cls, config);
};
static_assert(!HasObsoleteClassPolicy<CSerializationRegistry>);

// Explicit policy operations have the same selection and snapshot contracts.
void explicitClassPolicy() {
    using Mode = DefaultSerializationTypes;
    CSerializationRegistry registry;
    CCoordinates source, target;
    const auto& cls = CCoordinates::GetStaticClassInfo();
    source.m_x = -4;
    source.m_y = 9;
    const auto original = source.serialize(Mode::WIRE, registry);
    auto reversed = CReflectedRecordLayout::forClass<CCoordinates>();
    check(&reversed.targetClass() == &cls);
    reversed.value("m_x", coordinate_codec()).value("m_y", coordinate_codec());
    const std::string golden("\xff\xfc\x00\x09", 4);
    auto incomplete = CReflectedRecordLayout::forClass<CCoordinates>();
    incomplete.value("m_x", coordinate_codec());
    rejects([&] { registry.registerClassLayout(Mode::WIRE, incomplete); });
    check(!registry.lookupClassOverride(Mode::WIRE, cls));
    rejects([&] { registry.registerClassLayout(999u, reversed); });
    rejects([&] { registry.replaceClassLayout(Mode::WIRE, reversed); });
    registry.registerClassLayout(Mode::WIRE, reversed);
    auto snapshot_ptr = registry.lookupClassOverride(Mode::WIRE, cls);
    check(snapshot_ptr->directOnly() && snapshot_ptr->encodeObject(source) == golden);
    check(source.serialize(Mode::WIRE, registry) == golden);
    std::istringstream in(golden + "!");
    target.deserialize(in, golden.size(), Mode::WIRE, registry);
    check(target.m_x == -4 && target.m_y == 9 && in.get() == '!');
    rejects(
        [&] { registry.registerClassDocument(Mode::WIRE, cls, CDocumentConfiguration::packed()); });
    rejects([&] { registry.registerOrdinaryClassMode(Mode::WIRE, cls); });
    rejects([&] { registry.replaceClassLayout(Mode::WIRE, incomplete); });
    check(registry.lookupClassOverride(Mode::WIRE, cls) == snapshot_ptr);
    registry.replaceClassDocument(Mode::WIRE, cls, CDocumentConfiguration::packed());
    check(source.serialize(Mode::WIRE, registry) ==
          CPreparedSerializationPlan(CDocumentConfiguration::packed()).encodeObject(source));
    registry.replaceOrdinaryClassMode(Mode::WIRE, cls);
    auto ordinary_ptr = registry.lookup(Mode::WIRE);
    check(registry.select(source, Mode::WIRE) == ordinary_ptr);
    registry.replaceMode(Mode::WIRE, CDocumentConfiguration::text());
    check(registry.select(source, Mode::WIRE) == ordinary_ptr);
    registry.replaceOrdinaryClassMode(Mode::WIRE, cls);
    check(registry.select(source, Mode::WIRE) == registry.lookup(Mode::WIRE));
    registry.replaceClassLayout(Mode::WIRE, reversed);
    check(source.serialize(Mode::WIRE, registry) == golden);
    registry.removeClassMode(Mode::WIRE, cls);
    check(source.serialize(Mode::WIRE, registry) == original);
    rejects([&] { registry.replaceOrdinaryClassMode(Mode::WIRE, cls); });
    registry.registerClassLayout(Mode::WIRE, reversed);
    check(source.serialize(Mode::WIRE, registry) == golden);
    registry.removeClassMode(Mode::WIRE, cls);
    registry.registerClassDocument(Mode::WIRE, cls, CDocumentConfiguration::packed());
    check(source.serialize(Mode::WIRE, registry) ==
          CPreparedSerializationPlan(CDocumentConfiguration::packed()).encodeObject(source));
    registry.removeClassMode(Mode::WIRE, cls);
    registry.registerOrdinaryClassMode(Mode::WIRE, cls);
    check(registry.select(source, Mode::WIRE) == registry.lookup(Mode::WIRE));
    check(snapshot_ptr->encodeObject(source) == golden);
}
struct CEnvelope : CObject {
    CCoordinates m_point;
    std::vector<CCoordinates> m_points;
    std::uint8_t m_marker = 7;
    bool m_bCorruptPoint = false;
    LO6RS_DECLARE_CLASS(CEnvelope, CObject);
};
LO6RS_BEGIN_CLASS(CEnvelope, "Envelope")
LO6RS_PROPERTY(m_point, "Point", object_type<CCoordinates>());
LO6RS_PROPERTY(m_points, "Points", sequence_type<CCoordinates>(object_type<CCoordinates>()));
builder_ptr->addManagedProperty(CName{"m_marker", "Marker"}, &Lo6rsSelf::m_marker,
                                integer_type<std::uint8_t>(0, 9),
                                [](auto& object, const std::uint8_t& value) {
                                    object.m_marker = value;
                                    // Restoring the previous marker (4) does not repeat the side
                                    // effect.
                                    if (object.m_bCorruptPoint && value == 7)
                                        object.m_point.m_x = 50;
                                });
LO6RS_END_CLASS()
void nestedBodies() {
    constexpr auto mode = DefaultSerializationTypes::WIRE;
    CSerializationRegistry registry;
    const CCoordinates prototype;
    const auto child_ptr = registry.selectInlineLayout(prototype, mode);
    CReflectedRecordLayout parent(CEnvelope::GetStaticClassInfo());
    parent.inlineObject<CCoordinates>("m_point", *child_ptr)
        .inlineObjects<CCoordinates>("m_points", counted_collection(varuint_index()), *child_ptr)
        .value("m_marker", record_integer<std::uint8_t>(
                               fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER)));
    CEnvelope source, target;
    source.m_point.m_x = -4;
    source.m_point.m_y = 9;
    source.m_points.emplace_back();
    source.m_points.back().m_x = 3;
    source.m_points.back().m_y = 5;
    const std::string golden("\x00\x09\xff\xfc\x01\x00\x05\x00\x03\x07", 10);
    check(parent.encodeObject(source) == golden);
    std::istringstream input(golden + "!");
    parent.readObject(input, golden.size(), target);
    check(target.m_point.m_x == -4 && target.m_point.m_y == 9 && target.m_points.size() == 1 &&
          target.m_points.front().m_x == 3 && target.m_points.front().m_y == 5 &&
          input.get() == '!');
    for (std::size_t size = 0; size < golden.size(); ++size) {
        target.m_point.m_x = 12;
        target.m_marker = 4;
        std::istringstream truncated(golden.substr(0, size));
        rejects([&] { parent.readObject(truncated, golden.size(), target); });
        check(target.m_point.m_x == 12 && target.m_marker == 4 && target.m_points.size() == 1);
    }
    auto malformed = golden;
    malformed.back() = 10;
    std::istringstream invalid(malformed);
    rejects([&] { parent.readObject(invalid, malformed.size(), target); });
    check(target.m_point.m_x == 12 && target.m_marker == 4 && target.m_points.front().m_x == 3);
    CContext limited;
    limited.limits().m_maxDepth = 1;
    rejects([&] { (void)parent.encodeObject(source, limited); });
    std::istringstream depth(golden);
    rejects([&] { parent.readObject(depth, golden.size(), target, limited); });
    limited.limits().m_maxDepth = 2;
    check(parent.encodeObject(source, limited) == golden);
    limited.limits().m_maxGraphBytes = golden.size() - 1;
    rejects([&] { (void)parent.encodeObject(source, limited); });
    // Application policy takes precedence; the existing parent keeps its snapshot.
    CReflectedRecordLayout alternate(CCoordinates::GetStaticClassInfo());
    alternate.value("m_x", coordinate_codec()).value("m_y", coordinate_codec());
    registry.registerClassLayout(mode, alternate);
    const auto replacement_ptr = registry.selectInlineLayout(prototype, mode);
    CReflectedRecordLayout replacement(CEnvelope::GetStaticClassInfo());
    replacement.inlineObject<CCoordinates>("m_point", *replacement_ptr)
        .inlineObjects<CCoordinates>("m_points", counted_collection(varuint_index()),
                                     *replacement_ptr)
        .value("m_marker", record_integer<std::uint8_t>(
                               fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER)));
    check(replacement.encodeObject(source) ==
          std::string("\xff\xfc\x00\x09\x01\x00\x03\x00\x05\x07", 10));
    check(parent.encodeObject(source) == golden);
    registry.removeClassMode(mode, CCoordinates::GetStaticClassInfo());
    registry.registerOrdinaryClassMode(mode, CCoordinates::GetStaticClassInfo());
    rejects([&] { (void)registry.selectInlineLayout(prototype, mode); });
    CReflectedRecordLayout wrong(CEnvelope::GetStaticClassInfo());
    CReflectedRecordLayout other(COther::GetStaticClassInfo());
    other.value("m_x", coordinate_codec());
    rejects([&] { wrong.inlineObject<CCoordinates>("m_point", other); });
    rejects([&] { wrong.inlineObject<CCoordinates>("m_marker", *child_ptr); });
    // Failure after installing the private inline/supplementary callbacks must
    // not leave a callback for the wrongly typed property in the finished plan.
    wrong.inlineObject<CCoordinates>("m_point", *child_ptr)
        .inlineObjects<CCoordinates>("m_points", counted_collection(varuint_index()), *child_ptr)
        .value("m_marker", record_integer<std::uint8_t>(
                               fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER)));
    check(wrong.encodeObject(source) == golden);
    std::istringstream repaired(golden);
    CEnvelope repaired_target;
    wrong.readObject(repaired, golden.size(), repaired_target);
    check(repaired_target.m_point.m_x == source.m_point.m_x &&
          repaired_target.m_points.size() == source.m_points.size() &&
          repaired_target.m_marker == source.m_marker);
    // An incoming replacement must not silently discard retained child metadata.
    target.m_point.replaceGenericData(std::make_unique<CGenericData>());
    std::istringstream retained(golden);
    rejects([&] { parent.readObject(retained, golden.size(), target); });
    check(target.m_point.genericData() && retained.tellg() == 0);
    target.m_point.replaceGenericData(nullptr);
    target.m_points.front().replaceGenericData(std::make_unique<CGenericData>());
    std::istringstream retained_element(golden);
    rejects([&] { parent.readObject(retained_element, golden.size(), target); });
    check(target.m_points.front().genericData() && retained_element.tellg() == 0);
    target.m_points.front().replaceGenericData(nullptr);
    // An outer managed setter cannot violate a child's additional layout invariant.
    auto constrained = layout();
    constrained.checkValues([](const CReflectedRecordLayout::CValues& values) {
        if (values.get<std::int32_t>("m_x") > values.get<std::int32_t>("m_y"))
            throw CLegacyException("inconsistent coordinates");
    });
    CReflectedRecordLayout guarded(CEnvelope::GetStaticClassInfo());
    guarded.inlineObject<CCoordinates>("m_point", constrained)
        .inlineObjects<CCoordinates>("m_points", counted_collection(varuint_index()), constrained)
        .value("m_marker", record_integer<std::uint8_t>(
                               fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER)));
    target.m_bCorruptPoint = true;
    std::istringstream setter_failure(golden);
    rejects([&] { guarded.readObject(setter_failure, golden.size(), target); });
    check(target.m_point.m_x == 12 && target.m_marker == 4 && target.m_points.front().m_x == 3);
    target.m_bCorruptPoint = false;
    // The same prepared body is usable in a non-reflected native record.
    struct CNativeRecord {
        CCoordinates m_point;
    };
    CStreamRecordLayout<CNativeRecord> native;
    native.value("point", &CNativeRecord::m_point, child_ptr->asValue<CCoordinates>());
    CNativeRecord value;
    value.m_point = source.m_point;
    check(native.encode(value) == golden.substr(0, 4));
    auto decoded = native.decode(golden.substr(0, 4));
    check(decoded.m_point.m_x == -4 && decoded.m_point.m_y == 9);
}
void runtimeBindings() {
    auto asset_ptr = memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"RuntimeCoordinates", "Runtime Coordinates"}, &COther::GetStaticClassInfo());
    definition_ptr->addRuntimeProperty({"extra", "Extra"}, integer_type<std::uint16_t>(0, 100));
    const auto& cls = asset_ptr->addClass(std::move(definition_ptr), [](const CClassInfo& info) {
        return std::make_unique<CRuntimeDefined<COther>>(info);
    });
    CReflectedRecordLayout builder(cls);
    builder
        .value("extra", record_integer<std::uint16_t>(
                            fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER)))
        .value("m_x", coordinate_codec());
    CSerializationRegistry registry;
    constexpr auto mode = DefaultSerializationTypes::BINARY;
    registry.registerClassLayout(mode, builder);
    auto source_ptr = cls.create();
    auto target_ptr = cls.create();
    cls.property("extra").set(*source_ptr, std::uint16_t(19));
    cls.property("m_x").set(*source_ptr, std::int32_t(-4));
    CContext context;
    context.knowledge().m_pAssetContext = asset_ptr;
    const auto bytes = source_ptr->serialize(mode, registry, context);
    check(bytes == std::string("\x13\xff\xfc", 3));
    std::istringstream input(bytes);
    target_ptr->deserialize(input, bytes.size(), mode, registry, context);
    check(cls.property("extra").get<std::uint16_t>(*target_ptr) == 19 &&
          cls.property("m_x").get<std::int32_t>(*target_ptr) == -4);
    std::istringstream invalid(std::string("\x65\x00\x07", 3));
    rejects([&] { target_ptr->deserialize(invalid, 3, mode, registry, context); });
    check(cls.property("extra").get<std::uint16_t>(*target_ptr) == 19 &&
          cls.property("m_x").get<std::int32_t>(*target_ptr) == -4);
    CContext wrong;
    wrong.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    std::istringstream denied(bytes);
    rejects([&] { target_ptr->deserialize(denied, bytes.size(), mode, registry, wrong); });
    check(denied.tellg() == 0);
}
struct CCompound : CObject {
    using Items = std::vector<std::optional<std::uint16_t>>;
    std::string m_name;
    Items m_items;
    CByteBuffer m_data;
    bool m_bReject = false;
    bool m_bDistort = false;
    unsigned int m_assignments = 0;
    LO6RS_DECLARE_CLASS(CCompound, CObject);
};
LO6RS_BEGIN_CLASS(CCompound, "Compound")
LO6RS_PROPERTY(m_name, "Name", string_type());
LO6RS_PROPERTY(m_items, "Items",
               sequence_type<std::optional<std::uint16_t>>(
                   optional_type(integer_type<std::uint16_t>(0, 100))));
builder_ptr->addManagedProperty(CName{"m_data", "Data"}, &Lo6rsSelf::m_data, byte_buffer_type(),
                                [](auto& object, const CByteBuffer& value) {
                                    if (object.m_bReject && value.m_bytes.size() == 3)
                                        throw CLegacyException("blob setter rejected value");
                                    object.m_data = value;
                                    ++object.m_assignments;
                                    if (object.m_bDistort && value.m_bytes.size() == 3)
                                        object.m_data.m_bytes.pop_back();
                                });
LO6RS_END_CLASS()

void compoundBindings() {
    auto byte_ptr = fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER);
    auto item = record_optional(record_integer<std::uint16_t>(byte_ptr),
                                record_boolean(integer_boolean(byte_ptr, 1, 0, 1)));
    CReflectedRecordLayout builder(CCompound::GetStaticClassInfo());
    builder.value("m_name", record_string(length_prefixed_string(varuint_index())))
        .value("m_items",
               record_sequence<CCompound::Items>(counted_collection(varuint_index()), item))
        .value("m_data", record_blob(varuint_index()));
    CCompound source, target;
    source.m_name = "AB";
    source.m_items = {std::uint16_t(7), std::nullopt, std::uint16_t(19)};
    source.m_data.m_bytes = {0, 255, 66};
    const std::string golden("\x02"
                             "AB\x03\x01\x07\x00\x01\x13\x03\x00\xff\x42",
                             13);
    check(builder.encodeObject(source) == golden);
    target.m_name = "old";
    target.m_items = {std::uint16_t(5)};
    target.m_data.m_bytes = {42};
    auto unchanged = [&] {
        check(target.m_name == "old" && target.m_items == CCompound::Items{std::uint16_t(5)} &&
              target.m_data.m_bytes == memory::Vector<std::uint8_t>{42});
    };
    for (std::size_t size = 0; size < golden.size(); ++size) {
        std::istringstream truncated(golden.substr(0, size));
        rejects([&] { builder.readObject(truncated, golden.size(), target); });
        unchanged();
    }
    auto invalid = golden;
    invalid[5] = char(101);
    std::istringstream invalid_input(invalid);
    rejects([&] { builder.readObject(invalid_input, invalid.size(), target); });
    unchanged();
    target.m_bReject = true;
    std::istringstream setter_failure(golden);
    rejects([&] { builder.readObject(setter_failure, golden.size(), target); });
    unchanged();
    target.m_bReject = false;
    CContext limited;
    limited.limits().m_maxBlobBytes = 2;
    rejects([&] { (void)builder.encodeObject(source, limited); });
    std::istringstream too_large(golden);
    rejects([&] { builder.readObject(too_large, golden.size(), target, limited); });
    unchanged();
    limited = {};
    limited.limits().m_maxCollection = 3;
    source.m_items.push_back(std::nullopt);
    rejects([&] { (void)builder.encodeObject(source, limited); });
    source.m_items.pop_back();
    auto wrong_size = golden;
    wrong_size[9] = 4;
    std::istringstream beyond_extent(wrong_size);
    rejects([&] { builder.readObject(beyond_extent, wrong_size.size(), target); });
    unchanged();
    std::istringstream input(golden + "!");
    builder.readObject(input, golden.size(), target);
    check(target.m_name == source.m_name && target.m_items == source.m_items &&
          target.m_data == source.m_data && input.get() == '!');
    CStreamRecordLocal<std::uint16_t> size;
    CReflectedRecordLayout dependent(CCompound::GetStaticClassInfo());
    const auto blob = [](const std::uint16_t& count) { return record_blob(count); };
    rejects([&] { dependent.valueFrom("m_data", size, blob); });
    dependent.local("blob-size", size, record_integer<std::uint16_t>(byte_ptr),
                    [](const CReflectedRecordLayout::CValues& values) -> std::uint16_t {
                        const auto count = values.get<CByteBuffer>("m_data").m_bytes.size();
                        if (count > UINT16_MAX)
                            throw CLegacyException("blob size exceeds native width");
                        return static_cast<std::uint16_t>(count);
                    });
    dependent.valueFrom("m_data", size, blob)
        .value("m_name", record_string(length_prefixed_string(varuint_index())))
        .value("m_items",
               record_sequence<CCompound::Items>(counted_collection(varuint_index()), item));
    // Rule depends on complete semantic values, not physical field order.
    dependent.checkValues([](const CReflectedRecordLayout::CValues& values) {
        if (values.get<CByteBuffer>("m_data").m_bytes.size() !=
            values.get<std::string>("m_name").size() + 1)
            throw CLegacyException("inconsistent name and payload size");
    });
    rejects([&] { dependent.checkValues({}); });
    rejects([&] { dependent.valueFrom("m_data", size, blob); });
    auto prepared_ptr = dependent.prepare();
    const std::string dependent_golden("\x03\x00\xff\x42\x02"
                                       "AB\x03\x01\x07\x00\x01\x13",
                                       13);
    check(dependent.encodeObject(source) == dependent_golden);
    check(prepared_ptr->encodeObject(source) == dependent_golden);
    dependent.checkValues(
        [](const CReflectedRecordLayout::CValues&) { throw CLegacyException("later rule"); });
    rejects([&] { (void)dependent.encodeObject(source); });
    dependent = *prepared_ptr;
    target.m_name = "old";
    target.m_data.m_bytes = {42};
    target.m_items = {std::uint16_t(5)};
    auto assignments = target.m_assignments;
    auto inconsistent = dependent_golden;
    inconsistent[4] = 1;
    inconsistent.erase(6, 1);
    std::istringstream inconsistent_input(inconsistent);
    rejects([&] { dependent.readObject(inconsistent_input, inconsistent.size(), target); });
    unchanged();
    check(target.m_assignments == assignments);
    target.m_bDistort = true;
    std::istringstream distorted(dependent_golden);
    rejects([&] { dependent.readObject(distorted, dependent_golden.size(), target); });
    unchanged();
    target.m_bDistort = false;
    std::istringstream valid(dependent_golden);
    dependent.readObject(valid, dependent_golden.size(), target);
    check(target.m_name == source.m_name && target.m_data == source.m_data);
    source.m_name = "";
    rejects([&] { (void)dependent.encodeObject(source); });
    source.m_name = "AB";
    source.m_items = {std::uint16_t(101)};
    rejects([&] { (void)builder.encodeObject(source); });
}
template <class T>
concept RecordBindable = requires(CReflectedRecordLayout& layout, CStreamRecordValue<T> codec) {
    layout.value("field", codec);
};
static_assert(!RecordBindable<CCoordinates*>);
static_assert(!RecordBindable<std::vector<std::shared_ptr<CCoordinates>>>);
static_assert(!RecordBindable<std::optional<CCoordinates>>);

void multipleLocalBindings() {
    CReflectedRecordLayout builder(CCompound::GetStaticClassInfo());
    CStreamRecordLocal<std::uint8_t> count;
    CStreamRecordLocal<std::uint16_t> width;
    auto integer_ptr = little_endian_integer();
    auto codec = [](const std::uint8_t& rows, const std::uint16_t& bytes) {
        if (rows > 8 || bytes > 8)
            throw CLegacyException("invalid blob dimensions");
        return record_blob(std::size_t(rows) * bytes);
    };
    builder.local("rows", count, record_integer<std::uint8_t>(integer_ptr),
                  [](const CReflectedRecordLayout::CValues&) -> std::uint8_t { return 2; });
    rejects([&] { builder.valueFrom("m_data", std::tuple{count, width}, codec); });
    builder.local("width", width, record_integer<std::uint16_t>(integer_ptr),
                  [](const CReflectedRecordLayout::CValues& values) -> std::uint16_t {
                      auto size = values.get<CByteBuffer>("m_data").m_bytes.size();
                      if (size % 2 || size / 2 > 8)
                          throw CLegacyException("invalid source dimensions");
                      return static_cast<std::uint16_t>(size / 2);
                  });
    builder.valueFrom("m_data", std::tuple{count, width}, codec)
        .value("m_name", record_string(length_prefixed_string(varuint_index())))
        .value("m_items",
               record_sequence<CCompound::Items>(
                   counted_collection(varuint_index()),
                   record_optional(record_integer<std::uint16_t>(integer_ptr),
                                   record_boolean(integer_boolean(integer_ptr, 1, 0, 1)))));
    CCompound source, target;
    source.m_data.m_bytes = {1, 2, 3, 4};
    source.m_name = "X";
    target.m_name = "old";
    target.m_data.m_bytes = {42};
    const std::string golden("\x02\x02\x00\x01\x02\x03\x04\x01X\x00", 10);
    auto prepared_ptr = builder.prepare();
    check(prepared_ptr->encodeObject(source) == golden);
    auto unchanged = [&] {
        check(target.m_name == "old" && target.m_data.m_bytes == memory::Vector<std::uint8_t>{42});
    };
    for (std::size_t n = 0; n < golden.size(); ++n) {
        std::istringstream truncated(golden.substr(0, n));
        rejects([&] { prepared_ptr->readObject(truncated, golden.size(), target); });
        unchanged();
    }
    auto invalid = golden;
    invalid[1] = 9;
    std::istringstream bad(invalid);
    rejects([&] { prepared_ptr->readObject(bad, invalid.size(), target); });
    unchanged();
    std::istringstream good(golden);
    prepared_ptr->readObject(good, golden.size(), target);
    check(target.m_name == source.m_name && target.m_data == source.m_data);
}
void runtimeCompoundBindings() {
    using Items = std::pmr::vector<std::uint16_t>;
    auto asset_ptr = memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"RuntimeItems", "Runtime Items"}, &COther::GetStaticClassInfo());
    definition_ptr->addRuntimeProperty(
        {"items", "Items"},
        sequence_type<std::uint16_t, std::pmr::polymorphic_allocator<std::uint16_t>>(
            integer_type<std::uint16_t>(0, 100)));
    const auto& cls = asset_ptr->addClass(std::move(definition_ptr), [](const CClassInfo& info) {
        return std::make_unique<CRuntimeDefined<COther>>(info);
    });
    auto codec = record_sequence<Items>(
        counted_collection(varuint_index()),
        record_integer<std::uint16_t>(fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER)));
    CReflectedRecordLayout builder(cls);
    builder.value("items", codec).value("m_x", coordinate_codec());
    auto source_ptr = cls.create();
    auto target_ptr = cls.create();
    cls.property("items").set(*source_ptr, Items{3, 4});
    cls.property("m_x").set(*source_ptr, std::int32_t(8));
    CContext context;
    context.knowledge().m_pAssetContext = asset_ptr;
    const std::string golden("\x02\x03\x04\x00\x08", 5);
    check(builder.encodeObject(*source_ptr, context) == golden);
    std::istringstream input(golden);
    builder.readObject(input, golden.size(), *target_ptr, context);
    const auto& items = cls.property("items").get<Items>(*target_ptr);
    check(items == Items{3, 4} && items.get_allocator().resource() == memory::resource());
    auto invalid = golden;
    invalid[2] = 101;
    std::istringstream invalid_input(invalid);
    rejects([&] { builder.readObject(invalid_input, invalid.size(), *target_ptr, context); });
    check(items == Items{3, 4} && cls.property("m_x").get<std::int32_t>(*target_ptr) == 8);

    // Native storage equality alone is not permission to bypass the semantic
    // element descriptor of a collection.
    auto opaque_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"OpaqueItems", "Opaque Items"},
                                                             &COther::GetStaticClassInfo());
    opaque_ptr->addRuntimeProperty({"items", "Items"}, value_type<Items>());
    const auto& opaque = asset_ptr->addClass(std::move(opaque_ptr), [](const CClassInfo& info) {
        return std::make_unique<CRuntimeDefined<COther>>(info);
    });
    CReflectedRecordLayout unsupported(opaque);
    rejects([&] { unsupported.value("items", codec); });
}
} // namespace
int main() {
    try {
        direct();
        resultPublication();
        dispatch();
        explicitClassPolicy();
        runtimeBindings();
        compoundBindings();
        multipleLocalBindings();
        runtimeCompoundBindings();
        nestedBodies();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
