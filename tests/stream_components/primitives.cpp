#include "fixture.hpp"

void sections() {
    CStreamSectionPlan plan(
        {{"objects", {"classes", "strings"}}, {"strings", {}}, {"classes", {"strings"}}});
    CHECK(plan.readOrder() == (memory::Vector<std::size_t>{1, 2, 0}));
    CHECK(plan.finalizationOrder() == (memory::Vector<std::size_t>{0, 2, 1}));
    THROWS(CStreamSectionPlan({{"a", {"missing"}}}));
    THROWS(CStreamSectionPlan({{"a", {"b"}}, {"b", {"a"}}}));
    THROWS(CStreamSectionPlan({{"a", {}}, {"a", {}}}));
    CStreamDictionary<int> entries;
    CHECK(entries.append(7, 2) == 0 && entries.append(3, 2) == 1);
    CHECK(entries.find(7) == 0 && !entries.find(4));
    THROWS(entries.append(9, 2));
}
void primitive_validation() {
    for (std::size_t length : {0u, 1u, 4096u, 4097u, 8193u}) {
        std::istringstream payload(std::string(length, 'x') + "tail");
        stream_detail::skip_payload(payload, length);
        CHECK(payload.peek() == 't');
    }
    std::istringstream short_payload(std::string(4096, 'x'));
    THROWS(stream_detail::skip_payload(short_payload, 4097));
    for (unsigned value = 0; value <= 255; ++value) {
        std::stringstream bytes;
        lo6rs::serialization::detail::fixed_write(bytes, static_cast<std::uint8_t>(value));
        CHECK(bytes.str() == std::string(1, static_cast<char>(value)));
        CHECK(lo6rs::serialization::detail::fixed_read<std::uint8_t>(bytes) == value);
    }
    auto text = CStreamValueConfiguration::text();
    text.m_pStrings = length_prefixed_string(network_index32());
    THROWS(CCompiledStreamValues(text, StreamDocumentKind::TEXT, StreamPoolAvailability::ABSENT));
    text.m_pStrings = dictionary_string();
    THROWS(CCompiledStreamValues(text, StreamDocumentKind::TEXT, StreamPoolAvailability::ABSENT));
    text.m_pStrings = hex_text_string(length_prefixed_string(network_index32()));
    CCompiledStreamValues compiled(text, StreamDocumentKind::TEXT, StreamPoolAvailability::ABSENT);
    CStreamValueSession session(compiled);
    CContext c;
    std::stringstream out;
    session.write_string(out, "a", c);
    CHECK(out.str() == "\"0000000161\"");
    CHECK(session.read_string(out, c) == "a");
    std::istringstream bad("\"000000016161\"");
    THROWS(session.read_string(bad, c));
    std::istringstream invalid("\"0g\"");
    THROWS(session.read_string(invalid, c));
    auto n = network_index32();
    std::stringstream index;
    n->write(index, 0x01020304);
    CHECK(index.str() == std::string("\x01\x02\x03\x04", 4));
    CHECK(n->read(index) == 0x01020304);
    std::istringstream truncated("\x01\x02");
    THROWS(n->read(truncated));
    std::stringstream indices;
    decimal_index()->write(indices, 12);
    decimal_index()->write(indices, 34);
    CHECK(indices.str() == "12;34;");
    CHECK(decimal_index()->read(indices) == 12 && decimal_index()->read(indices) == 34);
    auto limits = c;
    limits.m_maxString = 1;
    std::ostringstream too_long;
    THROWS(session.write_string(too_long, "ab", limits));
    std::istringstream too_long_input("\"000000026162\"");
    THROWS(session.read_string(too_long_input, limits));
    THROWS(session.writeInteger(too_long, 256, {1, StreamSignedness::UNSIGNED_VALUE}));
    THROWS(session.writeInteger(too_long, 0, {3, StreamSignedness::UNSIGNED_VALUE}));
}
