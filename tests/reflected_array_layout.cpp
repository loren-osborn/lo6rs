#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/reflection/array.hpp>
#include <lo6rs/stream/record_blob.hpp>
#include <iostream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition_bool, std::source_location where = std::source_location::current()) {
    if (!condition_bool)
        throw std::runtime_error("array layout check failed at " + std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected array layout rejection");
}
struct CChannels : CObject {
    using Channels = std::array<std::string, 3>;
    std::uint16_t m_rows = 1;
    Channels m_payloads;
    Channels m_indices;
    unsigned int m_assignments = 0;
    bool m_bReject = false;
    LO6RS_DECLARE_CLASS(CChannels, CObject);
};
LO6RS_BEGIN_CLASS(CChannels, "Channels")
LO6RS_PROPERTY(m_rows, "Rows", integer_type<std::uint16_t>(1, 8));
LO6RS_PROPERTY(m_payloads, "Payloads", array_type<std::string, 3>(string_type()));
builder_ptr->addManagedProperty(
    CName{"m_indices", "Indices"}, &Lo6rsSelf::m_indices,
    array_type<std::string, 3>(string_type()),
    [](CChannels& object, const CChannels::Channels& values) {
        if (object.m_bReject && values[0] == "ab")
            throw CError("indices rejected");
        object.m_indices = values;
        ++object.m_assignments;
    });
LO6RS_PROPERTY_CONSTRAINT(m_payloads, [](const CChannels::Channels& values) {
    if (values[0] == "!")
        throw CError("invalid channel payload");
});
LO6RS_END_CLASS()

CReflectedRecordLayout makeLayout() {
    CReflectedRecordLayout layout(CChannels::staticClassInfo());
    const auto codec_ptr = little_endian_integer();
    CStreamRecordLocal<std::uint16_t> rows;
    std::array<CStreamRecordLocal<std::uint8_t>, 3> lengths;
    layout.local("row-count", rows, record_integer<std::uint16_t>(codec_ptr),
                 [](const CReflectedRecordLayout::CValues& values) {
                     return values.get<std::uint16_t>("m_rows");
                 });
    for (std::size_t i = 0; i < lengths.size(); ++i) {
        layout.local("length-" + std::to_string(i), lengths[i],
                     record_integer<std::uint8_t>(codec_ptr),
                     [i](const CReflectedRecordLayout::CValues& values) -> std::uint8_t {
                         const auto size = values.get<CChannels::Channels>("m_payloads")[i].size();
                         if (size > 8)
                             throw CError("payload length exceeds format limit");
                         return static_cast<std::uint8_t>(size);
                     });
    }
    for (std::size_t i = 0; i < lengths.size(); ++i) {
        layout.arrayElementFrom<std::string, 3>(
            "m_payloads", i, std::tuple{lengths[i]},
            [](const std::uint8_t& length) { return record_bytes<>(length); });
        layout.arrayElementFrom<std::string, 3>(
            "m_indices", i, std::tuple{lengths[i], rows},
            [](const std::uint8_t& length, const std::uint16_t& row_count) {
                if (length > 8 || row_count < 1 || row_count > 8)
                    throw CError("invalid dependent extent");
                return record_bytes<>(length ? std::size_t(row_count) : 0);
            });
    }
    layout.value("m_rows", record_integer<std::uint16_t>(codec_ptr));
    return layout;
}
void testInterleaving() {
    auto layout = makeLayout();
    auto prepared_ptr = layout.prepare();
    CChannels source, target;
    source.m_rows = 2;
    source.m_payloads = {"X", "", "YZ"};
    source.m_indices = {"ab", "", "cd"};
    target.m_rows = 3;
    target.m_payloads = {"old", "data", "values"};
    target.m_indices = {"123", "456", "789"};
    const std::string golden("\x02\x00\x01\x00\x02XabYZcd\x02\x00", 14);
    check(prepared_ptr->encodeObject(source) == golden);
    // A dynamic physical dependency is executable, not stable dictionary evidence.
    check(!prepared_ptr->binaryDescription());
    auto unchanged = [&] {
        check(target.m_rows == 3 && target.m_payloads == CChannels::Channels{"old", "data", "values"} &&
              target.m_indices == CChannels::Channels{"123", "456", "789"});
    };
    for (std::size_t n = 0; n < golden.size(); ++n) {
        std::istringstream input(golden.substr(0, n));
        rejects([&] { prepared_ptr->readObject(input, golden.size(), target); });
        unchanged();
        check(target.m_assignments == 0);
    }
    auto invalid = golden;
    invalid[5] = '!';
    std::istringstream bad(invalid);
    rejects([&] { prepared_ptr->readObject(bad, invalid.size(), target); });
    unchanged();
    check(target.m_assignments == 0);
    target.m_bReject = true;
    std::istringstream rejected(golden);
    rejects([&] { prepared_ptr->readObject(rejected, golden.size(), target); });
    unchanged();
    target.m_bReject = false;
    CContext limited;
    limited.m_maxCollection = 2;
    rejects([&] { (void)prepared_ptr->encodeObject(source, limited); });
    std::istringstream too_many(golden);
    rejects([&] { prepared_ptr->readObject(too_many, golden.size(), target, limited); });
    unchanged();
    std::istringstream input(golden + "!");
    prepared_ptr->readObject(input, golden.size(), target);
    check(target.m_rows == source.m_rows && target.m_payloads == source.m_payloads &&
          target.m_indices == source.m_indices && input.get() == '!');
    source.m_indices[1] = "not permitted";
    rejects([&] { (void)prepared_ptr->encodeObject(source); });
}
void testBindings() {
    CReflectedRecordLayout layout(CChannels::staticClassInfo());
    const auto raw = record_bytes<>(1);
    auto codec = record_array<3>(raw);
    rejects([&] { layout.arrayElement<std::string, 3>("m_payloads", 3, raw); });
    rejects([&] { layout.arrayElement<std::string, 2>("m_payloads", 0, raw); });
    rejects([&] { layout.arrayElement<std::string, 3>("m_rows", 0, raw); });
    CStreamRecordLocal<std::uint8_t> absent;
    rejects([&] {
        layout.arrayElementFrom<std::string, 3>(
            "m_payloads", 0, std::tuple{absent},
            [](const std::uint8_t& n) { return record_bytes<>(n); });
    });
    layout.arrayElement<std::string, 3>("m_payloads", 2, raw);
    rejects([&] { layout.arrayElement<std::string, 3>("m_payloads", 2, raw); });
    rejects([&] { layout.value("m_payloads", codec); });
    layout.value("m_indices", codec);
    rejects([&] { layout.arrayElement<std::string, 3>("m_indices", 0, raw); });
    layout.value("m_rows", record_integer<std::uint16_t>(little_endian_integer()));
    rejects([&] { (void)layout.prepare(); });
    layout.arrayElement<std::string, 3>("m_payloads", 0, raw)
        .arrayElement<std::string, 3>("m_payloads", 1, raw);
    CChannels source, target;
    source.m_rows = 1;
    source.m_payloads = {"A", "B", "C"};
    source.m_indices = {"D", "E", "F"};
    auto prepared_ptr = layout.prepare();
    const std::string bytes("CDEF\x01\x00" "AB", 8);
    check(prepared_ptr->encodeObject(source) == bytes);
    std::istringstream input(bytes);
    prepared_ptr->readObject(input, bytes.size(), target);
    check(target.m_payloads == source.m_payloads && target.m_indices == source.m_indices);
}
} // namespace
int main() {
    try {
        testInterleaving();
        testBindings();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
