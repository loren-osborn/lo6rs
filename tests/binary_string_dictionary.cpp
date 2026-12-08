#include <lo6rs/binary/string_dictionary.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
using binary_detail::CStringDictionary;

namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class Action> void rejects(Action action, const char* message_ptr) {
    try {
        action();
    } catch (const CError&) {
        return;
    }
    throw std::runtime_error(message_ptr);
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
    check(writer.internString("", limits) == 0, "empty string ID");
    check(writer.internString("ab", limits) == 1, "second ID");
    check(writer.internString(binary, limits) == 2, "binary string ID");
    check(writer.internString("ab", limits) == 1, "duplicate string ID");
    std::string expected;
    append_little_endian(expected, 3, count_width);
    for (auto start : {0u, 0u, 2u, 5u})
        append_little_endian(expected, start, offset_width);
    expected += "ab" + binary;
    check(writer.encodeStrings(limits) == expected, "string section wire layout");
    limits.m_maxGraphBytes = expected.size();
    check(writer.encodeStrings(limits) == expected, "exact byte budget");
    CStringDictionary reader(offsets, index);
    reader.decodeStrings(expected, limits);
    check(reader.snapshot() == writer.snapshot(), "ordered pool snapshot");
    check(reader.lookupString(0).empty() && reader.lookupString(1) == "ab" &&
              reader.lookupString(2) == binary,
          "string pool round trip");
    rejects([&] { reader.lookupString(3); }, "invalid string ID accepted");
    // The count prefix is part of the section, not merely directory overhead.
    --limits.m_maxGraphBytes;
    rejects([&] { writer.encodeStrings(limits); }, "count prefix excluded from write budget");
    rejects(
        [&] {
            CStringDictionary invalid(offsets, index);
            invalid.decodeStrings(expected, limits);
        },
        "count prefix excluded from read budget");
    limits = {};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        rejects(
            [&] {
                CStringDictionary invalid(offsets, index);
                invalid.decodeStrings(std::string_view(expected).substr(0, i), limits);
            },
            "truncated pool accepted");
    }
    auto duplicate = expected;
    // First two strings empty, third contains the original blob.
    duplicate[count_width + 2 * offset_width] = 0;
    rejects(
        [&] {
            CStringDictionary invalid(offsets, index);
            invalid.decodeStrings(duplicate, limits);
        },
        "duplicate decoded string accepted");
    limits.m_maxCollection = 2;
    rejects(
        [&] {
            CStringDictionary invalid(offsets, index);
            invalid.decodeStrings(expected, limits);
        },
        "count limit ignored");
    limits = {};
    limits.m_maxGraphBytes = 4; // existing pool already holds five payload bytes
    rejects([&] { writer.internString("new", limits); }, "narrower byte budget underflow");
    check(writer.snapshot().size() == 3, "failed insertion changed the pool");
}
void check_fixed_pool() {
    CContext limits;
    CStringDictionary pool(BinaryOffsetEncoding::FIXED32, *varuint_index());
    const std::string binary("a\0b", 3);
    const memory::Vector<std::string> entries{"second", "", binary, "first"};
    rejects([&] { pool.installFixed({"duplicate", "duplicate"}, limits); },
            "duplicate external entries accepted");
    check(pool.snapshot().empty(), "failed installation changed pool");
    auto small = limits;
    small.m_maxCollection = 3;
    rejects([&] { pool.installFixed(entries, small); }, "external count limit ignored");
    small = limits;
    small.m_maxGraphBytes = 2;
    rejects([&] { pool.installFixed(entries, small); }, "external byte limit ignored");
    small = limits;
    small.m_maxString = 2;
    rejects([&] { pool.installFixed(entries, small); }, "external entry limit ignored");
    pool.installFixed(entries, limits);
    check(pool.snapshot() == entries, "fixed pool changed entry order");
    check(pool.internString("first", limits) == 3 && pool.internString(binary, limits) == 2,
          "fixed pool did not retain IDs");
    rejects([&] { pool.internString("missing", limits); }, "fixed pool grew");
    rejects([&] { pool.installFixed({}, limits); }, "fixed pool replaced");
    check(pool.snapshot() == entries, "failed fixed operation changed pool");
    CStringDictionary empty(BinaryOffsetEncoding::FIXED32, *varuint_index());
    empty.installFixed({}, limits);
    rejects([&] { empty.internString("", limits); }, "empty fixed pool grew");
}
} // namespace

int main() {
    try {
        for (auto offsets : {BinaryOffsetEncoding::FIXED32, BinaryOffsetEncoding::FIXED64}) {
            unsigned width = offsets == BinaryOffsetEncoding::FIXED32 ? 4 : 8;
            check_pool(offsets, *varuint_index(), 1, width);
            check_pool(offsets, *little_endian_index32(), 4, width);
        }
        check_fixed_pool();
        std::cout << "binary string dictionary: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
