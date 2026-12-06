#include <lo6rs/stream/fields.hpp>
#include <lo6rs/stream/framed_values.hpp>

bool stream_component_roundtrip() {
    using namespace lo6rs::serialization;
    auto codec_ptr = framed_string(escaped_terminator_field(';', '\\'));
    std::stringstream bytes;
    const std::string value("a;\\b\0", 5);
    codec_ptr->write(bytes, value, CContext{}, {});
    return codec_ptr->read(bytes, CContext{}, {}) == value && bytes.rdbuf()->sgetc() == EOF;
}
