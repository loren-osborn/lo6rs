#include <lo6rs/serialization/asset_context.hpp>
#include <lo6rs/serialization/binary_object_values.hpp>
#include <iostream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("binary object check failed at line " +
                                 std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    } catch (const std::out_of_range&) {
        return;
    }
    throw std::runtime_error("expected binary object rejection");
}
class CNonseekableInput final : public std::streambuf {
    std::string m_data;

public:
    explicit CNonseekableInput(std::string data) : m_data(std::move(data)) {
        setg(m_data.data(), m_data.data(), m_data.data() + m_data.size());
    }
};
struct CSettings : CObject {
    std::uint8_t m_mode = 1;
    LO6RS_DECLARE_CLASS(CSettings, CObject);
};
LO6RS_BEGIN_CLASS(CSettings, "Settings")
LO6RS_PROPERTY(m_mode, "Mode", integer_type<std::uint8_t>());
LO6RS_END_CLASS()
struct CStrategy : CObject {
    std::uint8_t m_count = 1, m_hidden = 99;
    LO6RS_DECLARE_CLASS(CStrategy, CObject);
};
LO6RS_BEGIN_CLASS(CStrategy, "Strategy")
LO6RS_PROPERTY(m_count, "Count", integer_type<std::uint8_t>(0, 100));
LO6RS_PROPERTY(m_hidden, "Hidden", integer_type<std::uint8_t>());
LO6RS_PROFILE("short", "Short", {{"m_count", "Count"}});
LO6RS_END_CLASS()
int live = 0;
int constructions = 0;
struct CLinear : CStrategy {
    std::uint8_t m_slope = 2;
    CLinear() {
        ++live;
        ++constructions;
    }
    ~CLinear() override {
        --live;
    }
    LO6RS_DECLARE_CLASS(CLinear, CStrategy);
};
LO6RS_BEGIN_CLASS(CLinear, "Linear")
LO6RS_PROPERTY(m_slope, "Slope", integer_type<std::uint8_t>(0, 10));
LO6RS_PROFILE("alternate", "Alternate", {{"m_slope", "OtherSlope"}});
LO6RS_END_CLASS()
struct CStep : CStrategy {
    std::string m_name;
    LO6RS_DECLARE_CLASS(CStep, CStrategy);
};
LO6RS_BEGIN_CLASS(CStep, "Step")
LO6RS_PROPERTY(m_name, "Name", string_type());
LO6RS_PROFILE("alternate", "Alternate", {{"m_name", "OtherName"}});
LO6RS_END_CLASS()
struct CCollection {
    std::vector<std::unique_ptr<CObject>> m_items;
    std::uint8_t m_tail{};
};
struct COuter {
    CCollection m_collection;
};
struct CRecord {
    CSettings m_settings;
    std::unique_ptr<CObject> m_first, m_second;
    std::uint8_t m_tail{};
};
std::string bytes(std::initializer_list<unsigned char> data) {
    std::string result;
    for (auto byte : data)
        result.push_back(static_cast<char>(byte));
    return result;
}
void exercise(bool asset) {
    CContext c;
    if (asset)
        c.knowledge().m_pAssetContext =
            memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    c.select(CStrategy::GetStaticClassInfo(), "short");
    const auto scalar = record_integer<std::uint8_t>(little_endian_integer());
    const auto name_ptr = length_prefixed_terminated_string(little_endian_index32());
    CReflectedRecordLayout settings(CSettings::GetStaticClassInfo());
    settings.value("m_mode", scalar);
    auto linear_ptr = memory::make_shared<CReflectedRecordLayout>(CLinear::GetStaticClassInfo(), c);
    linear_ptr->value("Slope", scalar).value("Count", scalar);
    CReflectedRecordLayout step(CStep::GetStaticClassInfo(), c);
    step.value("Count", scalar).value("Name", record_string(name_ptr));
    const auto& base = CStrategy::GetStaticClassInfo();
    const std::vector<CBinaryObjectAlternative> alternatives{{"L", linear_ptr},
                                                             {"S", step.prepare()}};
    const auto codec = record_binary_object(name_ptr, base, alternatives, true);
    check(!codec.binaryDescription());
    CStreamRecordLayout<CRecord> layout;
    layout.value("settings", &CRecord::m_settings, settings.asValue<CSettings>())
        .value("first", &CRecord::m_first, codec)
        .value("second", &CRecord::m_second, codec)
        .value("tail", &CRecord::m_tail, scalar);
    linear_ptr->checkValues([](const auto&) { throw CLegacyException("builder changed"); });
    CRecord original;
    original.m_settings.m_mode = 5;
    auto linear = std::make_unique<CLinear>();
    linear->m_slope = 8;
    linear->m_count = 7;
    linear->m_hidden = 42;
    original.m_first = std::move(linear);
    auto step_ptr = std::make_unique<CStep>();
    step_ptr->m_count = 3;
    step_ptr->m_name = "xy";
    original.m_second = std::move(step_ptr);
    original.m_tail = 19;
    // Independent physical fixture: exact body, alias + body, alias + body, sentinel.
    const auto expected =
        bytes({5, 1, 0, 0, 0, 'L', 0, 8, 7, 1, 0, 0, 0, 'S', 0, 3, 2, 0, 0, 0, 'x', 'y', 0, 19});
    check(layout.encode(original, c) == expected);
    auto read = [&](std::istream& in, const CContext& options, bool exact) {
        return read_asset_document(in, options, [&](auto& bounded, const auto& active) {
            auto result = layout.readPrefix(bounded, active);
            if (exact && bounded.rdbuf()->sgetc() != EOF)
                throw CLegacyException("extra bytes");
            return result;
        });
    };
    auto decode = [&](const std::string& data, const CContext& options) {
        std::istringstream in(data);
        return read(in, options, true);
    };
    CNonseekableInput buffer(expected + "!");
    std::istream input(&buffer);
    auto result = read(input, c, false);
    check(input.get() == '!' && result.m_settings.m_mode == 5 && result.m_tail == 19);
    check(&result.m_first->GetClassInfo() == &CLinear::GetStaticClassInfo());
    check(&result.m_second->GetClassInfo() == &CStep::GetStaticClassInfo());
    auto& restored = static_cast<CLinear&>(*result.m_first);
    check(restored.m_slope == 8 && restored.m_count == 7 && restored.m_hidden == 99);
    check(static_cast<CStep&>(*result.m_second).m_name == "xy");
    check(layout.encode(result, c) == expected);
    restored.m_slope = 6;
    auto edited = expected;
    edited[7] = 6;
    check(layout.encode(result, c) == edited);
    const int previous_live = live;
    for (std::size_t n = 0; n < expected.size(); ++n) {
        rejects([&] { (void)decode(expected.substr(0, n), c); });
        check(live == previous_live);
    }
    auto reject_before_factory = [&](std::string bad, const CContext& options) {
        const int previous = constructions;
        rejects([&] { (void)decode(bad, options); });
        check(constructions == previous && live == previous_live);
    };
    auto bad = expected;
    bad[5] = 'Q';
    reject_before_factory(bad, c);
    bad = expected;
    bad[6] = 1;
    reject_before_factory(bad, c);
    auto limited = c;
    limited.limits().m_maxString = 0;
    reject_before_factory(expected, limited);
    limited = c;
    limited.limits().m_maxDepth = 1;
    reject_before_factory(expected, limited);
    limited = c;
    limited.limits().m_maxGraphBytes = expected.size() - 1;
    rejects([&] { (void)decode(expected, limited); });
    rejects([&] { (void)layout.encode(original, limited); });
    bad = expected;
    bad[7] = 11;
    rejects([&] { (void)decode(bad, c); });
    check(live == previous_live);
    reject_before_factory(expected, CContext{});
    if (asset) {
        rejects([&] { (void)layout.decode(expected, c); });
        auto staged = c;
        staged.policy().m_prepareAssetRead = [](const CContext& active) {
            active.selectCompatibility(CLinear::GetStaticClassInfo(), "alternate");
        };
        reject_before_factory(expected, staged);
        check(!c.selectedProfile(CLinear::GetStaticClassInfo()));
        staged.policy().m_prepareAssetRead = [](const CContext& active) {
            active.selectCompatibility(CStep::GetStaticClassInfo(), "alternate");
        };
        const int previous = constructions;
        rejects([&] { (void)decode(expected, staged); });
        check(constructions == previous + 1 && live == previous_live);
        check(!c.selectedProfile(CStep::GetStaticClassInfo()));
        // A failed operation must not publish knowledge even in permissive mode.
        check(c.compatibilityMode() == CompatibilityMode::PERMISSIVE);
    }
    // Read an independently selected child into an existing owning slot. It
    // must retain the previous identity on malformed input and replace it
    // only after the complete body succeeds.
    if (!asset) {
        auto replace = [&](std::string data) {
            CNonseekableInput source(std::move(data));
            lo6rs::serialization::detail::CLimitedInput bound(&source, 32);
            std::istream stream(&bound);
            stream_detail::CRecordInput operation{stream, bound};
            codec.read(operation, result.m_first, c);
        };
        const auto* old_ptr = result.m_first.get();
        rejects([&] { replace(bytes({1, 0, 0, 0, 'L', 0, 11, 7})); });
        check(result.m_first.get() == old_ptr && live == previous_live);
        replace(bytes({1, 0, 0, 0, 'L', 0, 4, 7}));
        check(result.m_first.get() != old_ptr && live == previous_live);
        check(static_cast<CLinear&>(*result.m_first).m_slope == 4);
        replace(bytes({0, 0, 0, 0, 0}));
        check(!result.m_first && live == previous_live - 1);
    }
    original.m_second.reset();
    const auto nullable = bytes({5, 1, 0, 0, 0, 'L', 0, 8, 7, 0, 0, 0, 0, 0, 19});
    check(layout.encode(original, c) == nullable);
    check(!decode(nullable, c).m_second);
    CStreamRecordLayout<CCollection> collection;
    CStreamRecordLocal<std::uint8_t> count;
    collection
        .local("count", count, scalar,
               [](const CCollection& value) {
                   if (value.m_items.size() > 255)
                       throw CLegacyException("too many collection slots");
                   return static_cast<std::uint8_t>(value.m_items.size());
               })
        .valueFrom("items", &CCollection::m_items, count,
                   [codec](std::uint8_t n) {
                       return record_sequence<std::vector<std::unique_ptr<CObject>>>(n, codec);
                   })
        .value("tail", &CCollection::m_tail, scalar);
    CStreamRecordLayout<COuter> outer;
    outer.value("collection", &COuter::m_collection, collection.asValue());
    COuter nested;
    nested.m_collection.m_items.push_back(std::move(original.m_first));
    nested.m_collection.m_items.emplace_back();
    nested.m_collection.m_tail = 9;
    const auto nested_bytes = bytes({2, 1, 0, 0, 0, 'L', 0, 8, 7, 0, 0, 0, 0, 0, 9});
    check(outer.encode(nested, c) == nested_bytes);
    auto decode_nested = [&](const std::string& data, const CContext& options) {
        std::istringstream stream(data);
        return read_asset_document(stream, options, [&](auto& bounded, const auto& active) {
            auto value = outer.readPrefix(bounded, active);
            if (bounded.rdbuf()->sgetc() != EOF)
                throw CLegacyException("extra nested bytes");
            return value;
        });
    };
    auto nested_result = decode_nested(nested_bytes, c);
    check(nested_result.m_collection.m_items.size() == 2 && nested_result.m_collection.m_items[0] &&
          !nested_result.m_collection.m_items[1] && nested_result.m_collection.m_tail == 9);
    check(outer.encode(nested_result, c) == nested_bytes);
    limited = c;
    limited.limits().m_maxDepth = 2;
    rejects([&] { (void)decode_nested(nested_bytes, limited); });
    rejects([&] { (void)outer.encode(nested, limited); });
    limited = c;
    limited.limits().m_maxCollection = 1;
    rejects([&] { (void)decode_nested(nested_bytes, limited); });
    rejects([&] { (void)outer.encode(nested, limited); });
    const auto empty_bytes = bytes({0, 9});
    check(decode_nested(empty_bytes, c).m_collection.m_items.empty());
    rejects([&] { (void)decode_nested(nested_bytes.substr(0, nested_bytes.size() - 1), c); });
    CStreamRecordLayout<CRecord> required;
    required.value("first", &CRecord::m_first, record_binary_object(name_ptr, base, alternatives));
    rejects([&] { (void)required.decode(bytes({0, 0, 0, 0, 0})); });
    CRecord empty;
    rejects([&] { (void)required.encode(empty); });
    empty.m_first = std::make_unique<CSettings>();
    rejects([&] { (void)required.encode(empty, c); });
    rejects([&] { (void)record_binary_object(name_ptr, base, {}); });
    rejects([&] { (void)record_binary_object({}, base, alternatives); });
    rejects([&] { (void)record_binary_object(name_ptr, base, {{"", step.prepare()}}); });
    rejects([&] { (void)record_binary_object(name_ptr, base, {{"S", settings.prepare()}}); });
    rejects([&] {
        (void)record_binary_object(name_ptr, base, {{"S", step.prepare()}, {"X", step.prepare()}});
    });
    rejects([&] {
        (void)record_binary_object(name_ptr, CObject::GetStaticClassInfo(),
                                   {{"S", step.prepare()}, {"S", settings.prepare()}});
    });
    rejects([&] { (void)record_binary_object(name_ptr, base, {{"S", {}}}); });
}
} // namespace
int main() {
    try {
        exercise(false);
        exercise(true);
        check(live == 0);
        std::cout << "binary object values passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
