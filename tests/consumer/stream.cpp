#include <lo6rs/stream/fields.hpp>
#include <lo6rs/stream/framed_values.hpp>

bool stream_component_roundtrip() {
    using namespace lo6rs::serialization;
    auto codec = framed_string(escaped_terminator_field(';', '\\'));
    std::stringstream bytes;
    const std::string value("a;\\b\0", 5);
    codec->write(bytes, value, CContext{}, {});
    return codec->read(bytes, CContext{}, {}) == value && bytes.rdbuf()->sgetc() == EOF;
}
