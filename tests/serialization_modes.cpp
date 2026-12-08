#include <lo6rs/serialization/modes.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const CError&) {                                                                  \
            caught = true;                                                                         \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught);                                                                  \
    } while (false)
struct CModeFixture : CObject {
    int m_value = 42;
    LO6RS_DECLARE_CLASS(CModeFixture, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CModeFixture, "ModeFixture", "ModeFixture")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_END_CLASS()
enum ApplicationModes : unsigned int { SAVE_GAME = 17, COMPACT = 18 };
enum OtherModes : unsigned int { COLLISION = 17 };
static void registration() {
    CSerializationRegistry registry;
    CModeFixture object;
    for (auto mode : {DefaultSerializationTypes::TEXT, DefaultSerializationTypes::BINARY,
                      DefaultSerializationTypes::WIRE}) {
        const auto plan_ptr = registry.lookup(mode);
        const auto& expected = mode == DefaultSerializationTypes::TEXT ? default_stream_text()
                               : mode == DefaultSerializationTypes::BINARY ? default_stream_binary()
                                                                          : default_stream_wire();
        const auto bytes = plan_ptr->encodeObject(object);
        LO6RS_TEST_CHECK(bytes == expected.encodeObject(object));
        CModeFixture restored;
        restored.m_value = 0;
        std::istringstream in(bytes);
        plan_ptr->readObject(in, bytes.size(), restored);
        LO6RS_TEST_CHECK(restored.m_value == object.m_value);
    }
    LO6RS_TEST_THROWS(registry.lookup(SAVE_GAME));
    LO6RS_TEST_THROWS(registry.replaceMode(SAVE_GAME, CDocumentConfiguration::wire()));
    registry.registerMode(SAVE_GAME, CDocumentConfiguration::packed());
    LO6RS_TEST_THROWS(registry.registerMode(COLLISION, CDocumentConfiguration::wire()));
    LO6RS_TEST_THROWS(registry.registerMode(DefaultSerializationTypes::TEXT,
                                            CDocumentConfiguration::wire()));
    const auto old_ptr = registry.lookup(SAVE_GAME);
    auto invalid = CStreamConfiguration::native(StreamGrammar::WIRE);
    invalid.m_grammar = static_cast<StreamGrammar>(99);
    LO6RS_TEST_THROWS(registry.registerMode(COMPACT, CDocumentConfiguration{invalid}));
    LO6RS_TEST_THROWS(registry.lookup(COMPACT));
    LO6RS_TEST_THROWS(registry.replaceMode(SAVE_GAME, CDocumentConfiguration{invalid}));
    LO6RS_TEST_CHECK(registry.lookup(SAVE_GAME) == old_ptr);
    registry.replaceMode(SAVE_GAME, CDocumentConfiguration::text());
    LO6RS_TEST_CHECK(registry.lookup(SAVE_GAME) != old_ptr);
    LO6RS_TEST_CHECK(old_ptr->encodeObject(object) ==
                     CCompiledDocumentFormat(CDocumentConfiguration::packed()).encodeObject(object));
    CSerializationRegistry independent;
    LO6RS_TEST_THROWS(independent.lookup(SAVE_GAME));
    registry.replaceMode(DefaultSerializationTypes::TEXT, CDocumentConfiguration::wire());
    LO6RS_TEST_CHECK(registry.lookup(DefaultSerializationTypes::TEXT)->encodeObject(object) ==
                     default_stream_wire().encodeObject(object));
    LO6RS_TEST_CHECK(independent.lookup(DefaultSerializationTypes::TEXT)->encodeObject(object) ==
                     default_stream_text().encodeObject(object));
}
int main() {
    try {
        registration();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
