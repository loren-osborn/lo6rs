#include "configured_binary/fixture.hpp"
#include <lo6rs/binary/schema_fingerprints.hpp>

namespace {
void global_validation() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto legacy = CBinaryConfiguration::dictionary();
    const CCompiledBinaryFormat original(legacy);
    const auto old = graph_bytes(original, a);
    auto cfg = legacy;
    cfg.m_pClassDictionaryDigest = crc32_digest();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(cfg));
    cfg.m_revision = 2;
    const CCompiledBinaryFormat checked(cfg);
    const auto bytes = graph_bytes(checked, a);
    const auto info = inspect(checked, bytes);
    LO6RS_TEST_CHECK(info.m_classDictionaryEvidence.has_value());
    LO6RS_TEST_CHECK(verify_digest(*cfg.m_pClassDictionaryDigest, *info.m_classDictionaryEvidence,
        canonical_class_dictionary(info.m_classes)) == DigestVerification::MATCH);
    auto graph = load_graph(checked, bytes);
    check_graph(graph, a, b);
    LO6RS_TEST_THROWS(load_graph(checked, old));
    LO6RS_TEST_THROWS(load_graph(original, bytes));
    auto damaged = bytes;
    const auto end = static_cast<std::size_t>(info.m_sectionOffsets[2]);
    damaged.at(end - 1) ^= 1;
    LO6RS_TEST_THROWS(inspect(checked, damaged));
    LO6RS_TEST_THROWS(load_graph(checked, damaged));
    LO6RS_TEST_CHECK(graph_bytes(original, a) == old);
    auto no_digest = cfg;
    no_digest.m_pClassDictionaryDigest.reset();
    LO6RS_TEST_THROWS(load_graph(CCompiledBinaryFormat(no_digest), bytes));
    auto wrong_id = bytes;
    const auto pos = wrong_id.find(cfg.m_pClassDictionaryDigest->identity());
    LO6RS_TEST_CHECK(pos != std::string::npos);
    wrong_id.at(pos) ^= 1;
    LO6RS_TEST_THROWS(inspect(checked, wrong_id));
    const auto report = checked.readerKnowledge().analyze({});
    LO6RS_TEST_CHECK(std::find(report.m_verifiable.begin(), report.m_verifiable.end(),
        CKnowledgeKey{KnowledgeKind::CLASS_SCHEMA, "document classes"}) != report.m_verifiable.end());
    cfg = CBinaryConfiguration::packed();
    cfg.m_pClassDictionaryDigest = crc32_digest();
    cfg.m_revision = 2;
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(cfg));
}
void per_class_validation() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_revision = 2;
    cfg.m_pClassDescriptionDigest = crc32_digest();
    for (const bool global : {false, true}) {
        cfg.m_pClassDictionaryDigest = global ? crc32_digest() : nullptr;
        const CCompiledBinaryFormat format(cfg);
        const auto bytes = graph_bytes(format, a);
        const auto info = inspect(format, bytes);
        LO6RS_TEST_CHECK(info.m_classDictionaryEvidence.has_value() == global);
        LO6RS_TEST_CHECK(info.m_classDescriptionEvidence.size() == info.m_classes.size());
        for (std::size_t i = 0; i < info.m_classes.size(); ++i)
            LO6RS_TEST_CHECK(verify_digest(*cfg.m_pClassDescriptionDigest,
                info.m_classDescriptionEvidence.at(info.m_classes[i].m_name),
                canonical_class_description(info.m_classes, i)) == DigestVerification::MATCH);
        auto graph = load_graph(format, bytes);
        check_graph(graph, a, b);
        auto broken = bytes;
        broken.at(static_cast<std::size_t>(info.m_sectionOffsets[2]) - 1) ^= 1;
        LO6RS_TEST_THROWS(inspect(format, broken));
        LO6RS_TEST_THROWS(load_graph(format, broken));
    }
    cfg.m_revision = 1;
    cfg.m_pClassDictionaryDigest.reset();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(cfg));
}
}
int main() try {
    global_validation();
    per_class_validation();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
