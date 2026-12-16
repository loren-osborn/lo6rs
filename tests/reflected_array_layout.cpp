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
builder_ptr->addManagedProperty(CName{"m_indices", "Indices"}, &Lo6rsSelf::m_indices,
                                array_type<std::string, 3>(string_type()),
                                [](CChannels& object, const CChannels::Channels& values) {
                                    if (object.m_bReject && values[0] == "ab")
                                        throw CLegacyException("indices rejected");
                                    object.m_indices = values;
                                    ++object.m_assignments;
                                });
LO6RS_PROPERTY_CONSTRAINT(m_payloads, [](const CChannels::Channels& values) {
    if (values[0] == "!")
        throw CLegacyException("invalid channel payload");
});
LO6RS_END_CLASS()

struct CArrayOnly : CObject {
    std::array<std::uint8_t, 3> m_values{};
    LO6RS_DECLARE_CLASS(CArrayOnly, CObject);
};
LO6RS_BEGIN_CLASS(CArrayOnly, "Array only")
LO6RS_PROPERTY(m_values, "Values", array_type<std::uint8_t, 3>(integer_type<std::uint8_t>()));
LO6RS_END_CLASS()

void testArrayLimitAndEvidence() {
    const auto scalar = record_scalar<std::uint8_t, CBinary>();
    CReflectedRecordLayout split(CArrayOnly::GetStaticClassInfo());
    check(split.tryArrayElement<std::uint8_t, 3>("m_values", 3, scalar).encounteredError());
    check(split.tryArrayElement<std::uint8_t, 2>("m_values", 0, scalar).encounteredError());
    check(split.tryArrayElement<std::uint8_t, 3>("m_values", 2, scalar).hasValue());
    check(split.tryArrayElement<std::uint8_t, 3>("m_values", 2, scalar).encounteredError());
    check(split.tryArrayElement<std::uint8_t, 3>("m_values", 0, scalar).hasValue());
    check(split.tryArrayElement<std::uint8_t, 3>("m_values", 1, scalar).hasValue());
    CReflectedRecordLayout other(CArrayOnly::GetStaticClassInfo());
    other.arrayElement<std::uint8_t, 3>("m_values", 0, scalar)
        .arrayElement<std::uint8_t, 3>("m_values", 1, scalar)
        .arrayElement<std::uint8_t, 3>("m_values", 2, scalar);
    CReflectedRecordLayout whole(CArrayOnly::GetStaticClassInfo());
    whole.value("m_values", record_array<3>(scalar));
    check(split.binaryDescription() && other.binaryDescription() && whole.binaryDescription());
    check(split.binaryDescription() != other.binaryDescription());
    CArrayOnly source, target;
    source.m_values = {1, 2, 3};
    target.m_values = {4, 5, 6};
    const std::string golden("\x03\x01\x02", 3);
    check(split.encodeObject(source) == golden);
    check(whole.encodeObject(source) == std::string("\x01\x02\x03", 3));
    CContext context;
    context.limits().m_maxCollection = 2; // Only one property, but three array elements.
    for (const auto* plan_ptr : {&split, &whole}) {
        rejects([&] { (void)plan_ptr->encodeObject(source, context); });
        std::istringstream input(golden);
        rejects([&] { plan_ptr->readObject(input, golden.size(), target, context); });
        check(target.m_values == std::array<std::uint8_t, 3>{4, 5, 6});
    }
    context.limits().m_maxCollection = 3;
    check(split.encodeObject(source, context) == golden);
    std::istringstream input(golden);
    split.readObject(input, golden.size(), target, context);
    check(target.m_values == source.m_values);
}

CReflectedRecordLayout makeLayout() {
    CReflectedRecordLayout layout(CChannels::GetStaticClassInfo());
    const auto codec_ptr = little_endian_integer();
    CStreamRecordLocal<std::uint16_t> rows;
    std::array<CStreamRecordLocal<std::uint8_t>, 3> lengths;
    layout.valueAsLocal("m_rows", rows, record_integer<std::uint16_t>(codec_ptr));
    for (std::size_t i = 0; i < lengths.size(); ++i) {
        layout.local("length-" + std::to_string(i), lengths[i],
                     record_integer<std::uint8_t>(codec_ptr),
                     [i](const CReflectedRecordLayout::CValues& values) -> std::uint8_t {
                         const auto size = values.get<CChannels::Channels>("m_payloads")[i].size();
                         if (size > 8)
                             throw CLegacyException("payload length exceeds format limit");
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
                    throw CLegacyException("invalid dependent extent");
                return record_bytes<>(length ? std::size_t(row_count) : 0);
            });
    }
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
    const std::string golden("\x02\x00\x01\x00\x02XabYZcd", 12);
    check(prepared_ptr->encodeObject(source) == golden);
    // A dynamic physical dependency is executable, not stable dictionary evidence.
    check(!prepared_ptr->binaryDescription());
    auto unchanged = [&] {
        check(target.m_rows == 3 &&
              target.m_payloads == CChannels::Channels{"old", "data", "values"} &&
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
    limited.limits().m_maxCollection = 2;
    rejects([&] { (void)prepared_ptr->encodeObject(source, limited); });
    std::istringstream too_many(golden);
    rejects([&] { prepared_ptr->readObject(too_many, golden.size(), target, limited); });
    unchanged();
    std::istringstream input(golden + "!");
    const auto assignments = target.m_assignments;
    prepared_ptr->readObject(input, golden.size(), target);
    check(target.m_assignments == assignments + 1);
    check(target.m_rows == source.m_rows && target.m_payloads == source.m_payloads &&
          target.m_indices == source.m_indices && input.get() == '!');
    source.m_indices[1] = "not permitted";
    rejects([&] { (void)prepared_ptr->encodeObject(source); });
}
void testBindings() {
    CReflectedRecordLayout layout(CChannels::GetStaticClassInfo());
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
    // A failure after the split group exists must not mark an element bound
    // or remove the successful earlier binding.
    rejects([&] {
        layout.arrayElementFrom<std::string, 3>(
            "m_payloads", 1, std::tuple{absent},
            [](const std::uint8_t& n) { return record_bytes<>(n); });
    });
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
    const std::string bytes("CDEF\x01\x00"
                            "AB",
                            8);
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
        testArrayLimitAndEvidence();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
