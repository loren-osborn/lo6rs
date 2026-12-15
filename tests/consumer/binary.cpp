#include <lo6rs/binary/document.hpp>

// Exercise the focused Binary include in both source and installed consumers,
// including the source consumer's independent custom format inventory.
bool binary_document_roundtrip(const lo6rs::CObject& object) {
    using namespace lo6rs::serialization;
    const auto& format = default_binary_format();
    std::stringstream stream;
    format.writeTree(stream, object);
    const auto bytes = stream.str();
    auto info = format.inspect(stream);
    if (info.m_size != bytes.size() || info.m_classes.empty() || stream.rdbuf()->sgetc() != EOF)
        return false;
    std::istringstream input(bytes);
    auto copy_ptr = format.readTreeStrict(input, {}, object.GetClassInfo());
    std::ostringstream output;
    format.writeTree(output, *copy_ptr);
    return output.str() == bytes && input.rdbuf()->sgetc() == EOF;
}
