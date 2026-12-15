#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("contextual record check failed at line " +
                                 std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected contextual record rejection");
}
struct CBase : CObject {
    int m_x = 3, m_hidden = 99;
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
LO6RS_BEGIN_CLASS(CBase, "Base")
LO6RS_PROPERTY(m_x, "X", integer_type<int>(0, 100));
LO6RS_PROPERTY(m_hidden, "Hidden", integer_type<int>());
LO6RS_PROFILE("shared", "Shared", {{"m_x", "Horizontal"}});
LO6RS_END_CLASS()
struct CAsset : CBase {
    int m_y = 4, m_z = 5;
    LO6RS_DECLARE_CLASS(CAsset, CBase);
};
LO6RS_BEGIN_CLASS(CAsset, "Asset")
LO6RS_PROPERTY(m_y, "Y", integer_type<int>(0, 100));
LO6RS_PROPERTY(m_z, "Z", integer_type<int>(0, 100));
LO6RS_PROFILE("first", "First", {{"m_y", "Vertical"}});
LO6RS_PROFILE("second", "Second", {{"m_z", "Depth"}});
LO6RS_END_CLASS()
struct CManaged : CObject {
    int m_value = 0;
    LO6RS_DECLARE_CLASS(CManaged, CObject);
};
LO6RS_BEGIN_CLASS(CManaged, "Managed")
builder_ptr->addManagedProperty(CName{"m_value", "Value"}, &Lo6rsSelf::m_value, integer_type<int>(),
                                [](auto& object, const int& value) { object.m_value = value; });
LO6RS_PROFILE("managed", "Managed", {{"m_value", "Value"}});
LO6RS_END_CLASS()
struct CNamedAsset : CObject {
    std::string m_name = "old";
    int m_value = 3, m_hidden = 99;
    LO6RS_DECLARE_CLASS(CNamedAsset, CObject);
};
LO6RS_BEGIN_CLASS(CNamedAsset, "NamedAsset")
LO6RS_PROPERTY(m_name, "Name", string_type());
LO6RS_PROPERTY(m_value, "Value", integer_type<int>(0, 100));
LO6RS_PROPERTY(m_hidden, "Hidden", integer_type<int>());
LO6RS_PROFILE("named", "Named", {{"m_name", "Label"}, {"m_value", "Number"}});
LO6RS_END_CLASS()
auto small() {
    return record_integer<int>(fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER));
}
CContext context(bool second, bool asset) {
    CContext c;
    if (asset)
        c.knowledge().m_pAssetContext =
            memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    c.select(CBase::GetStaticClassInfo(), "shared");
    c.select(CAsset::GetStaticClassInfo(), second ? "second" : "first");
    return c;
}
void exercise(bool asset) {
    const auto& cls = CAsset::GetStaticClassInfo();
    auto first = context(false, asset);
    auto second = context(true, asset);
    auto first_layout = CReflectedRecordLayout::forContextualClass<CAsset>(first);
    auto second_layout = CReflectedRecordLayout::forContextualClass(cls, second);
    rejects([&] { first_layout.value("m_y", small()); });
    rejects([&] { first_layout.value("Hidden", small()); });
    rejects([&] { first_layout.value("Depth", small()); });
    // Physical order need not be the native or profile declaration order.
    CStreamRecordLocal<int> vertical;
    first_layout.valueAsLocal("Vertical", vertical, small());
    rejects([&] { first_layout.prepare(); });
    rejects([&] { first_layout.value("Vertical", small()); });
    first_layout.valueFrom("Horizontal", vertical, [](int value) {
        if (value > 100)
            throw CLegacyException("invalid dependent value");
        return small();
    });
    first_layout.checkValues([](const auto& values) {
        if (values.template get<int>("Vertical") == values.template get<int>("Horizontal"))
            throw CLegacyException("coordinates must differ");
    });
    second_layout.value("Horizontal", small()).value("Depth", small());
    auto plan_ptr = first_layout.prepare();
    CAsset source, target;
    source.m_x = 7;
    source.m_y = 12;
    source.m_z = 21;
    target.m_hidden = -7;
    target.m_z = 33;
    const auto bytes = plan_ptr->encodeObject(source, first);
    check(bytes == std::string("\x0c\x07", 2));
    check(second_layout.encodeObject(source, second) == std::string("\x07\x15", 2));
    std::istringstream input(bytes + "!");
    plan_ptr->readObject(input, bytes.size(), target, first);
    check(target.m_x == 7 && target.m_y == 12 && target.m_hidden == -7 && target.m_z == 33);
    check(input.get() == '!');
    rejects([&] { plan_ptr->encodeObject(source); });
    rejects([&] { plan_ptr->encodeObject(source, second); });
    std::istringstream wrong(bytes);
    rejects([&] { plan_ptr->readObject(wrong, bytes.size(), target, second); });
    check(wrong.tellg() == std::streampos(0));
    for (const auto& bad : {std::string("\x0c", 1), std::string("\x0c\x65", 2),
                            std::string("\x07\x07", 2), bytes + "!"}) {
        std::istringstream invalid(bad);
        rejects([&] { plan_ptr->readObject(invalid, bad.size(), target, first); });
        check(target.m_x == 7 && target.m_y == 12 && target.m_hidden == -7 && target.m_z == 33);
    }
    check(!plan_ptr->binaryDescription());
    rejects([&] { plan_ptr->asValue<CAsset>(); });
    rejects([&] { first_layout.sequenceFields<CText>(); });
    CPreparedSerializationPlan facade(*plan_ptr);
    std::istringstream valid(bytes);
    facade.readObject(valid, bytes.size(), target, first);
    // A native plan is never an alternative under a selected shim.
    CReflectedRecordLayout native(cls);
    native.value("m_x", small())
        .value("m_hidden", small())
        .value("m_y", small())
        .value("m_z", small());
    rejects([&] { native.encodeObject(source, first); });
    if (asset) {
        CContext frozen;
        frozen.knowledge().m_pAssetContext = first.knowledge().m_pAssetContext->freeze();
        check(plan_ptr->encodeObject(source, frozen) == bytes);
        // Independently installed profile definitions are not silently treated
        // as identical just because their names or shapes match.
        auto independent = context(false, true);
        rejects([&] { plan_ptr->encodeObject(source, independent); });
    }
}
void mixedStringProfile() {
    CContext c;
    c.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    c.select(CNamedAsset::GetStaticClassInfo(), "named");
    CReflectedRecordLayout layout(CNamedAsset::GetStaticClassInfo(), c);
    layout.value("Label", record_string(length_prefixed_terminated_string(varuint_index())))
        .value("Number", small());
    CNamedAsset source, target;
    source.m_name = "abc";
    source.m_value = 7;
    target.m_hidden = -3;
    const std::string golden("\x03"
                             "abc\0\x07",
                             6);
    check(layout.encodeObject(source, c) == golden);
    for (const auto& bad : {std::string("\x03"
                                        "abc!\x07",
                                        6),
                            std::string("\x03"
                                        "abc\0\x65",
                                        6),
                            golden.substr(0, 5)}) {
        std::istringstream input(bad);
        rejects([&] { layout.readObject(input, bad.size(), target, c); });
        check(target.m_name == "old" && target.m_value == 3 && target.m_hidden == -3);
    }
    std::istringstream input(golden + "!");
    layout.readObject(input, golden.size(), target, c);
    check(target.m_name == "abc" && target.m_value == 7 && target.m_hidden == -3);
    check(input.get() == '!');
    target.m_name = "";
    check(layout.encodeObject(target, c) == std::string("\0\0\x07", 3));
    std::istringstream native(golden);
    rejects([&] { layout.readObject(native, golden.size(), target, CContext{}); });
    check(native.tellg() == std::streampos(0));
}
void stagedProfileMismatch() {
    CContext c;
    c.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    c.select(CAsset::GetStaticClassInfo(), "first");
    CReflectedRecordLayout layout(CAsset::GetStaticClassInfo(), c);
    layout.value("X", small()).value("Hidden", small()).value("Vertical", small());
    CAsset target;
    c.policy().m_prepareAssetRead = [](const CContext& options) {
        options.selectCompatibility(CBase::GetStaticClassInfo(), "shared");
    };
    std::istringstream input(std::string("\x07\x08\x09", 3));
    rejects([&] { layout.readObject(input, 3, target, c); });
    check(target.m_x == 3 && target.m_hidden == 99 && target.m_y == 4);
    check(input.tellg() == std::streampos(0));
    check(c.selectedProfile(CBase::GetStaticClassInfo()) == nullptr);
}
} // namespace
int main() try {
    exercise(false);
    exercise(true);
    stagedProfileMismatch();
    mixedStringProfile();
    CContext managed;
    managed.select(CManaged::GetStaticClassInfo(), "managed");
    rejects([&] { CReflectedRecordLayout plan(CManaged::GetStaticClassInfo(), managed); });
    rejects([&] { CReflectedRecordLayout plan(CAsset::GetStaticClassInfo(), CContext{}); });
    rejects([&] { (void)CReflectedRecordLayout::forContextualClass<CManaged>(managed); });
    rejects([&] { (void)CReflectedRecordLayout::forContextualClass<CAsset>(CContext{}); });
    std::cout << "contextual record layout tests passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
