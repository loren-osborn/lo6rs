#include <lo6rs/stream/record_layout.hpp>
#include <lo6rs/stream/bit_record_values.hpp>
#include <lo6rs/stream/numeric.hpp>
#include <lo6rs/stream/base64.hpp>
#include <iostream>
#include <source_location>
#include <memory_resource>
#include <stdexcept>

using namespace lo6rs::serialization;
namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class Action>
void rejects(Action action, std::source_location where = std::source_location::current()) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected record error at " + std::to_string(where.line()));
}
struct CItem {
    std::int16_t m_number{};
    std::uint8_t m_length{};
    std::string m_bytes;
    bool operator==(const CItem&) const = default;
};
struct CRecord {
    std::uint8_t m_count{};
    std::string m_name;
    std::vector<std::optional<CItem>> m_items;
    bool operator==(const CRecord&) const = default;
};
auto itemLayout() {
    auto layout_ptr = std::make_shared<CStreamRecordLayout<CItem>>();
    auto le_ptr = little_endian_integer();
    layout_ptr->integer("number", &CItem::m_number, le_ptr)
        .integer("length", &CItem::m_length, le_ptr)
        .check("length constraint", [](const CItem& item) { return item.m_length <= 8; })
        .bytes("data", &CItem::m_bytes,
               [](const CItem& item) { return std::size_t(item.m_length); });
    return std::shared_ptr<const CStreamRecordLayout<CItem>>(layout_ptr);
}
auto recordLayout() {
    CStreamRecordLayout<CRecord> layout;
    auto le_ptr = little_endian_integer();
    layout.constant("marker", std::uint8_t{0xa1}, le_ptr)
        .integer("count", &CRecord::m_count, le_ptr)
        .string("name", &CRecord::m_name, length_prefixed_string(little_endian_index32()))
        .nullableRecords(
            "items", &CRecord::m_items,
            [](const CRecord& record) { return std::size_t(record.m_count) + 1; }, itemLayout(),
            integer_boolean(le_ptr, 1, 0, 1));
    return layout;
}
void testLayout() {
    const auto layout = recordLayout();
    const CRecord record{2, "A", {CItem{-2, 2, std::string("x\0", 2)}, {}, CItem{9, 0, ""}}};
    const unsigned char bytes[] = {0xa1, 2, 1,   0, 0, 0, 'A', 1, 0xfe,
                                   0xff, 2, 'x', 0, 0, 1, 9,   0, 0};
    const std::string golden(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    check(layout.encode(record) == golden, "record wire format differs from golden bytes");
    check(layout.decode(golden) == record, "decoded record differs");
    std::istringstream in(golden + golden + "!");
    check(layout.readPrefix(in) == record && layout.readPrefix(in) == record && in.get() == '!',
          "prefix reader consumed adjacent record");
    for (std::size_t n = 0; n < golden.size(); ++n)
        rejects([&] { (void)layout.decode(std::string_view(golden).substr(0, n)); });
    rejects([&] { (void)layout.decode(golden + "!"); });
    for (auto [offset, value] : {std::pair{0, 0}, {7, 2}, {10, 9}}) {
        auto bad = golden;
        bad[offset] = static_cast<char>(value);
        rejects([&] { (void)layout.decode(bad); });
    }
    auto changed = record;
    changed.m_items[0]->m_bytes.clear();
    rejects([&] { (void)layout.encode(changed); });
    changed = record;
    changed.m_items.pop_back();
    rejects([&] { (void)layout.encode(changed); });
    changed = record;
    changed.m_items[0]->m_length = 9;
    changed.m_items[0]->m_bytes.assign(9, 'x');
    rejects([&] { (void)layout.encode(changed); });
    for (auto limit : {0, 1, 2, 3, 4}) {
        CContext c;
        switch (limit) {
        case 0:
            c.limits().m_maxBlobBytes = 1;
            break;
        case 1:
            c.limits().m_maxCollection = 2;
            break;
        case 2:
            c.limits().m_maxGraphBytes = golden.size() - 1;
            break;
        case 3:
            c.limits().m_maxDepth = 1;
            break;
        case 4:
            c.limits().m_maxString = 0;
            break;
        }
        rejects([&] { (void)layout.encode(record, c); });
        rejects([&] { (void)layout.decode(golden, c); });
    }
    CContext exact;
    exact.limits().m_maxGraphBytes = golden.size();
    check(layout.decode(golden, exact) == record && layout.encode(record, exact) == golden,
          "exact byte budget must succeed");
    std::istringstream failed(golden);
    failed.setstate(std::ios::failbit);
    rejects([&] { (void)layout.readPrefix(failed); });
}
void testRootDepthAndSnapshot() {
    auto le_ptr = little_endian_integer();
    auto child_ptr = std::make_shared<CStreamRecordLayout<CItem>>();
    child_ptr->integer("number", &CItem::m_number, le_ptr);
    CStreamRecordLayout<CRecord> parent;
    parent.nullableRecords(
        "items", &CRecord::m_items, [](const CRecord&) { return std::size_t{1}; },
        std::shared_ptr<const CStreamRecordLayout<CItem>>(child_ptr),
        integer_boolean(le_ptr, 1, 0, 1));
    const CRecord record{0, "", {CItem{7, 0, ""}}};
    const std::string golden("\x01\x07\x00", 3);
    check(parent.encode(record) == golden, "original nested layout bytes");
    child_ptr->constant("extra", std::uint8_t{42}, le_ptr);
    check(parent.encode(record) == golden, "nested layout must be a snapshot");
    check(parent.decode(golden) == record, "snapshot must still decode original bytes");
    CContext c;
    c.limits().m_maxDepth = 0;
    CStreamRecordLayout<CItem> empty;
    rejects([&] { (void)empty.encode(CItem{}, c); });
    rejects([&] { (void)empty.decode("", c); });
    rejects([&] { (void)parent.encode(record, c); });
    rejects([&] { (void)parent.decode(golden, c); });
}
// Deliberately no seekoff/seekpos implementation.
class CNonseekableInput final : public std::streambuf {
public:
    explicit CNonseekableInput(std::string& bytes) {
        setg(bytes.data(), bytes.data(), bytes.data() + bytes.size());
    }
};
struct CComposedRecord {
    std::uint8_t m_count{};
    lo6rs::memory::Vector<std::optional<std::uint16_t>> m_values;
    std::optional<std::int16_t> m_single;
    std::vector<std::vector<std::uint8_t>> m_rows;
    lo6rs::memory::String m_payload;
    std::pmr::string m_label;
    std::pmr::vector<std::uint8_t> m_tail;
    bool operator==(const CComposedRecord&) const = default;
};
void testComposedValues() {
    auto le_ptr = little_endian_integer();
    auto presence = record_boolean(integer_boolean(le_ptr, 1, 0x11, 0x22));
    auto byte = record_integer<std::uint8_t>(le_ptr);
    CStreamRecordLayout<CComposedRecord> layout;
    layout.integer("count", &CComposedRecord::m_count, le_ptr)
        .collection(
            "values", &CComposedRecord::m_values,
            [](const CComposedRecord& record) { return std::size_t(record.m_count); },
            record_optional(record_integer<std::uint16_t>(le_ptr), presence))
        .value("single", &CComposedRecord::m_single,
               record_optional(record_integer<std::int16_t>(le_ptr), presence))
        .value("rows", &CComposedRecord::m_rows,
               record_sequence<std::vector<std::vector<std::uint8_t>>>(
                   2, record_sequence<std::vector<std::uint8_t>>(2, byte)))
        .bytes("payload", &CComposedRecord::m_payload,
               [](const CComposedRecord& record) { return std::size_t(record.m_count); })
        .string(
            "label", [](auto& record) -> auto& { return record.m_label; },
            length_prefixed_string(little_endian_index32()))
        .collection(
            "tail", &CComposedRecord::m_tail, [](const CComposedRecord&) { return std::size_t{2}; },
            byte);
    CComposedRecord record;
    record.m_count = 2;
    record.m_values = {std::uint16_t{0x1234}, std::nullopt};
    record.m_single = -2;
    record.m_rows = {{1, 2}, {3, 4}};
    record.m_payload.assign("x\0", 2);
    record.m_label = "ok";
    record.m_tail = {8, 9};
    const unsigned char bytes[] = {2, 0x22, 0x34, 0x12, 0x11, 0x22, 0xfe, 0xff, 1,   2, 3,
                                   4, 'x',  0,    2,    0,    0,    0,    'o',  'k', 8, 9};
    const std::string golden(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    auto prepared_ptr = layout.prepare();
    layout.constant("extra", std::uint8_t{0}, le_ptr);
    check(prepared_ptr->encode(record) == golden, "composed golden bytes");
    check(prepared_ptr->decode(golden) == record, "composed round trip");
    check(layout.encode(record) == golden + '\0', "builder remains editable");
    auto consecutive = golden + golden + "!";
    CNonseekableInput buffer(consecutive);
    std::istream source(&buffer);
    check(prepared_ptr->readPrefix(source) == record &&
              prepared_ptr->readPrefix(source) == record && source.get() == '!',
          "nonseekable composed records");
    for (std::size_t n = 0; n < golden.size(); ++n)
        rejects([&] { (void)prepared_ptr->decode(std::string_view(golden).substr(0, n)); });
    auto bad = golden;
    bad[1] = 0;
    rejects([&] { (void)prepared_ptr->decode(bad); });
    auto changed = record;
    changed.m_rows[1].pop_back();
    rejects([&] { (void)prepared_ptr->encode(changed); });
    changed = record;
    changed.m_tail.clear();
    rejects([&] { (void)prepared_ptr->encode(changed); });
    CContext c;
    c.limits().m_maxGraphBytes = golden.size();
    check(prepared_ptr->encode(record, c) == golden && prepared_ptr->decode(golden, c) == record,
          "composed exact budget");
    c.limits().m_maxGraphBytes = golden.size() - 1;
    rejects([&] { (void)prepared_ptr->encode(record, c); });
    rejects([&] { (void)prepared_ptr->decode(golden, c); });
}
struct CBudgetChild {
    std::uint8_t m_number{};
};
struct CBudgetParent {
    std::uint8_t m_marker{};
    CBudgetChild m_child;
};
void testSharedOperation() {
    auto le_ptr = little_endian_integer();
    auto integer = record_integer<std::uint8_t>(le_ptr);
    auto remaining_read = std::size_t{99};
    auto remaining_write = std::size_t{99};
    CStreamRecordValue<std::uint8_t> observed(
        [&](auto& in, auto& value, const auto& c) {
            remaining_read = in.remaining();
            integer.read(in, value, c);
        },
        [&](auto& out, const auto& value, const auto& c) {
            remaining_write = out.remaining();
            integer.write(out, value, c);
        });
    CStreamRecordLayout<CBudgetChild> child;
    child.value("number", &CBudgetChild::m_number, observed);
    CStreamRecordLayout<CBudgetParent> parent;
    parent.integer("marker", &CBudgetParent::m_marker, le_ptr)
        .value("child", &CBudgetParent::m_child, child.asValue());
    const CBudgetParent record{3, {4}};
    const std::string golden("\x03\x04", 2);
    CContext c;
    c.limits().m_maxGraphBytes = 2;
    c.limits().m_maxDepth = 2;
    check(parent.encode(record, c) == golden && remaining_write == 1, "child shares output budget");
    check(parent.decode(golden).m_child.m_number == 4 && remaining_read == 1,
          "child shares exact input extent");
    c.limits().m_maxGraphBytes = 1;
    rejects([&] { (void)parent.encode(record, c); });
    check(remaining_write == 0, "no independent child output buffer");
    std::istringstream input(golden + "!");
    rejects([&] { (void)parent.readPrefix(input, c); });
    check(remaining_read == 0 && input.get() == 4, "failure stays inside shared prefix budget");
    c.limits().m_maxGraphBytes = 2;
    c.limits().m_maxDepth = 1;
    rejects([&] { (void)parent.encode(record, c); });
    rejects([&] { (void)parent.decode(golden, c); });
    c.limits().m_maxDepth = 0;
    rejects([&] { (void)child.encode(CBudgetChild{}, c); });
    rejects([&] { (void)child.decode("x", c); });
    CStreamRecordLayout<CItem> raw;
    raw.integer("length", &CItem::m_length, le_ptr)
        .bytes("bytes", &CItem::m_bytes,
               [](const CItem& item) { return std::size_t(item.m_length); });
    try {
        (void)raw.decode(std::string("\xffx", 2));
        throw std::runtime_error("expected dependent extent rejection");
    } catch (const CLegacyException& e) {
        check(std::string_view(e.what()).find("remaining budget") != std::string_view::npos,
              "reject impossible extent before resizing storage");
    }
    CStreamRecordLayout<CItem> empty;
    check(empty.encode(CItem{}).empty() && empty.decode("") == CItem{},
          "zero-byte record is valid");
    std::istringstream adjacent("!");
    (void)empty.readPrefix(adjacent);
    check(adjacent.get() == '!', "zero-byte record does not advance input");
}
struct CIndependentValues {
    std::optional<std::uint8_t> m_value;
    std::vector<CBudgetChild> m_records;
    std::vector<bool> m_bits;
    std::string m_bytes;
};
void testIndependentValues() {
    auto le_ptr = little_endian_integer();
    auto byte = record_integer<std::uint8_t>(le_ptr);
    auto presence = record_boolean(integer_boolean(le_ptr, 1, 0, 1));
    CStreamRecordLayout<CBudgetChild> child;
    child.integer("number", &CBudgetChild::m_number, le_ptr);
    CStreamRecordLayout<CIndependentValues> layout;
    layout.value("value", &CIndependentValues::m_value, record_optional(byte, presence))
        .value("records", &CIndependentValues::m_records,
               record_sequence<std::vector<CBudgetChild>>(2, child.asValue()))
        .value("bits", &CIndependentValues::m_bits, record_sequence<std::vector<bool>>(2, presence))
        .value("bytes", &CIndependentValues::m_bytes, record_bytes(2));
    CIndependentValues record{{}, {{2}, {3}}, {true, false}, "ab"};
    const std::string golden("\0\x02\x03\x01\0ab", 7);
    check(layout.encode(record) == golden, "nonnullable nested sequence and fixed bytes");
    auto decoded = layout.decode(golden);
    check(!decoded.m_value && decoded.m_records.size() == 2 && decoded.m_records[1].m_number == 3 &&
              decoded.m_bits == record.m_bits && decoded.m_bytes == record.m_bytes,
          "independent value round trip");
    CStreamRecordLayout<CIndependentValues> optional;
    optional.value("value", &CIndependentValues::m_value, record_optional(byte, presence))
        .value("records", &CIndependentValues::m_records,
               record_sequence<std::vector<CBudgetChild>>(0, child.asValue()));
    CContext c;
    c.limits().m_maxCollection = 0;
    check(optional.encode(CIndependentValues{}, c) == std::string(1, '\0') &&
              !optional.decode(std::string(1, '\0'), c).m_value,
          "absent optional and empty collection fit zero cardinality limit");
    CIndependentValues changed;
    changed.m_value = 1;
    rejects([&] { (void)optional.encode(changed, c); });
    rejects([&] { (void)optional.decode(std::string("\x01\x01", 2), c); });
    changed.m_value.reset();
    changed.m_records.push_back({1});
    rejects([&] { (void)optional.encode(changed); });
}
struct CBoundaryRecord {
    std::vector<std::uint8_t> m_counted;
    std::vector<std::uint8_t> m_marked;
    std::uint8_t m_tail{};
    bool operator==(const CBoundaryRecord&) const = default;
};
void testCollectionBoundaries() {
    auto byte = record_integer<std::uint8_t>(little_endian_integer());
    CStreamRecordLayout<CBoundaryRecord> layout;
    layout
        .value(
            "counted", &CBoundaryRecord::m_counted,
            record_sequence<std::vector<std::uint8_t>>(counted_collection(varuint_index()), byte))
        .value("marked", &CBoundaryRecord::m_marked,
               record_sequence<std::vector<std::uint8_t>>(marked_collection('[', ',', ']'), byte))
        .value("tail", &CBoundaryRecord::m_tail, byte);
    CBoundaryRecord record{{1, 2}, {static_cast<std::uint8_t>(']'), 3}, 0x42};
    const unsigned char bytes[] = {2, 1, 2, '[', ',', ']', ',', 3, ']', 0x42};
    const std::string golden(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    check(layout.encode(record) == golden && layout.decode(golden) == record,
          "reuse counted and marked collection boundaries");
    for (std::size_t n = 0; n < golden.size(); ++n)
        rejects([&] { (void)layout.decode(std::string_view(golden).substr(0, n)); });
    auto bad = golden;
    bad[4] = '?';
    rejects([&] { (void)layout.decode(bad); });
    CContext c;
    c.limits().m_maxCollection = 1;
    rejects([&] { (void)layout.encode(record, c); });
    rejects([&] { (void)layout.decode(golden, c); });
    record.m_counted.clear();
    const auto marked = layout.encode(record);
    rejects([&] { (void)layout.encode(record, c); });
    rejects([&] { (void)layout.decode(marked, c); });
    rejects([&] {
        (void)record_sequence<std::vector<std::uint8_t>>(
            std::shared_ptr<const CStreamCollectionCodec>{}, byte);
    });
}
struct CPmrRecord {
    static std::pmr::memory_resource& resource() {
        static std::pmr::unsynchronized_pool_resource pool;
        return pool;
    }
    std::pmr::vector<std::pmr::string> m_strings{&resource()};
};
void testAllocatorAwareElements() {
    CStreamRecordLayout<CPmrRecord> layout;
    layout.value("strings", &CPmrRecord::m_strings,
                 record_sequence<std::pmr::vector<std::pmr::string>>(
                     1, record_string<std::pmr::string>(length_prefixed_string(varuint_index()))));
    CPmrRecord record;
    record.m_strings.emplace_back(80, 'x');
    auto result = layout.decode(layout.encode(record));
    check(result.m_strings == record.m_strings &&
              result.m_strings.get_allocator().resource() == &CPmrRecord::resource() &&
              result.m_strings.front().get_allocator().resource() == &CPmrRecord::resource(),
          "nested allocator-aware elements use their destination resource");
}
struct CDerivedRecord {
    std::string m_payload;
    std::vector<std::uint16_t> m_values;
    bool operator==(const CDerivedRecord&) const = default;
};
void testMultipleLocalDependencies() {
    struct CExtentRecord {
        std::uint8_t m_rows{};
        std::string m_payload;
        bool operator==(const CExtentRecord&) const = default;
    };
    CStreamRecordLocal<std::uint8_t> rows;
    CStreamRecordLocal<std::uint16_t> width;
    CStreamRecordLocal<std::uint8_t> missing;
    const auto codec_ptr = little_endian_integer();
    auto payload = [](const std::uint8_t& row_count, const std::uint16_t& row_width) {
        if (row_count > 8 || row_width > 8)
            throw CLegacyException("unsupported dimensions");
        return record_bytes<>(std::size_t(row_count) * row_width);
    };
    CStreamRecordLayout<CExtentRecord> layout;
    rejects([&] {
        layout.valueFrom("premature", &CExtentRecord::m_payload, std::tuple{rows, width}, payload);
    });
    layout.valueAsLocal("rows", &CExtentRecord::m_rows, rows,
                        record_integer<std::uint8_t>(codec_ptr));
    rejects([&] {
        layout.valueAsLocal("duplicate", &CExtentRecord::m_rows, rows,
                            record_integer<std::uint8_t>(codec_ptr));
    });
    rejects([&] {
        layout.valueFrom("partial", &CExtentRecord::m_payload, std::tuple{rows, width}, payload);
    });
    layout.local("width", width, record_integer<std::uint16_t>(codec_ptr),
                 [](const CExtentRecord& record) -> std::uint16_t {
                     if (!record.m_rows || record.m_payload.size() % record.m_rows != 0 ||
                         record.m_payload.size() / record.m_rows > 8)
                         throw CLegacyException("invalid source dimensions");
                     return static_cast<std::uint16_t>(record.m_payload.size() / record.m_rows);
                 });
    rejects([&] {
        layout.valueFrom("foreign", &CExtentRecord::m_payload, std::tuple{missing, width}, payload);
    });
    layout.valueFrom("payload", &CExtentRecord::m_payload, std::tuple{rows, width}, payload);
    auto prepared_ptr = layout.prepare();
    const CExtentRecord record{2, "abcdef"};
    const std::string golden("\x02\x03\x00"
                             "abcdef",
                             9);
    check(prepared_ptr->encode(record) == golden, "multiple dependencies physical bytes");
    check(prepared_ptr->decode(golden) == record, "multiple dependencies decode");
    for (std::size_t i = 0; i < golden.size(); ++i)
        rejects([&] { (void)prepared_ptr->decode(golden.substr(0, i)); });
    auto invalid = golden;
    invalid[0] = 9;
    rejects([&] { (void)prepared_ptr->decode(invalid); });
    invalid = golden;
    invalid[1] = 9;
    rejects([&] { (void)prepared_ptr->decode(invalid); });
    CContext limited;
    limited.limits().m_maxBlobBytes = 5;
    rejects([&] { (void)prepared_ptr->encode(record, limited); });
    rejects([&] { (void)prepared_ptr->decode(golden, limited); });
    check(prepared_ptr->decode(golden) == record, "failed operation leaked local state");
}
void testLocalMetadata() {
    CStreamRecordLocal<std::uint8_t> extent;
    CStreamRecordLocal<std::uint8_t> count;
    auto le_ptr = little_endian_integer();
    auto small = record_integer<std::uint8_t>(le_ptr);
    auto payload = [](std::uint8_t size) { return record_bytes<>(size); };
    auto sequence = [le_ptr](std::uint8_t size) {
        return record_sequence<std::vector<std::uint16_t>>(size,
                                                           record_integer<std::uint16_t>(le_ptr));
    };
    auto checkedSize = [](std::size_t size) {
        if (size > 255)
            throw CLegacyException("length does not fit");
        return static_cast<std::uint8_t>(size);
    };
    auto payloadSize = [checkedSize](const CDerivedRecord& record) {
        return checkedSize(record.m_payload.size());
    };
    auto collectionSize = [checkedSize](const CDerivedRecord& record) {
        return checkedSize(record.m_values.size());
    };
    CStreamRecordLayout<CDerivedRecord> layout;
    rejects([&] { layout.valueFrom("premature", &CDerivedRecord::m_payload, extent, payload); });
    layout.local("extent", extent, small, payloadSize);
    rejects([&] { layout.local("duplicate", extent, small, payloadSize); });
    CStreamRecordLocal<std::uint8_t> unrelated;
    const auto moved = std::move(unrelated);
    rejects([&] { layout.local("moved from", unrelated, small, payloadSize); });
    rejects([&] { layout.valueFrom("different key", &CDerivedRecord::m_payload, moved, payload); });
    rejects(
        [&] { layout.valueFrom("moved from", &CDerivedRecord::m_payload, unrelated, payload); });
    const auto extentCopy = extent;
    layout.valueFrom("payload", &CDerivedRecord::m_payload, extentCopy, payload)
        .local("count", count, small, collectionSize)
        .valueFrom("values", &CDerivedRecord::m_values, count, sequence);
    const CDerivedRecord record{"ab", {0x1234, 0x5678}};
    const std::string golden{"\x02"
                             "ab"
                             "\x02\x34\x12\x78\x56",
                             8};
    auto prepared_ptr = layout.prepare();
    check(prepared_ptr->encode(record) == golden, "derived metadata golden bytes");
    check(prepared_ptr->decode(golden) == record, "locals do not become semantic members");
    const CDerivedRecord empty{};
    check(prepared_ptr->encode(empty) == std::string(2, '\0'), "empty derived counts");
    check(prepared_ptr->decode(std::string(2, '\0')) == empty, "empty record reconstruction");
    for (std::size_t i = 0; i < golden.size(); ++i)
        rejects([&] { (void)prepared_ptr->decode(golden.substr(0, i)); });
    rejects([&] { (void)prepared_ptr->decode(golden + "!"); });
    rejects([&] { (void)prepared_ptr->encode({std::string(256, 'x'), {}}); });
    rejects([&] { (void)prepared_ptr->encode({"", std::vector<std::uint16_t>(256)}); });
    CContext limits;
    limits.limits().m_maxCollection = 1;
    rejects([&] { (void)prepared_ptr->decode(golden, limits); });
    rejects([&] { (void)prepared_ptr->encode(record, limits); });
    limits = CContext{};
    limits.limits().m_maxBlobBytes = 1;
    rejects([&] { (void)prepared_ptr->decode(golden, limits); });
    rejects([&] { (void)prepared_ptr->encode(record, limits); });
    struct CPair {
        std::vector<CDerivedRecord> m_records;
    };
    CStreamRecordLayout<CPair> parent;
    parent.value("records", &CPair::m_records,
                 record_sequence<std::vector<CDerivedRecord>>(2, prepared_ptr->asValue()));
    CPair pair{{record, empty}};
    check(parent.encode(pair) == golden + std::string(2, '\0'), "nested frames are independent");
    check(parent.decode(parent.encode(pair)).m_records == pair.m_records, "nested local reuse");
    std::istringstream adjacent(golden + std::string(2, '\0') + "!");
    check(prepared_ptr->readPrefix(adjacent) == record &&
              prepared_ptr->readPrefix(adjacent) == empty && adjacent.get() == '!',
          "successive record-local state");
    check(prepared_ptr->decode(golden) == record, "failed operations leave no local state");
    layout.constant("extra", std::uint8_t{0x55}, le_ptr);
    check(prepared_ptr->encode(record) == golden && layout.encode(record) == golden + '\x55',
          "local dependencies survive snapshot");
}
void testLocalDiscriminator() {
    struct CValue {
        std::uint16_t m_number{};
    };
    CStreamRecordLocal<std::uint8_t> width;
    CStreamRecordLayout<CValue> layout;
    layout
        .local("width", width, record_integer<std::uint8_t>(little_endian_integer()),
               [](const CValue& value) { return std::uint8_t(value.m_number <= 255 ? 1 : 2); })
        .valueFrom("number", &CValue::m_number, width, [](std::uint8_t bytes) {
            if (bytes != 1 && bytes != 2)
                throw CLegacyException("unsupported integer width");
            return record_integer<std::uint16_t>(
                fixed_width_integer(bytes, StreamByteOrder::BIG_ENDIAN_ORDER));
        });
    const std::string narrow{"\x01\xff", 2};
    const std::string wide{"\x02\x12\x34", 3};
    check(layout.encode({255}) == narrow && layout.decode(narrow).m_number == 255,
          "local selects narrow representation");
    check(layout.encode({0x1234}) == wide && layout.decode(wide).m_number == 0x1234,
          "local selects wide representation");
    rejects([&] { (void)layout.decode(std::string(1, '\0')); });
    rejects([&] { (void)layout.decode(wide.substr(0, 2)); });
    check(layout.decode(std::string{"\x02\x00\xff", 3}).m_number == 255,
          "decoded width is physical metadata rather than semantic storage");
}
struct CFramedRecord {
    std::uint8_t m_first{};
    std::int16_t m_second{};
    bool operator==(const CFramedRecord&) const = default;
};
template <class F> void testSequenceFraming(std::string_view expected) {
    CStreamRecordLayout<CFramedRecord> layout;
    layout.template sequenceFields<F>()
        .value("first", &CFramedRecord::m_first, record_scalar<std::uint8_t, F>())
        .check("first must be positive",
               [](const CFramedRecord& record) { return record.m_first != 0; })
        .value("second", &CFramedRecord::m_second, record_scalar<std::int16_t, F>());
    const CFramedRecord record{3, -2};
    check(layout.encode(record) == expected, "framed record golden bytes");
    check(layout.decode(expected) == record, "framed record round trip");
    std::istringstream adjacent(std::string(expected) + "!");
    check(layout.readPrefix(adjacent) == record && adjacent.get() == '!', "framed prefix extent");
    for (std::size_t n = 0; n < expected.size(); ++n)
        rejects([&] { (void)layout.decode(expected.substr(0, n)); });
    rejects([&] { (void)layout.decode(std::string(expected) + "!"); });
    rejects([&] { (void)layout.encode(CFramedRecord{0, -2}); });
    CContext c;
    c.limits().m_maxCollection = 1;
    rejects([&] { (void)layout.encode(record, c); });
    rejects([&] { (void)layout.decode(expected, c); });
    c.limits().m_maxCollection = 2;
    c.limits().m_maxGraphBytes = expected.size();
    check(layout.encode(record, c) == expected && layout.decode(expected, c) == record,
          "framed exact budgets");
    c.limits().m_maxDepth = 1;
    rejects([&] { (void)layout.encode(record, c); });
    rejects([&] { (void)layout.decode(expected, c); });
}
void testDelimitedText() {
    struct CPair {
        double m_first{};
        int m_second{};
    };
    CStreamRecordLayout<CPair> layout;
    layout.textDelimitedFields('(', ')', ',')
        .value("first", &CPair::m_first, record_scalar<double, CText>())
        .value("second", &CPair::m_second, record_scalar<int, CText>());
    const CPair pair{-1.25, -2};
    const auto bytes = layout.encode(pair);
    check(bytes == "(-1.25, -2)", "delimited text golden");
    const auto value = layout.decode("( -1.25 , -2 )");
    check(value.m_first == pair.m_first && value.m_second == pair.m_second, "delimited decode");
    for (std::size_t n = 0; n < bytes.size(); ++n)
        rejects([&] { (void)layout.decode(std::string_view(bytes).substr(0, n)); });
    rejects([&] { (void)layout.decode("(-1.25; -2)"); });
    rejects([&] { (void)layout.decode("(-1.25, -2, 3)"); });
    rejects([&] { (void)layout.decode("(-1.25, -2)!"); });
    rejects([&] { layout.textDelimitedFields('(', ')', '+'); });
    check(layout.encode(pair) == bytes, "invalid framing leaves old plan intact");
    auto original_ptr = layout.prepare();
    layout.textDelimitedFields('[', ']', ':');
    check(layout.encode(pair) == "[-1.25 : -2]" && original_ptr->encode(pair) == bytes,
          "framing snapshot");
    check(layout.decode("[-1.25:-2]").m_second == -2, "colon boundary");
    CContext context;
    context.limits().m_maxCollection = 1;
    rejects([&] { (void)layout.encode(pair, context); });
    rejects([&] { (void)layout.decode("[-1.25:-2]", context); });
    auto consecutive = bytes + bytes + "!";
    CNonseekableInput buffer(consecutive);
    std::istream source(&buffer);
    check(original_ptr->readPrefix(source).m_second == -2 &&
              original_ptr->readPrefix(source).m_first == -1.25 && source.get() == '!',
          "nonseekable delimited records");
}
void testFraming() {
    testSequenceFraming<CText>("[\n    3;\n    -2;\n]");
    testSequenceFraming<CBinary>(std::string("\x02\x00\x00\x00\x03\xfe\xff", 7));
    testSequenceFraming<CWire>(std::string("\x02\x03\x03", 3));
}
void testSuffix() {
    struct CExtended {
        int m_value{};
        int m_extension{};
    };
    CStreamRecordLayout<CExtended> layout;
    const auto scalar = record_scalar<int, CText>();
    CStreamRecordValue<int> extension(
        [scalar](auto& in, int& value, const CContext& c) {
            detail::expect(in.m_stream, '+');
            detail::expect(in.m_stream, '{');
            scalar.read(in, value, c);
            detail::expect(in.m_stream, '}');
        },
        [scalar](auto& out, const int& value, const CContext& c) {
            detail::literal(out.m_stream, " + {");
            scalar.write(out, value, c);
            detail::put(out.m_stream, '}');
        });
    layout.sequenceFields<CText>().value("value", &CExtended::m_value, scalar);
    auto original_ptr = layout.prepare();
    layout.suffix("extension", &CExtended::m_extension, extension);
    const std::string bytes = "[\n    2;\n] + {3}";
    check(layout.encode({2, 3}) == bytes, "suffix must follow closing sequence delimiter");
    auto value = layout.decode(bytes);
    check(value.m_value == 2 && value.m_extension == 3, "suffix round trip");
    check(original_ptr->encode({2, 3}) == "[\n    2;\n]", "suffix snapshot isolation");
    std::istringstream adjacent(bytes + "!");
    check(layout.readPrefix(adjacent).m_extension == 3 && adjacent.get() == '!',
          "suffix prefix extent");
    for (std::size_t n = 0; n < bytes.size(); ++n)
        rejects([&] { (void)layout.decode(std::string_view(bytes).substr(0, n)); });
    auto context = CContext{};
    context.limits().m_maxGraphBytes = bytes.size() - 1;
    rejects([&] { (void)layout.encode({2, 3}, context); });
    rejects([&] { (void)layout.decode(bytes, context); });
}
void testFramedRecordValues() {
    struct CWrapped {
        std::array<std::uint16_t, 2> m_samples{};
        std::uint8_t m_tail{};
        bool operator==(const CWrapped&) const = default;
    };
    const auto word =
        record_integer<std::uint16_t>(fixed_width_integer(2, StreamByteOrder::BIG_ENDIAN_ORDER));
    const auto samples = record_array<2>(word);
    const auto tail = record_integer<std::uint8_t>(little_endian_integer());
    const auto frame_ptr = base64_field(quoted_field());
    rejects([&] { (void)record_framed(samples, {}, 4); });
    rejects([&] { (void)record_framed(samples, positional_field(), 4); });
    CStreamRecordLayout<CWrapped> layout;
    layout.value("samples", &CWrapped::m_samples, record_framed(samples, frame_ptr, 4))
        .value("tail", &CWrapped::m_tail, tail);
    const CWrapped record{{0x1234, 0x5678}, 0x42};
    const std::string golden("\"EjRWeA==\"B");
    check(layout.encode(record) == golden, "framed value golden bytes");
    check(layout.decode(golden) == record, "framed record value reconstruction");
    check(!layout.binaryDescription(), "custom frame lacks automatic schema evidence");
    std::istringstream adjacent(golden + "!");
    check(layout.readPrefix(adjacent) == record && adjacent.get() == '!', "frame boundary");
    for (std::size_t n = 0; n < golden.size(); ++n)
        rejects([&] { (void)layout.decode(golden.substr(0, n)); });
    rejects([&] { (void)layout.decode("\"EjRWeB==\"B"); });
    // Valid Base64, but contains more decoded bytes than the selected value.
    rejects([&] { (void)layout.decode("\"EjRWeAAA\"B"); });
    CStreamRecordLayout<CWrapped> too_small;
    too_small.value("samples", &CWrapped::m_samples, record_framed(samples, frame_ptr, 3))
        .value("tail", &CWrapped::m_tail, tail);
    rejects([&] { (void)too_small.encode(record); });
    rejects([&] { (void)too_small.decode(golden); });
    CContext context;
    context.limits().m_maxGraphBytes = golden.size();
    check(layout.encode(record, context) == golden && layout.decode(golden, context) == record,
          "exact encoded budget");
    context.limits().m_maxGraphBytes = golden.size() - 1;
    rejects([&] { (void)layout.encode(record, context); });
    rejects([&] { (void)layout.decode(golden, context); });
    context = {};
    context.limits().m_maxDepth = 1;
    rejects([&] { (void)layout.encode(record, context); });
    rejects([&] { (void)layout.decode(golden, context); });
}
void testExtentSequence() {
    struct CExtentRecord {
        std::vector<std::uint16_t> m_words;
        std::uint8_t m_tail{};
        bool operator==(const CExtentRecord&) const = default;
    };
    const auto word = record_integer<std::uint16_t>(little_endian_integer());
    const auto byte = record_integer<std::uint8_t>(little_endian_integer());
    CStreamRecordLayout<CExtentRecord> layout;
    layout
        .value("words", &CExtentRecord::m_words,
               record_extent_sequence<std::vector<std::uint16_t>>(4, word, 1, 3))
        .value("tail", &CExtentRecord::m_tail, byte);
    const CExtentRecord value{{0x1234, 0x5678}, 0x42};
    const std::string golden("\x34\x12\x78\x56\x42", 5);
    check(layout.encode(value) == golden && layout.decode(golden) == value,
          "count-free exact extent round trip");
    std::istringstream adjacent(golden + "!");
    check(layout.readPrefix(adjacent) == value && adjacent.get() == '!', "extent boundary");
    for (std::size_t n = 0; n < golden.size(); ++n)
        rejects([&] { (void)layout.decode(golden.substr(0, n)); });
    rejects([&] { (void)layout.encode({{1}, 0}); });
    rejects([&] { (void)layout.encode({{1, 2, 3}, 0}); });
    rejects([&] { (void)record_extent_sequence<std::vector<std::uint16_t>>(4, word, 3, 2); });
    CContext limited;
    limited.limits().m_maxCollection = 1;
    rejects([&] { (void)layout.decode(golden, limited); });
    rejects([&] { (void)layout.encode(value, limited); });
    limited = {};
    limited.limits().m_maxGraphBytes = 3;
    rejects([&] { (void)layout.encode(value, limited); });
    rejects([&] { (void)layout.decode(golden, limited); });
    CStreamRecordLayout<CExtentRecord> single_field;
    single_field.value("words", &CExtentRecord::m_words,
                       record_extent_sequence<std::vector<std::uint16_t>>(4, word, 2, 2));
    check(single_field.decode(golden.substr(0, 4)).m_words == value.m_words,
          "exact cardinality without count bytes");
    limited = {};
    limited.limits().m_maxCollection = 1;
    rejects([&] { (void)single_field.decode(golden.substr(0, 4), limited); });
    rejects([&] { (void)single_field.encode(value, limited); });
    CStreamRecordLayout<CExtentRecord> too_few;
    too_few.value("words", &CExtentRecord::m_words,
                  record_extent_sequence<std::vector<std::uint16_t>>(2, word, 2));
    rejects([&] { (void)too_few.decode(golden.substr(0, 2)); });
    rejects([&] { (void)too_few.encode({{1}, 0}); });
    CStreamRecordLayout<CExtentRecord> empty;
    empty
        .value("words", &CExtentRecord::m_words,
               record_extent_sequence<std::vector<std::uint16_t>>(0, word))
        .value("tail", &CExtentRecord::m_tail, byte);
    check(empty.encode({{}, 0x42}) == "B" && empty.decode("B").m_words.empty(), "zero-byte extent");
    CStreamRecordLayout<CExtentRecord> partial;
    partial.value("words", &CExtentRecord::m_words,
                  record_extent_sequence<std::vector<std::uint16_t>>(3, word));
    rejects([&] { (void)partial.decode(golden.substr(0, 3)); });
    CStreamRecordLayout<CExtentRecord> no_progress;
    const CStreamRecordValue<std::uint16_t> zero([](auto&, auto&, const auto&) {},
                                                 [](auto&, const auto&, const auto&) {});
    no_progress.value("words", &CExtentRecord::m_words,
                      record_extent_sequence<std::vector<std::uint16_t>>(1, zero));
    rejects([&] { (void)no_progress.decode("x"); });
    rejects([&] { (void)no_progress.encode({{1}, 0}); });
}
void testResultOperations() {
    using lo6rs::CCallStackDebugContext;
    using Status = stream_detail::RecordStatus;
    struct CFields {
        std::uint8_t m_first{}, m_second{};
    };
    const auto failure = Status::failure(std::make_unique<CError>("original diagnostic"));
    int later_reads = 0, later_writes = 0;
    const CStreamRecordValue<std::uint8_t> bad{
        [&](auto&, auto&, const CContext&, CCallStackDebugContext&) { return failure; },
        [&](auto&, const auto&, const CContext&, CCallStackDebugContext&) { return failure; }};
    const CStreamRecordValue<std::uint8_t> later{
        [&](auto&, auto&, const CContext&, CCallStackDebugContext&) -> Status {
            ++later_reads;
            return std::monostate{};
        },
        [&](auto&, const auto&, const CContext&, CCallStackDebugContext&) -> Status {
            ++later_writes;
            return std::monostate{};
        }};
    auto test = [&](const CStreamRecordLayout<CFields>& layout) {
        const auto read = layout.tryDecode("x");
        const auto write = layout.tryEncode({});
        check(read.getError() == failure.getError() && write.getError() == failure.getError(),
              "record failure identity");
        check(read.describeError().find("first") != std::string::npos &&
                  write.describeError().find("first") != std::string::npos,
              "record failure field evidence");
        check(later_reads == 0 && later_writes == 0, "record stops at first failure");
    };
    CStreamRecordLayout<CFields> positional;
    positional.value("first", &CFields::m_first, bad).suffix("later", &CFields::m_second, later);
    test(positional);
    struct CParent {
        CFields m_nested;
    };
    CStreamRecordLayout<CParent> parent;
    parent.value("nested", &CParent::m_nested, positional.asValue());
    const auto nested = parent.tryDecode("x");
    check(nested.getError() == failure.getError() &&
              nested.describeError().find("nested") != std::string::npos &&
              nested.describeError().find("first") != std::string::npos,
          "nested failure context");

    CStreamRecordLayout<CFields> valid;
    valid.integer("first", &CFields::m_first, little_endian_integer());
    const auto encoded = valid.tryEncode({42, 0});
    const auto decoded = valid.tryDecode("*");
    check(encoded.hasValue() && encoded.value() == "*" && decoded.hasValue() &&
              decoded.value().m_first == 42,
          "native record round-trip");
    check(valid.tryDecode("").encounteredError() && valid.tryDecode("xx").encounteredError(),
          "native record truncated/trailing");
    std::istringstream prefix("AB");
    const auto one = valid.tryReadPrefix(prefix);
    check(one.hasValue() && one.value().m_first == 'A' && prefix.get() == 'B', "prefix budget");
    CContext limited;
    limited.limits().m_maxGraphBytes = 0;
    check(valid.tryDecode("*", limited).encounteredError() &&
              valid.tryEncode({42, 0}, limited).encounteredError(),
          "byte budget");
    CStreamRecordLayout<CFields> seq;
    seq.sequenceFields<CBinary>()
        .value("first", &CFields::m_first, bad)
        .value("second", &CFields::m_second, later);
    const auto sequence = seq.tryDecode(std::string("\x02\0\0\0x", 5));
    check(sequence.getError() == failure.getError() &&
              seq.tryEncode({}).getError() == failure.getError(),
          "framed sequence failure");
    check(later_reads == 0 && later_writes == 0, "sequence stops");
    CStreamRecordLayout<CFields> text;
    text.textDelimitedFields('[', ']', ';')
        .value("first", &CFields::m_first, bad)
        .value("second", &CFields::m_second, later);
    check(text.tryDecode("[x]").getError() == failure.getError() &&
              text.tryEncode({}).getError() == failure.getError(),
          "delimited failure");

    constexpr auto order = StreamBitOrder::LEAST_SIGNIFICANT_FIRST;
    constexpr auto padding = StreamPaddingBit::ZERO;
    const auto group = record_bit_group<CFields>(
        order, padding, bit_member("first bit", &CFields::m_first, bit_aligned_value(bad, padding)),
        bit_member("later bit", &CFields::m_second, bit_aligned_value(later, padding)));
    CStreamRecordLayout<CParent> packed;
    packed.value("packed", &CParent::m_nested, group);
    const auto packed_read = packed.tryDecode("x");
    const auto packed_write = packed.tryEncode({});
    check(packed_read.getError() == failure.getError() &&
              packed_write.getError() == failure.getError(),
          "aligned bit failure identity");
    check(packed_read.describeError().find("first bit") != std::string::npos &&
              packed_write.describeError().find("at bit 0") != std::string::npos,
          "bit failure context");
    check(later_reads == 0 && later_writes == 0, "bit group stops");
    CCallStackDebugContext ctx;
    std::istringstream source("x");
    CStreamBitReader reader(source, 8, order);
    std::ostringstream target;
    CStreamBitWriter writer(target, 8, order);
    std::uint8_t ch{};
    const auto aligned = bit_aligned_value(bad, padding);
    check(aligned.readImpl(reader, ch, {}, ctx).getError() == failure.getError() &&
              reader.alignToByte(padding) == StreamBitError::IO_FAILURE,
          "terminal reader");
    check(aligned.writeImpl(writer, ch, {}, ctx).getError() == failure.getError() &&
              writer.alignToByte(padding) == StreamBitError::IO_FAILURE,
          "terminal writer");
    rejects([&] { (void)packed.decode("x"); });
}
void testInvalidComponents() {
    CStreamRecordLayout<CItem> layout;
    rejects([&] { (void)record_boolean({}); });
    rejects([&] { (void)CStreamRecordValue<int>({}, {}); });
    rejects([&] { layout.integer("number", &CItem::m_number, {}); });
    rejects([&] { layout.integer("number", &CItem::m_number, decimal_integer()); });
    rejects([&] { layout.string("bytes", &CItem::m_bytes, dictionary_string()); });
    rejects([&] { layout.string("bytes", &CItem::m_bytes, {}); });
    CStreamRecordLayout<CRecord> collection;
    auto count = [](const CRecord&) { return std::size_t{0}; };
    rejects(
        [&] { collection.nullableRecords("items", &CRecord::m_items, count, itemLayout(), {}); });
}
} // namespace
int main() {
    try {
        testLayout();
        testResultOperations();
        testInvalidComponents();
        testFraming();
        testDelimitedText();
        testSuffix();
        testLocalMetadata();
        testMultipleLocalDependencies();
        testFramedRecordValues();
        testExtentSequence();
        testLocalDiscriminator();
        testRootDepthAndSnapshot();
        testComposedValues();
        testSharedOperation();
        testIndependentValues();
        testCollectionBoundaries();
        testAllocatorAwareElements();
        std::cout << "ordered record layouts passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
