#include <lo6rs/color.hpp>
#include <lo6rs/serialization/text_dynamic_extension.hpp>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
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
    rejects([&] { (void)extension.read(disabled, CColor::staticClassInfo(), {}); });
    configure_dynamic_properties({{"text", string_type()}, {"int", integer_type<int>(0, 10)}});
    color.addDynamicProperty("Label", "text", std::string("Sunset"));
    color.addDynamicProperty("Level", "int", 7);
    std::ostringstream out;
    extension.write(out, color, {});
    const std::string expected = " + {\n    \"Label\" = \"text\" \"Sunset\";\n    \"Level\" = \"int\" 7;\n}";
    check(out.str() == expected, "canonical named extension grammar");
    std::istringstream in(expected + ";!");
    const auto bag = extension.read(in, CColor::staticClassInfo(), {});
    checkLabel(bag);
    check(bag.at("Level").m_value.get<int>() == 7 && in.get() == ';' && in.get() == '!',
          "extension extent and integer value");
    std::istringstream no_suffix(";!");
    check(extension.read(no_suffix, CColor::staticClassInfo(), {}).empty() && no_suffix.get() == ';',
          "leave enclosing delimiter untouched");
    std::istringstream eof;
    check(extension.read(eof, CColor::staticClassInfo(), {}).empty() && eof.good(),
          "optional EOF must not poison stream state");
    for (const std::string malformed : {
             "+", "+[", "+{", "+{\"Label\" = \"missing\" 1;}",
             "+{\"Label\" = \"text\" \"x\"; \"Label\" = \"text\" \"y\";}",
             "+{\"Red\" = \"int\" 1;}", "+{\"m_r\" = \"int\" 1;}",
             "+{\"Dynamic Properties\" = \"int\" 1;}", "+{\"\" = \"int\" 1;}",
             "+{\"Level\" = \"int\" 11;}", "+{\"Label\" = \"text\" \"x\"}"}) {
        std::istringstream bad(malformed);
        rejects([&] { (void)extension.read(bad, CColor::staticClassInfo(), {}); });
    }
    CContext limited;
    limited.m_maxCollection = 1;
    rejects([&] { std::ostringstream dest; extension.write(dest, color, limited); });
    std::istringstream excessive(expected);
    rejects([&] { (void)extension.read(excessive, CColor::staticClassInfo(), limited); });
    limited = {};
    limited.m_maxString = 4;
    rejects([&] { std::ostringstream dest; extension.write(dest, color, limited); });
    std::istringstream oversized(expected);
    rejects([&] { (void)extension.read(oversized, CColor::staticClassInfo(), limited); });
    limited = {};
    limited.m_maxDepth = 1;
    rejects([&] { std::ostringstream dest; extension.write(dest, color, limited); });
    std::istringstream shallow(expected);
    rejects([&] { (void)extension.read(shallow, CColor::staticClassInfo(), limited); });
}
CReflectedRecordLayout compactColor() {
    CReflectedRecordLayout layout(CColor::staticClassInfo());
    auto byte = record_scalar<std::uint8_t, CText>();
    layout.sequenceFields<CText>().value("m_r", byte).value("m_g", byte)
        .value("m_b", byte).value("m_a", byte);
    return layout;
}
void testLayout() {
    auto layout = compactColor();
    auto old_ptr = layout.prepare();
    layout.textDynamicExtension();
    auto plan_ptr = layout.prepare();
    check(old_ptr->metadataCoverage().m_dynamicProperties == DynamicPropertyCoverage::NONE &&
          plan_ptr->metadataCoverage().m_dynamicProperties == DynamicPropertyCoverage::TAGGED_VOCABULARY &&
          plan_ptr->metadataCoverage().m_retainedData == RetainedDataCoverage::NONE,
          "metadata coverage follows composed extension");
    rejects([&] { layout.textDynamicExtension(); });
    rejects([&] { layout.sequenceFields<CBinary>(); });
    CReflectedRecordLayout unframed(CColor::staticClassInfo());
    rejects([&] { unframed.textDynamicExtension(); });
    CColor source{1, 2, 3, 4};
    const auto plain = old_ptr->encodeObject(source);
    check(plan_ptr->encodeObject(source) == plain, "identical old bytes without metadata");
    source.addDynamicProperty("Label", "text", std::string("Sunset"));
    const auto bytes = plan_ptr->encodeObject(source);
    check(bytes == plain + " + {\n    \"Label\" = \"text\" \"Sunset\";\n}", "extension suffix golden");
    rejects([&] { (void)old_ptr->encodeObject(source); });
    CColor target{8, 7, 6, 5};
    target.addDynamicProperty("Previous", "int", 9);
    for (std::size_t size = 0; size < bytes.size(); ++size) {
        // Advertise the full extent; even a valid undecorated prefix is then truncated.
        std::istringstream truncated(bytes.substr(0, size));
        rejects([&] { plan_ptr->readObject(truncated, bytes.size(), target); });
        check(target == CColor(8, 7, 6, 5) && target.dynamicProperties().size() == 1 &&
              target.dynamicProperty("Previous").m_value.get<int>() == 9, "atomic failed read");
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
    CContext budget;
    budget.m_maxGraphBytes = bytes.size() - 1;
    rejects([&] { (void)plan_ptr->encodeObject(source, budget); });
    source.replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { (void)plan_ptr->encodeObject(source); });
}
} // namespace
int main() {
    try {
        testComponent();
        testLayout();
        std::cout << "text dynamic extension passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
