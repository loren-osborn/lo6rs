#include <lo6rs/binary/string_dictionary.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
using binary_detail::CStringDictionary;

namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class Action> void rejects(Action action, const char* message) {
    try {
        action();
    } catch (const CError&) {
        return;
    }
    throw std::runtime_error(message);
}
// Independent construction of the standard offset directory: no production
// offset encoder is used to compute the expected bytes.
void append_little_endian(std::string& bytes, std::size_t value, unsigned width) {
    for (unsigned i = 0; i < width; ++i) {
        bytes.push_back(static_cast<char>(value & 255));
        value >>= 8;
    }
}
void check_pool(BinaryOffsetEncoding offsets, const CStreamIndexCodec& index, unsigned count_width,
                unsigned offset_width) {
    CContext limits;
    CStringDictionary writer(offsets, index);
    const std::string binary("a\0b", 3);
    check(writer.intern_string("", limits) == 0, "empty string ID");
    check(writer.intern_string("ab", limits) == 1, "second ID");
    check(writer.intern_string(binary, limits) == 2, "binary string ID");
    check(writer.intern_string("ab", limits) == 1, "duplicate string ID");
    std::string expected;
    append_little_endian(expected, 3, count_width);
    for (auto start : {0u, 0u, 2u, 5u})
        append_little_endian(expected, start, offset_width);
    expected += "ab" + binary;
    check(writer.encode_strings(limits) == expected, "string section wire layout");
    limits.max_graph_bytes = expected.size();
    check(writer.encode_strings(limits) == expected, "exact byte budget");
    CStringDictionary reader(offsets, index);
    reader.decode_strings(expected, limits);
    check(reader.snapshot() == writer.snapshot(), "ordered pool snapshot");
    check(reader.lookup_string(0).empty() && reader.lookup_string(1) == "ab" &&
              reader.lookup_string(2) == binary,
          "string pool round trip");
    rejects([&] { reader.lookup_string(3); }, "invalid string ID accepted");
    // The count prefix is part of the section, not merely directory overhead.
    --limits.max_graph_bytes;
    rejects([&] { writer.encode_strings(limits); }, "count prefix excluded from write budget");
    rejects(
        [&] {
            CStringDictionary invalid(offsets, index);
            invalid.decode_strings(expected, limits);
        },
        "count prefix excluded from read budget");
    limits = {};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        rejects(
            [&] {
                CStringDictionary invalid(offsets, index);
                invalid.decode_strings(std::string_view(expected).substr(0, i), limits);
            },
            "truncated pool accepted");
    }
    auto duplicate = expected;
    // First two strings empty, third contains the original blob.
    duplicate[count_width + 2 * offset_width] = 0;
    rejects(
        [&] {
            CStringDictionary invalid(offsets, index);
            invalid.decode_strings(duplicate, limits);
        },
        "duplicate decoded string accepted");
    limits.max_collection = 2;
    rejects(
        [&] {
            CStringDictionary invalid(offsets, index);
            invalid.decode_strings(expected, limits);
        },
        "count limit ignored");
    limits = {};
    limits.max_graph_bytes = 4; // existing pool already holds five payload bytes
    rejects([&] { writer.intern_string("new", limits); }, "narrower byte budget underflow");
    check(writer.snapshot().size() == 3, "failed insertion changed the pool");
}
} // namespace

int main() {
    try {
        for (auto offsets : {BinaryOffsetEncoding::FIXED32, BinaryOffsetEncoding::FIXED64}) {
            unsigned width = offsets == BinaryOffsetEncoding::FIXED32 ? 4 : 8;
            check_pool(offsets, *varuint_index(), 1, width);
            check_pool(offsets, *little_endian_index32(), 4, width);
        }
        std::cout << "binary string dictionary: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
