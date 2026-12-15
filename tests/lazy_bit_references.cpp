#include <lo6rs/stream/bit_record_values.hpp>
#include <lo6rs/stream/record_stream.hpp>
#include <lo6rs/stream/numeric.hpp>
#include <array>
#include <map>
#include <sstream>
#include <source_location>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
constexpr auto LSB = StreamBitOrder::LEAST_SIGNIFICANT_FIRST;
constexpr auto ZERO = StreamPaddingBit::ZERO;
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("lazy reference check failed at " + std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected lazy reference rejection");
}
// Consumer-owned, deliberately not a new core resource dictionary. The source
// name/index/cardinality are retained separately from the resolved local ID.
struct CReference {
    unsigned m_sourceSize = 0, m_sourceIndex = 0, m_slot = 0;
    std::string m_name;
    int m_localId = -1;
    bool operator==(const CReference&) const = default;
};
struct CAssetFact {
    int m_localId;
    unsigned m_historicalSlots;
};
struct CSourceFacts {
    unsigned m_revision = 1;
    std::array<std::map<std::string, CAssetFact>, 2> m_assets;
    std::array<std::optional<unsigned>, 2> m_fixedSizes;
};
struct CNamespaceState {
    std::optional<unsigned> m_size;
    std::map<unsigned, std::string> m_names;
};
struct CSession {
    std::shared_ptr<const CSourceFacts> m_pFacts;
    std::array<CNamespaceState, 2> m_namespaces;
};
CSession& session(const CContext& c) {
    const auto* holder_ptr = memory::any_cast<std::shared_ptr<CSession>>(&c.formatState());
    if (!holder_ptr || !*holder_ptr || !(*holder_ptr)->m_pFacts ||
        (*holder_ptr)->m_pFacts->m_revision != 1)
        throw CLegacyException("missing or incompatible source facts/session");
    return **holder_ptr;
}
CAssetFact fact(const CSession& state, unsigned ns, std::string_view name) {
    const auto& assets = state.m_pFacts->m_assets.at(ns);
    auto position = assets.find(std::string(name));
    if (position == assets.end() || position->second.m_historicalSlots < 1 ||
        position->second.m_historicalSlots > 21)
        throw CLegacyException("unknown resource name or invalid historical slot count");
    return position->second;
}
void require_size(unsigned size, const CContext& c) {
    if (size < 1 || size > 5 || size > c.limits().m_maxCollection)
        throw CLegacyException("invalid source dictionary size");
}
void insert_name(CNamespaceState& ns, unsigned index, const std::string& name) {
    if (name.empty())
        throw CLegacyException("empty resource name");
    for (const auto& [other, previous] : ns.m_names)
        if (other != index && previous == name)
            throw CLegacyException("duplicate source name (aliases not authorized)");
    ns.m_names.emplace(index, name);
}
auto unsigned_bits(unsigned maximum) {
    return bit_bounded_integer(CBitBoundedIntegerCodec<unsigned>(0, maximum));
}
CBitRecordValue<CReference> reference(unsigned ns_index) {
    const auto name = bit_aligned_value(record_string(terminated_string()), ZERO);
    const auto size_codec = unsigned_bits(7);
    // One paired field description; name is present only on first source-index
    // use in this namespace and epoch. The same checks apply in both directions.
    return {[=](auto& in, CReference& value, const CContext& c) {
                auto& state = session(c);
                auto& ns = state.m_namespaces.at(ns_index);
                if (!ns.m_size) {
                    unsigned size = 0;
                    if (const auto fixed = state.m_pFacts->m_fixedSizes.at(ns_index))
                        size = *fixed;
                    else
                        size_codec.read(in, size, c);
                    require_size(size, c);
                    ns.m_size = size;
                }
                value.m_sourceSize = *ns.m_size;
                unsigned_bits(value.m_sourceSize - 1).read(in, value.m_sourceIndex, c);
                auto position = ns.m_names.find(value.m_sourceIndex);
                if (position == ns.m_names.end()) {
                    name.read(in, value.m_name, c);
                    insert_name(ns, value.m_sourceIndex, value.m_name);
                } else {
                    value.m_name = position->second;
                }
                const auto resolved = fact(state, ns_index, value.m_name);
                value.m_localId = resolved.m_localId;
                unsigned_bits(resolved.m_historicalSlots - 1).read(in, value.m_slot, c);
            },
            [=](auto& out, const CReference& value, const CContext& c) {
                auto& state = session(c);
                auto& ns = state.m_namespaces.at(ns_index);
                require_size(value.m_sourceSize, c);
                const auto resolved = fact(state, ns_index, value.m_name);
                if (resolved.m_localId != value.m_localId)
                    throw CLegacyException("source name and current local identity disagree");
                if (!ns.m_size) {
                    if (const auto fixed = state.m_pFacts->m_fixedSizes.at(ns_index)) {
                        if (*fixed != value.m_sourceSize)
                            throw CLegacyException("external dictionary size mismatch");
                    } else {
                        size_codec.write(out, value.m_sourceSize, c);
                    }
                    ns.m_size = value.m_sourceSize;
                }
                if (*ns.m_size != value.m_sourceSize)
                    throw CLegacyException("conflicting source dictionary sizes");
                unsigned_bits(value.m_sourceSize - 1).write(out, value.m_sourceIndex, c);
                auto position = ns.m_names.find(value.m_sourceIndex);
                if (position == ns.m_names.end()) {
                    insert_name(ns, value.m_sourceIndex, value.m_name);
                    name.write(out, value.m_name, c);
                } else if (position->second != value.m_name) {
                    throw CLegacyException("conflicting source index/name assignment");
                }
                unsigned_bits(resolved.m_historicalSlots - 1).write(out, value.m_slot, c);
            }};
}
using Command = std::variant<CReference, CReference, unsigned>;
struct CRecord {
    Command m_command;
};
auto layout() {
    const CBitRecordValue<unsigned> reset{[](auto&, unsigned& value, const CContext& c) {
                                              session(c).m_namespaces = {};
                                              value = 0;
                                          },
                                          [](auto&, const unsigned& value, const CContext& c) {
                                              if (value != 0)
                                                  throw CLegacyException("invalid reset payload");
                                              session(c).m_namespaces = {};
                                          }};
    auto command = bit_variant<Command>(
        bit_bounded_integer(CBitBoundedIntegerCodec<std::uint64_t>(0, 3)),
        {bit_variant_case<0, Command>(0, reference(0)),
         bit_variant_case<1, Command>(1, reference(1)), bit_variant_case<2, Command>(2, reset)});
    CStreamRecordLayout<CRecord> result;
    result.value(
        "reference command", [](auto& record) -> auto& { return record; },
        record_bit_group<CRecord>(LSB, ZERO, bit_member("command", &CRecord::m_command, command)));
    return result;
}
CSerializationOptions fresh(std::shared_ptr<const CSourceFacts> facts_ptr) {
    CSerializationOptions opts;
    opts.formatState() = std::make_shared<CSession>(CSession{std::move(facts_ptr), {}});
    return opts;
}
// The session is operation-owned. The wrappers return only semantic results;
// on any failure the partially mutated dictionary is discarded, not reused.
std::vector<CRecord> decode(std::string_view bytes, std::shared_ptr<const CSourceFacts> facts_ptr) {
    std::istringstream in{std::string(bytes)};
    return read_records_to_eof(in, layout(), fresh(std::move(facts_ptr)));
}
std::string encode(const std::vector<CRecord>& records,
                   std::shared_ptr<const CSourceFacts> facts_ptr) {
    return encode_record_stream(records, layout(), fresh(std::move(facts_ptr)));
}
std::shared_ptr<CSourceFacts> facts(int offset = 0) {
    auto result = std::make_shared<CSourceFacts>();
    result->m_assets[0] = {{"oak", {42 + offset, 3}}, {"ash", {8 + offset, 21}}};
    result->m_assets[1] = {{"elm", {7 + offset, 1}}};
    return result;
}
void qualification() {
    const auto source_ptr = facts();
    // A[0] first + repeat, B[0] first + repeat, reset, A[4] first + repeat.
    // Independently calculated bytes: size and index at their exact bit offsets,
    // terminated names only on first use, external widths 2/0/5 bits.
    const unsigned char raw[]{0x0c, 'o',  'a',  'k',  0,   0x01, 0x10, 0x05, 'e',  'l',  'm',
                              0,    0x01, 0x02, 0x94, 'a', 's',  'h',  0,    0x14, 0x90, 0x02};
    const std::string golden(reinterpret_cast<const char*>(raw), sizeof(raw));
    const auto records = decode(golden, source_ptr);
    check(records.size() == 7);
    check(std::get<0>(records[0].m_command) == CReference{3, 0, 1, "oak", 42});
    check(std::get<0>(records[1].m_command) == std::get<0>(records[0].m_command));
    check(std::get<1>(records[2].m_command) == CReference{1, 0, 0, "elm", 7});
    check(std::get<1>(records[3].m_command) == std::get<1>(records[2].m_command));
    check(std::get<2>(records[4].m_command) == 0);
    check(std::get<0>(records[5].m_command) == CReference{5, 4, 20, "ash", 8});
    check(std::get<0>(records[6].m_command) == std::get<0>(records[5].m_command));
    check(encode(records, source_ptr) == golden && encode(records, source_ptr) == golden);
    const auto different_ptr = facts(1000);
    const auto local = decode(golden, different_ptr);
    check(std::get<0>(local[0].m_command).m_localId == 1042 &&
          encode(local, different_ptr) == golden);
    rejects([&] { (void)encode(records, different_ptr); });
    auto edited = records;
    std::get<0>(edited[1].m_command).m_slot = 2;
    auto expected = golden;
    expected[6] = '\x20';
    check(encode(edited, source_ptr) == expected);
    auto conflicting = records;
    std::get<0>(conflicting[1].m_command).m_name = "ash";
    std::get<0>(conflicting[1].m_command).m_localId = 8;
    rejects([&] { (void)encode(conflicting, source_ptr); });
    conflicting = records;
    std::get<0>(conflicting[1].m_command).m_sourceIndex = 1;
    rejects([&] { (void)encode(conflicting, source_ptr); });
    conflicting = records;
    std::get<0>(conflicting[1].m_command).m_sourceSize = 4;
    rejects([&] { (void)encode(conflicting, source_ptr); });
    auto stale_ptr = facts();
    stale_ptr->m_revision = 2;
    rejects([&] { (void)decode(golden, stale_ptr); });
    auto missing_ptr = facts();
    missing_ptr->m_assets[0].erase("oak");
    rejects([&] { (void)decode(golden, missing_ptr); });
    auto changed_ptr = facts();
    changed_ptr->m_assets[0]["ash"].m_historicalSlots = 3;
    rejects([&] { (void)encode(records, changed_ptr); });
    for (const auto& bytes :
         {std::string("\0", 1), std::string("\x18", 1), std::string("\x6c", 1), golden.substr(0, 3),
          golden.substr(0, 5), golden.substr(0, golden.size() - 1)})
        rejects([&] { (void)decode(bytes, source_ptr); });
    check(encode(decode(golden, source_ptr), source_ptr) ==
          golden); // failure didn't pollute new session
    auto fixed_ptr = facts();
    fixed_ptr->m_fixedSizes[1] = 1;
    const std::string fixed_bytes("\x01"
                                  "elm\0\x01",
                                  6);
    auto fixed = decode(fixed_bytes, fixed_ptr);
    check(fixed.size() == 2 && encode(fixed, fixed_ptr) == fixed_bytes);
}
} // namespace
int main() {
    qualification();
    std::cout << "lazy source reference tests passed\n";
}
