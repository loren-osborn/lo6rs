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
} // namespace
int main() {
    try {
        testComponent();
        std::cout << "text dynamic extension passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
