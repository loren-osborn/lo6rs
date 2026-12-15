#include <lo6rs/serialization/generic_values.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class Action> void rejects(Action action, const char* message_ptr) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error(message_ptr);
}

// Even if a codec writes a complete-looking token, a reported stream failure
// must not be accepted as a successful typed edit.
class CFailedStringWriter final : public CNativeTypeBase<std::string> {
public:
    void write(std::ostream& out, const void* value_ptr, const CFormat& f,
               const CContext& c) const override {
        CNativeTypeBase<std::string>::write(out, value_ptr, f, c);
        out.setstate(std::ios::failbit);
    }
};
CGenericProperty original(const TypePtr& type, const CFormat& f) {
    CGenericProperty field("Extra", parse_generic_value("\"old\"", f));
    field.m_pPromoted = memory::make_shared<CFallbackValue>(type, memory::any(std::string("old")));
    return field;
}
void exercise(const CFormat& f) {
    auto field = original(string_type(), f);
    auto previous_ptr = field.m_pPromoted;
    CContext options;
    // The value's actual encoded extent is six bytes, including delimiters.
    const memory::any replacement = std::string("abcd");
    options.limits().m_maxString = 32;
    options.limits().m_maxGraphBytes = 6;
    auto edited = edited_promoted_property(field, f, replacement, options);
    check(edited.m_pPromoted->get<std::string>() == "abcd", "exact budget rejected");
    check(edited.m_value.render() == "\"abcd\"", "wrong captured spelling");
    options.limits().m_maxGraphBytes = 5;
    rejects([&] { (void)edited_promoted_property(field, f, replacement, options); },
            "promoted edit exceeded evidence budget");
    options.limits().m_maxGraphBytes = 0;
    rejects([&] { (void)edited_promoted_property(field, f, replacement, options); },
            "zero budget accepted");
    // Escapes expand the representation beyond the native string length.
    options.limits().m_maxGraphBytes = 32;
    options.limits().m_maxString = 3;
    rejects([&] { (void)edited_promoted_property(field, f, std::string("\n"), options); },
            "escaped spelling exceeded evidence budget");
    check(field.m_pPromoted == previous_ptr && field.m_value.render() == "\"old\"" &&
              field.m_pPromoted->get<std::string>() == "old",
          "original evidence changed");
    auto failed = original(make_type<CFailedStringWriter>(), f);
    auto failed_previous_ptr = failed.m_pPromoted;
    rejects([&] { (void)edited_promoted_property(failed, f, replacement); },
            "failed codec accepted as successful edit");
    check(failed.m_pPromoted == failed_previous_ptr && failed.m_value.render() == "\"old\"",
          "failed writer altered original evidence");
}
} // namespace

int main() {
    try {
        exercise(format<CText>());
        std::cout << "promoted edit evidence contracts passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
