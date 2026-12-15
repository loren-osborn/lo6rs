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
              {{"m_first", "First"},
               {"m_second", "Second"},
               CSerializedField::adapt<CAuthorityRecord, int>(
                   "Extra", integer_type<int>(),
                   [](const CAuthorityRecord& object) { return object.m_extra; },
                   [](CAuthorityRecord& object, int value) { object.m_extra = value; })});
LO6RS_PROFILE(
    "wrong", "Wrong",
    {CSerializedField::adapt<CAuthorityRecord, float>(
         "First", float_type<float>(),
         [](const CAuthorityRecord& object) { return static_cast<float>(object.m_first); },
         [](CAuthorityRecord& object, float value) { object.m_first = static_cast<int>(value); }),
     {"m_second", "Second"}});
LO6RS_END_CLASS()

struct CAuthorityBooleanRecord : CObject {
    int m_value = 1;
    bool m_bEnabled = true;
    LO6RS_DECLARE_CLASS(CAuthorityBooleanRecord, CObject);
};
LO6RS_BEGIN_CLASS(CAuthorityBooleanRecord, "Authority Boolean Record")
LO6RS_PROPERTY(m_value, "Value", integer_type<int>());
LO6RS_PROPERTY(m_bEnabled, "Enabled", boolean_type());
LO6RS_END_CLASS()

namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected application-policy rejection");
}
template <class Action> void rejects_version(Action action) {
    try {
        action();
    } catch (const CLegacyException& error) {
        check(error.code() == ErrorCode::BINARY_VERSION_MISMATCH,
              "version mismatch lost structured error code");
        return;
    }
    throw std::runtime_error("expected external version mismatch");
}
std::string tree_bytes(const CCompiledBinaryFormat& format, const CAuthorityRecord& source,
                       const CContext& context = {}) {
    std::ostringstream output;
    format.writeTree(output, source, context);
    return output.str();
}
std::shared_ptr<CAuthorityRecord> read_tree(const CCompiledBinaryFormat& format,
                                            const std::string& bytes,
                                            const CContext& context = {}) {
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
    historical.select(source.GetClassInfo(), "older");
    const auto old_bytes = tree_bytes(format, source, historical);
    const auto native_bytes = tree_bytes(format, source);
    rejects([&] { read_tree(format, old_bytes); });
    CContext ignore_missing;
    ignore_missing.policy().m_unknownFields = UnknownFieldPolicy::IGNORE;
    rejects([&] { read_tree(format, old_bytes, ignore_missing); });
    CContext approval;
    unsigned calls = 0;
    approval.policy().m_authorizeBinarySchemaMismatch = [&](const CBinarySchemaMismatch& evidence) {
        ++calls;
        check(evidence.m_className == "CAuthorityRecord", "incorrect class identity");
        check(evidence.m_stored.size() == 1 && evidence.m_expected.size() == 2,
              "incorrect field counts");
        check(evidence.m_stored[0] == evidence.m_expected[0] &&
                  evidence.m_expected[1].m_name == "Second",
              "incorrect physical evidence");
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
    denial.policy().m_authorizeBinarySchemaMismatch = [&](const CBinarySchemaMismatch&) {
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
    historical.policy().m_authorizeBinarySchemaMismatch =
        denial.policy().m_authorizeBinarySchemaMismatch;
    check(read_tree(format, old_bytes, historical)->m_first == 41 && denials == 1,
          "exact historical profile was treated as a mismatch");
    // A selected shim is exclusive even when reconciliation is possible.
    CContext reordered;
    reordered.select(source.GetClassInfo(), "reordered");
    rejects([&] { read_tree(format, native_bytes, reordered); });
    reordered.policy().m_authorizeBinarySchemaMismatch = [](const CBinarySchemaMismatch& evidence) {
        return evidence.m_stored.size() == 2 && evidence.m_expected.size() == 2 &&
               evidence.m_stored[0] == evidence.m_expected[1] &&
               evidence.m_stored[1] == evidence.m_expected[0];
    };
    rejects([&] { read_tree(format, native_bytes, reordered); });
    check(read_tree(format, tree_bytes(format, source, reordered), reordered)->m_second == 52,
          "selected reordered shim failed");
    CContext permissive_shim;
    permissive_shim.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    permissive_shim.select(source.GetClassInfo(), "older");
    permissive_shim.policy().m_authorizeBinarySchemaMismatch =
        [](const CBinarySchemaMismatch&) -> bool {
        throw std::runtime_error("shim mismatch must not offer native fallback");
    };
    rejects([&] { read_tree(format, native_bytes, permissive_shim); });
    check(read_tree(format, old_bytes, permissive_shim)->m_first == 41,
          "matching shim rejected in permissive mode");
    CAuthorityRecord target_shim;
    target_shim.m_first = -1;
    std::ostringstream native_text;
    write_object(native_text, source, lo6rs::serialization::format<CText>());
    std::istringstream native_input(native_text.str());
    rejects([&] {
        read_object(native_input, target_shim, lo6rs::serialization::format<CText>(),
                    permissive_shim);
    });
    check(target_shim.m_first == -1, "native-only Text modified shim destination");
    CContext ignoring_shim;
    ignoring_shim.select(source.GetClassInfo(), "older");
    ignoring_shim.policy().m_unknownFields = UnknownFieldPolicy::IGNORE;
    std::istringstream ignored_input(native_text.str());
    rejects([&] {
        read_object(ignored_input, target_shim, lo6rs::serialization::format<CText>(),
                    ignoring_shim);
    });
    auto configuration = CBinaryConfiguration::dictionary();
    configuration.m_evolution = BinarySchemaEvolution::EXACT;
    const CCompiledBinaryFormat exact(configuration);
    rejects([&] { read_tree(exact, native_bytes, reordered); });
    // Explicit unknown-field policy is authorization; no duplicate callback.
    CContext extended;
    extended.select(source.GetClassInfo(), "extra");
    const auto extra_bytes = tree_bytes(format, source, extended);
    CContext ignore;
    ignore.policy().m_unknownFields = UnknownFieldPolicy::IGNORE;
    check(read_tree(format, extra_bytes, ignore)->m_second == 52, "explicit ignore failed");
    ignore.policy().m_authorizeBinarySchemaMismatch =
        denial.policy().m_authorizeBinarySchemaMismatch;
    check(read_tree(format, extra_bytes, ignore)->m_second == 52 && denials == 1,
          "already authorized unknown field invoked mismatch callback");
    // An incompatible type is not made decodable by a positive policy response.
    CContext wrong;
    wrong.select(source.GetClassInfo(), "wrong");
    rejects([&] { read_tree(format, tree_bytes(format, source, wrong), approval); });
    check(calls == 3, "incompatible type offered as reconcilable");
    // Graph decisions are cached only for this class within one document.
    std::ostringstream graph_output;
    format.writeGraph(graph_output, source, historical);
    std::istringstream graph_input(graph_output.str());
    rejects([&] { format.readGraph(graph_input, denial); });
    check(denials == 2, "graph read bypassed application policy");
    std::istringstream allowed_graph(graph_output.str());
    auto graph = format.readGraph(allowed_graph, approval);
    check(dynamic_cast<const CAuthorityRecord&>(graph.root()).m_first == 41 && calls == 4,
          "graph authorization failed");
}
void mode_authority() {
    CAuthorityRecord source;
    source.m_first = 41;
    const auto& format = default_binary_format();
    CContext older;
    older.select(source.GetClassInfo(), "older");
    const auto bytes = tree_bytes(format, source, older);
    CContext reader;
    reader.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(
        CompatibilityMode::STRICT, CompatibilityMode::PERMISSIVE);
    unsigned calls = 0;
    reader.policy().m_authorizeBinarySchemaMismatch = [&](const CBinarySchemaMismatch&) {
        ++calls;
        return false;
    };
    rejects([&] { read_tree(format, bytes, reader); });
    check(calls == 1 && reader.compatibilityMode() == CompatibilityMode::STRICT,
          "ceiling granted permission or reader changed mode");
    reader.knowledge().m_pAssetContext->transitionTo(CompatibilityMode::TRANSLATED);
    rejects([&] { read_tree(format, bytes, reader); });
    check(calls == 2 && reader.compatibilityMode() == CompatibilityMode::TRANSLATED,
          "translated mode implicitly permitted discovery");
    reader.knowledge().m_pAssetContext->transitionTo(CompatibilityMode::PERMISSIVE);
    auto restored_ptr = read_tree(format, bytes, reader);
    check(restored_ptr->m_first == 41 && restored_ptr->m_second == 2 && calls == 2,
          "permissive mode requested redundant known-field approval");
    CContext reordered;
    reordered.select(source.GetClassInfo(), "reordered");
    restored_ptr = read_tree(format, tree_bytes(format, source, reordered), reader);
    check(restored_ptr->m_first == 41 && restored_ptr->m_second == 2 && calls == 2,
          "permissive mode requested redundant reordered-field approval");
    CContext narrow;
    narrow.policy().m_bAllowBinaryKnownFieldMismatch = true;
    narrow.policy().m_authorizeBinarySchemaMismatch =
        reader.policy().m_authorizeBinarySchemaMismatch;
    check(read_tree(format, bytes, narrow)->m_first == 41 && calls == 2,
          "explicit known-field policy requested redundant approval");
    check(narrow.compatibilityMode() == CompatibilityMode::STRICT,
          "narrow authorization changed the mode");
    std::istringstream strict_input(bytes);
    rejects([&] { format.readTreeStrict(strict_input, narrow); });
    std::istringstream permissive_input(bytes);
    auto permissive_ptr = default_stream_binary().readTreePermissive(permissive_input, CContext{});
    check(dynamic_cast<const CAuthorityRecord&>(*permissive_ptr).m_first == 41,
          "explicit permissive entry point did not authorize known-field reconciliation");
    auto configuration = CBinaryConfiguration::dictionary();
    configuration.m_evolution = BinarySchemaEvolution::EXACT;
    const CCompiledBinaryFormat exact(configuration);
    rejects([&] { read_tree(exact, bytes, reader); });
    check(calls == 2, "permissive mode waived an exact physical contract");
}
void typed_recovery_authority() {
    CAuthorityRecord source;
    source.m_first = 41;
    const auto& format = default_binary_format();
    CContext historical;
    historical.select(source.GetClassInfo(), "wrong");
    const auto bytes = format.encodeObject(source, historical);
    auto fresh = [] {
        CContext context;
        context.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(
            CompatibilityMode::STRICT, CompatibilityMode::PERMISSIVE);
        context.policy().m_prepareAssetRead = [](const CContext& active) {
            active.transitionCompatibility(CompatibilityMode::PERMISSIVE);
        };
        return context;
    };
    auto permitted = fresh();
    unsigned calls = 0;
    permitted.policy().m_authorizeBinarySchemaMismatch = [&](const CBinarySchemaMismatch&) {
        ++calls;
        return false;
    };
    CAuthorityRecord accepted;
    std::istringstream accepted_input(bytes);
    format.readObject(accepted_input, bytes.size(), accepted, permitted);
    check(calls == 0 && permitted.compatibilityMode() == CompatibilityMode::PERMISSIVE &&
              accepted.genericData(),
          "permissive typed recovery requested redundant approval");
    auto denied = fresh();
    denied.policy().m_prepareAssetRead = {};
    CAuthorityRecord target;
    target.m_first = -11;
    std::istringstream rejected_input(bytes);
    rejects([&] { format.readObject(rejected_input, bytes.size(), target, denied); });
    check(target.m_first == -11 && !target.genericData() &&
              denied.compatibilityMode() == CompatibilityMode::STRICT &&
              denied.knowledge().m_pAssetContext->observations().empty(),
          "unapproved typed recovery published object or asset state");
    auto malformed = fresh();
    std::istringstream truncated(bytes.substr(0, bytes.size() - 1));
    rejects([&] { format.readObject(truncated, bytes.size(), target, malformed); });
    check(target.m_first == -11 && !target.genericData() &&
              malformed.compatibilityMode() == CompatibilityMode::STRICT &&
              malformed.knowledge().m_pAssetContext->observations().empty(),
          "failed read published an application-requested transition");
}
void incompatible_provenance() {
    CAuthorityRecord source;
    auto generic_ptr = std::make_unique<CGenericData>();
    generic_ptr->m_pStreamProvenance = std::make_shared<COpaqueStreamProvenance>();
    source.replaceGenericData(std::move(generic_ptr));
    std::ostringstream output;
    rejects([&] { default_binary_format().writeTree(output, source); });
    check(output.str().empty(), "unrecognized provenance published bytes");
    check(source.genericData()->m_pStreamProvenance != nullptr,
          "failed recovery changed source provenance");
}
void boolean_authority() {
    CAuthorityBooleanRecord source;
    source.m_value = 71;
    const CCompiledBinaryFormat format(CBinaryConfiguration::packed());
    auto bytes = format.encodeObject(source);
    check(!bytes.empty() && bytes.back() == '\x01', "unexpected Boolean fixture layout");
    bytes.back() = '\x02';
    CAuthorityBooleanRecord target;
    target.m_value = -19;
    unsigned calls = 0;
    CContext c;
    c.policy().m_resolveInvalidBinaryBoolean =
        [&](const CInvalidBoolean& evidence) -> std::optional<bool> {
        ++calls;
        check(evidence.m_stored == 2 && evidence.m_fieldName == "Enabled",
              "incorrect Boolean recovery evidence");
        return std::nullopt;
    };
    std::istringstream denied(bytes);
    rejects([&] { format.readObject(denied, bytes.size(), target, c); });
    check(calls == 1 && target.m_value == -19 && target.m_bEnabled,
          "denied Boolean repair did not roll back earlier fields");
    c.policy().m_resolveInvalidBinaryBoolean = [&](const CInvalidBoolean&) -> std::optional<bool> {
        ++calls;
        return false;
    };
    std::istringstream strict(bytes);
    rejects([&] { format.readObjectStrict(strict, bytes.size(), target, c); });
    check(calls == 1 && target.m_value == -19 && target.m_bEnabled,
          "strict reader accepted Boolean repair policy");
    std::istringstream accepted(bytes);
    format.readObject(accepted, bytes.size(), target, c);
    check(calls == 2 && target.m_value == 71 && !target.m_bEnabled,
          "authorized Boolean repair failed");
    // Value-only probes must never repair input as evidence of a lossless match.
    check(!serialization::detail::value_probe_context(c).policy().m_resolveInvalidBinaryBoolean,
          "speculative value probe inherited repair callback");
    // A configured physical Boolean binding is authoritative, not subject to
    // the native one-byte recovery policy.
    auto configuration = CBinaryConfiguration::packed();
    configuration.m_valueComponents = CStreamValueConfiguration::packed();
    configuration.m_valueComponents->m_pBooleans =
        integer_boolean(little_endian_integer(), 1, 0, 1);
    const CCompiledBinaryFormat configured(configuration);
    std::istringstream custom(bytes);
    rejects([&] { configured.readObject(custom, bytes.size(), target, c); });
    check(calls == 2 && target.m_value == 71 && !target.m_bEnabled,
          "custom Boolean codec invoked native recovery");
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
    rejects_version([&] { read_tree(newer, bytes); });
    CContext permissive;
    permissive.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    // This external positional profile rejects preservation before reading the version.
    rejects([&] { read_tree(newer, bytes, permissive); });
    CContext approval;
    unsigned calls = 0;
    approval.policy().m_authorizeBinaryVersionMismatch =
        [&](const CBinaryVersionMismatch& evidence) {
            ++calls;
            return evidence.m_className == "CAuthorityRecord" && evidence.m_stored == 10 &&
                   evidence.m_expected == 11;
        };
    check(read_tree(newer, bytes, approval)->m_first == 71 && calls == 1,
          "approved version alias failed");
    check(read_tree(original, bytes, approval)->m_first == 71 && calls == 1,
          "matching version invoked mismatch callback");
    approval.policy().m_authorizeBinaryVersionMismatch = [](const CBinaryVersionMismatch&) {
        return false;
    };
    rejects_version([&] { read_tree(newer, bytes, approval); });
}
} // namespace

int main() {
    try {
        schema_authority();
        mode_authority();
        typed_recovery_authority();
        incompatible_provenance();
        version_authority();
        boolean_authority();
        std::cout << "Binary compatibility authority: PASS\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
