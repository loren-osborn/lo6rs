#include <lo6rs/binary/document.hpp>
#include <iostream>
#include <iterator>

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace {
struct CRecord : CObject {
    int m_value = 42;
    LO6RS_DECLARE_CLASS(CRecord, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CRecord, "Record", "Record")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_END_CLASS()
class CNonseekable : public std::streambuf {
    std::string m_bytes;

public:
    explicit CNonseekable(std::string bytes) : m_bytes(std::move(bytes)) {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }
};
void patch_offset(std::string& bytes, std::size_t pos, std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i)
        bytes.at(pos + i) = static_cast<char>(value >> (8 * i));
}
void reject_before_payload(const CCompiledBinaryFormat& format, const std::string& bytes) {
    CNonseekable buffer(bytes + "tail");
    std::istream in(&buffer);
    bool rejected_bool = false;
    try {
        (void)format.inspect(in);
    } catch (const CError&) {
        rejected_bool = true;
    }
    if (!rejected_bool)
        throw std::runtime_error("invalid section directory accepted");
    std::string unread{std::istreambuf_iterator<char>(in), {}};
    if (unread != bytes.substr(44) + "tail")
        throw std::runtime_error("invalid section directory consumed payload bytes");
}
} // namespace

int main() {
    try {
        CRecord record;
        auto config = CBinaryConfiguration::packed();
        config.m_magic = "SECT";
        CCompiledBinaryFormat external(config);
        auto bytes = external.encodeObject(record);
        // The strings slot is disabled. A nonzero offset is invalid, even
        // if it points to the beginning of an otherwise valid object body.
        patch_offset(bytes, 12, 44);
        reject_before_payload(external, bytes);
        const auto& dictionary = default_binary_format();
        bytes = dictionary.encodeObject(record);
        // The last section extends beyond the document; the header is enough
        // to reject it without consuming the earlier string section.
        patch_offset(bytes, 28, bytes.size() + 1);
        reject_before_payload(dictionary, bytes);
        std::cout << "binary section directory: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
