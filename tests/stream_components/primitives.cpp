#include "fixture.hpp"

void sections() {
    StreamSectionPlan plan(
        {{"objects", {"classes", "strings"}}, {"strings", {}}, {"classes", {"strings"}}});
    CHECK(plan.read_order() == (memory::Vector<std::size_t>{1, 2, 0}));
    CHECK(plan.finalization_order() == (memory::Vector<std::size_t>{0, 2, 1}));
    THROWS(StreamSectionPlan({{"a", {"missing"}}}));
    THROWS(StreamSectionPlan({{"a", {"b"}}, {"b", {"a"}}}));
    THROWS(StreamSectionPlan({{"a", {}}, {"a", {}}}));
    StreamDictionary<int> entries;
    CHECK(entries.append(7, 2) == 0 && entries.append(3, 2) == 1);
    CHECK(entries.find(7) == 0 && !entries.find(4));
    THROWS(entries.append(9, 2));
}
void primitive_validation() {
    auto text = StreamValueConfiguration::text();
    text.strings = length_prefixed_string(network_index32());
    THROWS(CompiledStreamValues(text, StreamDocumentKind::text, StreamPoolAvailability::absent));
    text.strings = dictionary_string();
    THROWS(CompiledStreamValues(text, StreamDocumentKind::text, StreamPoolAvailability::absent));
    text.strings = hex_text_string(length_prefixed_string(network_index32()));
    CompiledStreamValues compiled(text, StreamDocumentKind::text, StreamPoolAvailability::absent);
    StreamValueSession session(compiled);
    Context c;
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
    limits.max_string = 1;
    std::ostringstream too_long;
    THROWS(session.write_string(too_long, "ab", limits));
    std::istringstream too_long_input("\"000000026162\"");
    THROWS(session.read_string(too_long_input, limits));
    THROWS(session.write_integer(too_long, 256, {1, StreamSignedness::unsigned_value}));
    THROWS(session.write_integer(too_long, 0, {3, StreamSignedness::unsigned_value}));
}
