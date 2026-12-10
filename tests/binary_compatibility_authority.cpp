#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;

struct CAuthorityRecord : CObject {
    int m_first = 1, m_second = 2, m_extra = 3;
    LO6RS_DECLARE_CLASS(CAuthorityRecord, CObject);
};
LO6RS_BEGIN_CLASS(CAuthorityRecord, "Authority Record")
LO6RS_PROPERTY(m_first, "First", integer_type<int>());
LO6RS_PROPERTY(m_second, "Second", integer_type<int>());
LO6RS_PROFILE("older", "Older", {{"m_first", "First"}});
LO6RS_PROFILE("reordered", "Reordered", {{"m_second", "Second"}, {"m_first", "First"}});
LO6RS_PROFILE("extra", "Extra",
              {{"m_first", "First"}, {"m_second", "Second"},
               CSerializedField::adapt<CAuthorityRecord, int>(
                   "Extra", integer_type<int>(),
                   [](const CAuthorityRecord& object) { return object.m_extra; },
                   [](CAuthorityRecord& object, int value) { object.m_extra = value; })});
LO6RS_PROFILE("wrong", "Wrong",
              {CSerializedField::adapt<CAuthorityRecord, float>(
                   "First", float_type<float>(),
                   [](const CAuthorityRecord& object) { return static_cast<float>(object.m_first); },
                   [](CAuthorityRecord& object, float value) { object.m_first = static_cast<int>(value); }),
               {"m_second", "Second"}});
LO6RS_END_CLASS()

namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CError&) {
        return;
    }
    throw std::runtime_error("expected application-policy rejection");
}
std::string tree_bytes(const CCompiledBinaryFormat& format, const CAuthorityRecord& source,
                       const CContext& context = {}) {
    std::ostringstream output;
    format.writeTree(output, source, context);
    return output.str();
}
std::shared_ptr<CAuthorityRecord> read_tree(const CCompiledBinaryFormat& format,
                                           const std::string& bytes, const CContext& context = {}) {
    std::istringstream input(bytes);
    auto result_ptr = std::dynamic_pointer_cast<CAuthorityRecord>(format.readTree(input, context));
    check(result_ptr && input.rdbuf()->sgetc() == EOF, "tree reconstruction failed");
    return result_ptr;
}
void schema_authority() {
    CAuthorityRecord source;
    source.m_first = 41;
    source.m_second = 52;
    const auto& format = default_binary_format();
    CContext historical;
    historical.select(source.classInfo(), "older");
    const auto old_bytes = tree_bytes(format, source, historical);
    const auto native_bytes = tree_bytes(format, source);
    rejects([&] { read_tree(format, old_bytes); });
    CContext ignore_missing;
    ignore_missing.m_unknownFields = UnknownFieldPolicy::IGNORE;
    rejects([&] { read_tree(format, old_bytes, ignore_missing); });
    CContext approval;
    unsigned calls = 0;
    approval.m_authorizeBinarySchemaMismatch = [&](const CBinarySchemaMismatch& evidence) {
        ++calls;
        check(evidence.m_className == "CAuthorityRecord", "incorrect class identity");
        check(evidence.m_stored.size() == 1 && evidence.m_expected.size() == 2,
              "incorrect field counts");
        check(evidence.m_stored[0] == evidence.m_expected[0] &&
                  evidence.m_expected[1].m_name == "Second", "incorrect physical evidence");
        return true;
    };
    auto restored_ptr = read_tree(format, old_bytes, approval);
    check(restored_ptr->m_first == 41 && restored_ptr->m_second == 2 && calls == 1,
          "approved migration or call count incorrect");
    restored_ptr = read_tree(format, native_bytes, approval);
    check(restored_ptr->m_second == 52 && calls == 1, "matching schema invoked mismatch callback");
    restored_ptr = read_tree(format, old_bytes, approval);
    check(calls == 2, "authorization leaked across operations");
    CContext denial;
    unsigned denials = 0;
    denial.m_authorizeBinarySchemaMismatch = [&](const CBinarySchemaMismatch&) {
        ++denials;
        return false;
    };
    const auto direct = format.encodeObject(source, historical);
    CAuthorityRecord target;
    target.m_first = -19;
    target.m_second = -29;
    std::istringstream denied(direct);
    rejects([&] { format.readObject(denied, direct.size(), target, denial); });
    check(denials == 1 && target.m_first == -19 && target.m_second == -29,
          "denied direct read modified destination");
    std::istringstream accepted(direct);
    format.readObject(accepted, direct.size(), target, approval);
    check(target.m_first == 41 && target.m_second == -29 && calls == 3,
          "approved direct read did not retain absent field");
    // Explicit selection of the actual historical layout is an exact match.
    historical.m_authorizeBinarySchemaMismatch = denial.m_authorizeBinarySchemaMismatch;
    check(read_tree(format, old_bytes, historical)->m_first == 41 && denials == 1,
          "exact historical profile was treated as a mismatch");
    // An otherwise compatible reordered schema requires approval, even if a
    // profile was chosen. An exact format never relaxes its physical contract.
    CContext reordered;
    reordered.select(source.classInfo(), "reordered");
    rejects([&] { read_tree(format, native_bytes, reordered); });
    reordered.m_authorizeBinarySchemaMismatch = [](const CBinarySchemaMismatch& evidence) {
        return evidence.m_stored.size() == 2 && evidence.m_expected.size() == 2 &&
               evidence.m_stored[0] == evidence.m_expected[1] &&
               evidence.m_stored[1] == evidence.m_expected[0];
    };
    check(read_tree(format, native_bytes, reordered)->m_second == 52, "reordering failed");
    auto configuration = CBinaryConfiguration::dictionary();
    configuration.m_evolution = BinarySchemaEvolution::EXACT;
    const CCompiledBinaryFormat exact(configuration);
    rejects([&] { read_tree(exact, native_bytes, reordered); });
    // A previously enabled unknown-field policy cannot defeat callback denial.
    CContext extended;
    extended.select(source.classInfo(), "extra");
    const auto extra_bytes = tree_bytes(format, source, extended);
    CContext ignore;
    ignore.m_unknownFields = UnknownFieldPolicy::IGNORE;
    check(read_tree(format, extra_bytes, ignore)->m_second == 52, "explicit ignore failed");
    ignore.m_authorizeBinarySchemaMismatch = denial.m_authorizeBinarySchemaMismatch;
    rejects([&] { read_tree(format, extra_bytes, ignore); });
    check(denials == 2, "ignore policy bypassed denial");
    // An incompatible type is not made decodable by a positive policy response.
    CContext wrong;
    wrong.select(source.classInfo(), "wrong");
    rejects([&] { read_tree(format, tree_bytes(format, source, wrong), approval); });
    check(calls == 3, "incompatible type offered as reconcilable");
    // Graph decisions are cached only for this class within one document.
    std::ostringstream graph_output;
    format.writeGraph(graph_output, source, historical);
    std::istringstream graph_input(graph_output.str());
    rejects([&] { format.readGraph(graph_input, denial); });
    check(denials == 3, "graph read bypassed application policy");
    std::istringstream allowed_graph(graph_output.str());
    auto graph = format.readGraph(allowed_graph, approval);
    check(dynamic_cast<const CAuthorityRecord&>(graph.root()).m_first == 41 && calls == 4,
          "graph authorization failed");
}
void typed_recovery_authority() {
    CAuthorityRecord source;
    source.m_first = 41;
    const auto& format = default_binary_format();
    CContext historical;
    historical.select(source.classInfo(), "wrong");
    const auto bytes = format.encodeObject(source, historical);
    auto fresh = [] {
        CContext context;
        context.m_pAssetContext = memory::make_shared<CAssetContext>(
            CompatibilityMode::STRICT, CompatibilityMode::PERMISSIVE);
        context.m_prepareAssetRead = [](const CContext& active) {
            active.transitionCompatibility(CompatibilityMode::PERMISSIVE);
        };
        return context;
    };
    auto permitted = fresh();
    unsigned calls = 0;
    permitted.m_authorizeBinarySchemaMismatch = [&](const CBinarySchemaMismatch& evidence) {
        ++calls;
        return evidence.m_stored.size() == 2 && evidence.m_expected.size() == 2 &&
               evidence.m_stored[0].m_type.m_tag == "float" &&
               evidence.m_expected[0].m_type.m_tag == "integer";
    };
    CAuthorityRecord accepted;
    std::istringstream accepted_input(bytes);
    format.readObject(accepted_input, bytes.size(), accepted, permitted);
    check(calls == 1 && permitted.compatibilityMode() == CompatibilityMode::PERMISSIVE,
          "typed recovery was not approved");
    auto denied = fresh();
    denied.m_authorizeBinarySchemaMismatch = [&](const CBinarySchemaMismatch&) {
        ++calls;
        return false;
    };
    CAuthorityRecord target;
    target.m_first = -11;
    std::istringstream rejected_input(bytes);
    rejects([&] { format.readObject(rejected_input, bytes.size(), target, denied); });
    check(calls == 2 && target.m_first == -11 && !target.genericData() &&
              denied.compatibilityMode() == CompatibilityMode::STRICT &&
              denied.m_pAssetContext->observations().empty(),
          "denied typed recovery published object or asset state");
}
void version_authority() {
    CAuthorityRecord source;
    source.m_first = 71;
    auto configuration = CBinaryConfiguration::packed();
    configuration.m_schemas = BinarySchemaSource::VERSIONED_EXTERNAL;
    configuration.m_classVersions.emplace("CAuthorityRecord", 10);
    const CCompiledBinaryFormat original(configuration);
    const auto bytes = tree_bytes(original, source);
    configuration.m_classVersions["CAuthorityRecord"] = 11;
    const CCompiledBinaryFormat newer(configuration);
    rejects([&] { read_tree(newer, bytes); });
    CContext approval;
    unsigned calls = 0;
    approval.m_authorizeBinaryVersionMismatch = [&](const CBinaryVersionMismatch& evidence) {
        ++calls;
        return evidence.m_className == "CAuthorityRecord" && evidence.m_stored == 10 &&
               evidence.m_expected == 11;
    };
    check(read_tree(newer, bytes, approval)->m_first == 71 && calls == 1,
          "approved version alias failed");
    check(read_tree(original, bytes, approval)->m_first == 71 && calls == 1,
          "matching version invoked mismatch callback");
    approval.m_authorizeBinaryVersionMismatch = [](const CBinaryVersionMismatch&) { return false; };
    rejects([&] { read_tree(newer, bytes, approval); });
}
} // namespace

int main() {
    try {
        schema_authority();
        typed_recovery_authority();
        version_authority();
        std::cout << "Binary compatibility authority: PASS\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
