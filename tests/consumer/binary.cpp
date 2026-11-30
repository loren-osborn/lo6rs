#include <lo6rs/binary/document.hpp>

// Exercise the focused Binary include in both source and installed consumers,
// including the source consumer's independent custom format inventory.
bool binary_document_roundtrip(const lo6rs::CObject& object) {
    using namespace lo6rs::serialization;
    const auto& format = default_binary_format();
    std::stringstream stream;
    format.write_tree(stream, object);
    const auto bytes = stream.str();
    auto info = format.inspect(stream);
    if (info.size != bytes.size() || info.classes.empty() || stream.rdbuf()->sgetc() != EOF)
        return false;
    std::istringstream input(bytes);
    auto copy = format.read_tree_strict(input, {}, object.class_info());
    std::ostringstream output;
    format.write_tree(output, *copy);
    return output.str() == bytes && input.rdbuf()->sgetc() == EOF;
}
