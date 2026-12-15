#include <lo6rs/color.hpp>
#include <lo6rs/serialization/text_dynamic_extension.hpp>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
struct CManagedPair : CObject {
    int m_first = 1, m_second = 2;
    bool m_bDistort = false;
    LO6RS_DECLARE_CLASS(CManagedPair, CObject);
};
LO6RS_BEGIN_CLASS(CManagedPair, "Managed pair")
LO6RS_PROPERTY(m_first, "First", integer_type<int>());
builder_ptr->addManagedProperty(CName{"m_second", "Second"}, &Lo6rsSelf::m_second,
                                integer_type<int>(), [](auto& object, const int& value) {
                                    object.m_second = value;
                                    if (object.m_bDistort && value == 9)
                                        object.m_first = 10;
                                });
LO6RS_END_CLASS()
class CNonseekableInput final : public std::streambuf {
public:
    explicit CNonseekableInput(std::string& bytes) {
        setg(bytes.data(), bytes.data(), bytes.data() + bytes.size());
    }
};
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
    throw std::runtime_error("expected extension error");
}
void checkLabel(const CDynamicPropertyBag& bag) {
    const auto& label = bag.at("Label");
    check(label.m_tag == "text" && label.m_value.get<std::string>() == "Sunset",
          "typed label round trip");
}
void testComponent() {
    CColor color{1, 2, 3, 4};
    CTextDynamicExtension extension;
    std::ostringstream empty;
    extension.write(empty, color, {});
    check(empty.str().empty(), "absent extension emits nothing");
    std::istringstream disabled(" + {}");
    rejects([&] { (void)extension.read(disabled, CColor::GetStaticClassInfo(), {}); });
    configure_dynamic_properties(
        {{"text", string_type()}, {"int", integer_type<int>(0, 10)}, {"other tag", string_type()}});
    color.addDynamicProperty("Label", "text", std::string("Sunset"));
    color.addDynamicProperty("Level", "int", 7);
    std::ostringstream out;
    extension.write(out, color, {});
    const std::string expected =
        " + {\n    \"Label\" = \"text\" \"Sunset\";\n    \"Level\" = \"int\" 7;\n}";
    check(out.str() == expected, "canonical named extension grammar");
    std::istringstream in(expected + ";!");
    const auto bag = extension.read(in, CColor::GetStaticClassInfo(), {});
    checkLabel(bag);
    check(bag.at("Level").m_value.get<int>() == 7 && in.get() == ';' && in.get() == '!',
          "extension extent and integer value");
    std::istringstream no_suffix(";!");
    check(extension.read(no_suffix, CColor::GetStaticClassInfo(), {}).empty() &&
              no_suffix.get() == ';',
          "leave enclosing delimiter untouched");
    std::istringstream eof;
    check(extension.read(eof, CColor::GetStaticClassInfo(), {}).empty() && eof.good(),
          "optional EOF must not poison stream state");
    for (const std::string malformed :
         {"+", "+[", "+{", "+{\"Label\" = \"missing\" 1;}",
          "+{\"Label\" = \"text\" \"x\"; \"Label\" = \"text\" \"y\";}", "+{\"Red\" = \"int\" 1;}",
          "+{\"m_r\" = \"int\" 1;}", "+{\"Dynamic Properties\" = \"int\" 1;}",
          "+{\"\" = \"int\" 1;}", "+{\"Level\" = \"int\" 11;}", "+{\"Label\" = \"text\" \"x\"}"}) {
        std::istringstream bad(malformed);
        rejects([&] { (void)extension.read(bad, CColor::GetStaticClassInfo(), {}); });
    }
    CContext limited;
    limited.limits().m_maxCollection = 1;
    rejects([&] {
        std::ostringstream dest;
        extension.write(dest, color, limited);
    });
    std::istringstream excessive(expected);
    rejects([&] { (void)extension.read(excessive, CColor::GetStaticClassInfo(), limited); });
    limited = {};
    limited.limits().m_maxString = 4;
    rejects([&] {
        std::ostringstream dest;
        extension.write(dest, color, limited);
    });
    std::istringstream oversized(expected);
    rejects([&] { (void)extension.read(oversized, CColor::GetStaticClassInfo(), limited); });
    limited = {};
    limited.limits().m_maxDepth = 1;
    rejects([&] {
        std::ostringstream dest;
        extension.write(dest, color, limited);
    });
    std::istringstream shallow(expected);
    rejects([&] { (void)extension.read(shallow, CColor::GetStaticClassInfo(), limited); });
}
CReflectedRecordLayout compactColor() {
    CReflectedRecordLayout layout(CColor::GetStaticClassInfo());
    auto byte = record_scalar<std::uint8_t, CText>();
    layout.sequenceFields<CText>()
        .value("m_r", byte)
        .value("m_g", byte)
        .value("m_b", byte)
        .value("m_a", byte);
    return layout;
}
void testCallSyntax() {
    CColor source{1, 2, 3, 4};
    source.addDynamicProperty("Label", "text", std::string("Sunset"));
    source.addDynamicProperty("Level", "int", 7);
    source.addDynamicProperty("Other", "other tag", std::string("quoted)"));
    auto scalar = record_scalar<std::uint8_t, CText>();
    CReflectedRecordLayout layout(CColor::GetStaticClassInfo());
    layout.textDelimitedFields('(', ')', ',')
        .value("m_r", scalar)
        .value("m_g", scalar)
        .value("m_b", scalar)
        .value("m_a", scalar)
        .textDynamicExtension(TextDynamicValueSyntax::TYPE_CALL);
    const auto bytes = layout.encodeObject(source);
    const std::string expected =
        "(1, 2, 3, 4) + {\n    \"Label\" = text(\"Sunset\");\n"
        "    \"Level\" = int(7);\n    \"Other\" = \"other tag\"(\"quoted)\");\n}";
    check(bytes == expected, "typed call golden");
    CColor target;
    std::istringstream in(bytes + "!");
    layout.readObject(in, bytes.size(), target);
    check(target == source && in.get() == '!', "typed call round trip");
    checkLabel(target.dynamicSnapshot());
    check(target.dynamicProperty("Level").m_value.get<int>() == 7 &&
              target.dynamicProperty("Other").m_value.get<std::string>() == "quoted)",
          "call values");
    for (const std::string malformed :
         {"(1,2,3,4)+{\"Level\"=int(11);}", "(1,2,3,4)+{\"Label\"=text(\"Sunset\";}",
          "(1,2,3,4)+{\"Level\"=missing(1);}", "(1,2,3,4)+{\"Level\"=\"int\" 7;}",
          "(1,2,3,4)+{\"Level\"=int(7);\"Level\"=int(8);}"}) {
        std::istringstream invalid(malformed);
        rejects([&] { layout.readObject(invalid, malformed.size(), target); });
        check(target == source && target.dynamicProperties().size() == 3, "bad call rollback");
    }
    check(layout.encodeObject(CColor{1, 2, 3, 4}) == "(1, 2, 3, 4)", "empty call suffix");
    rejects([&] { layout.sequenceFields<CBinary>(); });
    rejects([&] { layout.textDelimitedFields('(', ')', '+'); });
}
void testLayout() {
    auto layout = compactColor();
    auto old_ptr = layout.prepare();
    layout.textDynamicExtension();
    auto plan_ptr = layout.prepare();
    check(old_ptr->metadataCoverage().m_dynamicProperties == DynamicPropertyCoverage::NONE &&
              plan_ptr->metadataCoverage().m_dynamicProperties ==
                  DynamicPropertyCoverage::TAGGED_VOCABULARY &&
              plan_ptr->metadataCoverage().m_retainedData == RetainedDataCoverage::NONE,
          "metadata coverage follows composed extension");
    rejects([&] { layout.textDynamicExtension(); });
    rejects([&] { layout.sequenceFields<CBinary>(); });
    CReflectedRecordLayout unframed(CColor::GetStaticClassInfo());
    rejects([&] { unframed.textDynamicExtension(); });
    CColor source{1, 2, 3, 4};
    const auto plain = old_ptr->encodeObject(source);
    check(plan_ptr->encodeObject(source) == plain, "identical old bytes without metadata");
    source.addDynamicProperty("Label", "text", std::string("Sunset"));
    const auto bytes = plan_ptr->encodeObject(source);
    check(bytes == plain + " + {\n    \"Label\" = \"text\" \"Sunset\";\n}",
          "extension suffix golden");
    rejects([&] { (void)old_ptr->encodeObject(source); });
    CColor target{8, 7, 6, 5};
    target.addDynamicProperty("Previous", "int", 9);
    for (std::size_t size = 0; size < bytes.size(); ++size) {
        // Advertise the full extent; even a valid undecorated prefix is then truncated.
        std::istringstream truncated(bytes.substr(0, size));
        rejects([&] { plan_ptr->readObject(truncated, bytes.size(), target); });
        check(target == CColor(8, 7, 6, 5) && target.dynamicProperties().size() == 1 &&
                  target.dynamicProperty("Previous").m_value.get<int>() == 9,
              "atomic failed read");
    }
    std::istringstream bad(plain + " + {\"Red\" = \"int\" 1;}");
    rejects([&] { plan_ptr->readObject(bad, bad.str().size(), target); });
    check(target == CColor(8, 7, 6, 5) && target.dynamicProperties().size() == 1,
          "collision must not publish fields");
    std::istringstream in(bytes + "!");
    plan_ptr->readObject(in, bytes.size(), target);
    check(target == source && in.get() == '!' && target.dynamicProperties().size() == 1,
          "complete decorated replacement");
    checkLabel(target.dynamicSnapshot());
    std::istringstream absent(plain + "!");
    plan_ptr->readObject(absent, plain.size(), target);
    check(target == source && target.dynamicProperties().empty() && absent.get() == '!',
          "absent extension explicitly represents an empty bag");
    auto consecutive = plain + bytes + "!";
    CNonseekableInput buffer(consecutive);
    std::istream stream(&buffer);
    plan_ptr->readObject(stream, plain.size(), target);
    check(target.dynamicProperties().empty(), "first consecutive plain body");
    plan_ptr->readObject(stream, bytes.size(), target);
    checkLabel(target.dynamicSnapshot());
    check(stream.get() == '!', "nonseekable consecutive decorated body");
    std::istringstream doubled(bytes + " + {}");
    rejects([&] { plan_ptr->readObject(doubled, doubled.str().size(), target); });
    checkLabel(target.dynamicSnapshot());
    CContext budget;
    budget.limits().m_maxGraphBytes = bytes.size() - 1;
    rejects([&] { (void)plan_ptr->encodeObject(source, budget); });
    source.replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { (void)plan_ptr->encodeObject(source); });
}
void testManagedRollback() {
    CReflectedRecordLayout layout(CManagedPair::GetStaticClassInfo());
    auto number = record_scalar<int, CText>();
    layout.sequenceFields<CText>()
        .value("m_first", number)
        .value("m_second", number)
        .textDynamicExtension()
        .checkValues([](const auto& values) {
            if (values.template get<int>("m_first") >= values.template get<int>("m_second"))
                throw CLegacyException("pair order violated");
        });
    CManagedPair source;
    source.m_first = 8;
    source.m_second = 9;
    source.addDynamicProperty("Label", "text", std::string("Sunset"));
    auto bytes = layout.encodeObject(source);
    CManagedPair target;
    target.m_bDistort = true;
    target.addDynamicProperty("Previous", "int", 3);
    std::istringstream distorted(bytes);
    rejects([&] { layout.readObject(distorted, bytes.size(), target); });
    check(target.m_first == 1 && target.m_second == 2 && target.dynamicProperties().size() == 1 &&
              target.dynamicProperty("Previous").m_value.get<int>() == 3,
          "post-setter rejection must restore primary and dynamic state");
    target.m_bDistort = false;
    std::istringstream valid(bytes);
    layout.readObject(valid, bytes.size(), target);
    check(target.m_first == 8 && target.m_second == 9, "valid managed read");
    checkLabel(target.dynamicSnapshot());
}
} // namespace
int main() {
    try {
        testComponent();
        testLayout();
        testCallSyntax();
        testManagedRollback();
        std::cout << "text dynamic extension passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
