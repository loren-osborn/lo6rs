#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/serialization/modes.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition_bool) {
    if (!condition_bool)
        throw std::runtime_error("reflected record check failed");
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
    CSerializationRegistry::Plan selectSerialization(unsigned int mode,
        const CSerializationRegistry& registry, CSerializationRegistry::Plan plan_ptr) const override;
};
LO6RS_BEGIN_CLASS(CCoordinates, "Coordinates")
LO6RS_PROPERTY(m_x, "X", integer_type<std::int32_t>(-100, 100));
builder_ptr->addManagedProperty(CName{"m_y", "Y"}, &Lo6rsSelf::m_y,
    integer_type<std::int32_t>(-100, 100), [](auto& object, const std::int32_t& value) {
        if (object.m_bReject && value == 9)
            throw CError("setter rejected value");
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
    CReflectedRecordLayout result(CCoordinates::staticClassInfo());
    result.value("m_y", coordinate_codec()).value("m_x", coordinate_codec());
    return result;
}
CSerializationRegistry::Plan CCoordinates::selectSerialization(unsigned int mode,
    const CSerializationRegistry& registry, CSerializationRegistry::Plan plan_ptr) const {
    if (mode == DefaultSerializationTypes::WIRE) {
        static const auto custom_ptr = std::make_shared<const CCompiledDocumentFormat>(layout());
        return custom_ptr;
    }
    return CObject::selectSerialization(mode, registry, std::move(plan_ptr));
}
void direct() {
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
    rejects([&] { plan_ptr->readObject(trailing, golden.size()+1, target); });
    check(target.m_x == 3 && target.m_y == 5);
    // A valid first field and invalid second field must not invoke the setter.
    std::istringstream invalid(std::string("\x00\x09\x00\x65", 4));
    auto assignments = target.m_assignments;
    rejects([&] { plan_ptr->readObject(invalid, 4, target); });
    check(target.m_x == 3 && target.m_y == 5 && target.m_assignments == assignments);
    // Reverse field order so a failure in a managed setter follows assignment.
    CReflectedRecordLayout reversed(CCoordinates::staticClassInfo());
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
    limited.m_maxGraphBytes = 3;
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
    CReflectedRecordLayout incomplete(CCoordinates::staticClassInfo());
    rejects([&] { incomplete.value("m_x", record_integer<std::uint32_t>(fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER))); });
    incomplete.value("m_x", coordinate_codec());
    rejects([&] { (void)incomplete.prepare(); });
    CReflectedRecordLayout unsupported(CReference::staticClassInfo());
    rejects([&] { (void)unsupported.prepare(); });
    builder.constant("suffix", std::uint8_t(0x42), fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER));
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
    registry.registerClassMode(mode, CCoordinates::staticClassInfo());
    check(source.serialize(mode, registry) == default_stream_wire().encodeObject(source));
    registry.removeClassMode(mode, CCoordinates::staticClassInfo());
    CReflectedRecordLayout alternative(CCoordinates::staticClassInfo());
    alternative.value("m_x", coordinate_codec()).value("m_y", coordinate_codec());
    registry.registerClassMode(mode, alternative);
    check(source.serialize(mode, registry) == std::string("\xff\xfc\x00\x09", 4));
    check(plan_ptr->encodeObject(source) == bytes);
}
void runtimeBindings() {
    auto asset_ptr = memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"RuntimeCoordinates", "Runtime Coordinates"}, &COther::staticClassInfo());
    definition_ptr->addRuntimeProperty({"extra", "Extra"}, integer_type<std::uint16_t>(0, 100));
    const auto& cls = asset_ptr->addClass(std::move(definition_ptr), [](const CClassInfo& info) {
        return std::make_unique<CRuntimeDefined<COther>>(info);
    });
    CReflectedRecordLayout builder(cls);
    builder.value("extra", record_integer<std::uint16_t>(fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER)))
           .value("m_x", coordinate_codec());
    CSerializationRegistry registry;
    constexpr auto mode = DefaultSerializationTypes::BINARY;
    registry.registerClassMode(mode, builder);
    auto source_ptr = cls.create();
    auto target_ptr = cls.create();
    cls.property("extra").set(*source_ptr, std::uint16_t(19));
    cls.property("m_x").set(*source_ptr, std::int32_t(-4));
    CContext context;
    context.m_pAssetContext = asset_ptr;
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
    wrong.m_pAssetContext = memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    std::istringstream denied(bytes);
    rejects([&] { target_ptr->deserialize(denied, bytes.size(), mode, registry, wrong); });
    check(denied.tellg() == 0);
}
} // namespace
int main() {
    try {
        direct();
        dispatch();
        runtimeBindings();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
