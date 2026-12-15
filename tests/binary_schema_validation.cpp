#include "configured_binary/fixture.hpp"
#include <lo6rs/binary/schema_fingerprints.hpp>
#include <lo6rs/binary/class_dictionary_storage.hpp>
#include <lo6rs/stream/base64.hpp>
#include <lo6rs/stream/framed_values.hpp>
#include <lo6rs/stream/wire_dictionary.hpp>
#include <lo6rs/stream/wire_graph.hpp>
#include <lo6rs/stream/wire_mixed_recording.hpp>
#include <lo6rs/stream/wire_capture.hpp>
#include <lo6rs/stream/wire_reconciliation_dictionaries.hpp>
#include <lo6rs/stream/wire_reconciliation_messages.hpp>

namespace {
void stored_class_dictionary() {
    auto codec_ptr = std::make_shared<const CStoredClassDictionaryCodec>(
        decimal_index(), framed_string(base64_field(quoted_field())));
    const memory::Vector<CBinaryClassLayout> sample{
        {"A", std::nullopt, {{"x", {"integer", {"4", "signed"}, {}}}}},
        {"B", 0, {{"y", {"sequence", {}, {{"string", {}, {}}}}}}}};
    const auto bytes = codec_ptr->encode(sample);
    LO6RS_TEST_CHECK(codec_ptr->representation() == StreamRepresentation::TEXT_COMPATIBLE);
    const auto decoded = codec_ptr->decode(bytes);
    LO6RS_TEST_CHECK(canonical_class_dictionary(decoded) == canonical_class_dictionary(sample));
    LO6RS_TEST_CHECK(codec_ptr->encode(decoded) == bytes);
    const auto simple = CStoredClassDictionaryCodec(decimal_index(), quoted_string());
    LO6RS_TEST_CHECK(simple.encode({{"A", std::nullopt, {}}}) == "1;\"A\"0;0;");
    std::istringstream in(bytes + "following");
    LO6RS_TEST_CHECK(canonical_class_dictionary(codec_ptr->read(in, bytes.size())) ==
                         canonical_class_dictionary(sample) &&
                     in.peek() == 'f');
    for (std::size_t i = 0; i < bytes.size(); ++i)
        LO6RS_TEST_THROWS(codec_ptr->decode(std::string_view(bytes).substr(0, i)));
    LO6RS_TEST_THROWS(codec_ptr->decode(bytes + "x"));
    LO6RS_TEST_THROWS(simple.decode("1;\"A\"1;0;"));
    LO6RS_TEST_THROWS(simple.decode("2;\"A\"0;0;\"A\"0;0;"));
    auto invalid = sample;
    invalid[1].m_parent = 1;
    LO6RS_TEST_THROWS(codec_ptr->encode(invalid));
    invalid = sample;
    invalid[1].m_properties[0].m_name = "x";
    LO6RS_TEST_THROWS(codec_ptr->encode(invalid));
    invalid = sample;
    invalid[1].m_properties[0].m_type.m_tag.clear();
    LO6RS_TEST_THROWS(codec_ptr->encode(invalid));
    CContext limits;
    limits.limits().m_maxDepth = 1;
    LO6RS_TEST_THROWS(codec_ptr->encode(sample, limits));
    LO6RS_TEST_THROWS(codec_ptr->decode(bytes, limits));
    limits = {};
    limits.limits().m_maxCollection = 1;
    LO6RS_TEST_THROWS(codec_ptr->encode(sample, limits));
    LO6RS_TEST_THROWS(codec_ptr->decode(bytes, limits));
    limits = {};
    limits.limits().m_maxString = 1;
    LO6RS_TEST_THROWS(codec_ptr->encode(sample, limits));
    LO6RS_TEST_THROWS(codec_ptr->decode(bytes, limits));
    LO6RS_TEST_THROWS(CStoredClassDictionaryCodec(decimal_index(), dictionary_string()));
    // An individually bounded class can still exceed the collection limit
    // once inherited properties are included.
    const memory::Vector<CBinaryClassLayout> inherited{
        {"A", std::nullopt, {{"x", {"int", {}, {}}}, {"y", {"int", {}, {}}}}},
        {"B", 0, {{"z", {"int", {}, {}}}}}};
    const auto inherited_bytes = simple.encode(inherited);
    limits = {};
    limits.limits().m_maxCollection = 2;
    LO6RS_TEST_THROWS(simple.encode(inherited, limits));
    LO6RS_TEST_THROWS(simple.decode(inherited_bytes, limits));
    // Validation must finish before publishing to the caller's stream.
    std::ostringstream staged;
    staged << "prefix";
    LO6RS_TEST_THROWS(simple.write(staged, inherited, limits));
    LO6RS_TEST_CHECK(staged.str() == "prefix");
    simple.write(staged, inherited);
    LO6RS_TEST_CHECK(staged.str() == "prefix" + inherited_bytes);
    std::ostringstream failed;
    failed.setstate(std::ios::badbit);
    LO6RS_TEST_THROWS(simple.write(failed, inherited));
    std::istringstream failed_input(inherited_bytes);
    failed_input.setstate(std::ios::badbit);
    LO6RS_TEST_THROWS(simple.read(failed_input, inherited_bytes.size()));
    limits = {};
    limits.limits().m_maxGraphBytes = inherited_bytes.size() - 1;
    std::istringstream excessive(inherited_bytes + "!");
    LO6RS_TEST_THROWS(simple.read(excessive, inherited_bytes.size(), limits));
    LO6RS_TEST_CHECK(excessive.peek() == inherited_bytes.front());
    LO6RS_TEST_THROWS(simple.decode(inherited_bytes, limits));
    LO6RS_TEST_THROWS(simple.decode("1;\"\"0;0;"));
    LO6RS_TEST_THROWS(simple.decode("1;\"A\"0;1;\"x\"\"\"0;0;"));
    LO6RS_TEST_THROWS(simple.decode("1;\"A\"0;1;\"\"\"int\"0;0;"));
    LO6RS_TEST_THROWS(stored_class_dictionary_provider({}, {}));
    std::optional<std::string> available = bytes;
    auto provider =
        stored_class_dictionary_provider(codec_ptr, [&](const CContext&) { return available; });
    LO6RS_TEST_CHECK(canonical_class_dictionary(*provider({})) ==
                     canonical_class_dictionary(sample));
    available.reset();
    LO6RS_TEST_CHECK(!provider({}));
    available = "invalid";
    LO6RS_TEST_THROWS(provider({}));

    // The document contains only digest evidence; both shared dictionaries are
    // encoded using standalone text-compatible codecs selected by the host.
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const CCompiledBinaryFormat original(CBinaryConfiguration::dictionary());
    const auto info = inspect(original, graph_bytes(original, a));
    available = codec_ptr->encode(info.m_classes);
    const auto string_ptr = std::make_shared<const CStoredStringDictionaryCodec>(
        decimal_index(), framed_string(base64_field(quoted_field())));
    std::optional<std::string> strings = string_ptr->encode(info.m_strings);
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_revision = 4;
    cfg.m_externalClasses = provider;
    cfg.m_pClassDictionaryDigest = crc32_digest();
    cfg.m_externalStrings =
        stored_string_dictionary_provider(string_ptr, [&](const CContext&) { return strings; });
    cfg.m_pStringDictionaryDigest = crc32_digest();
    const CCompiledBinaryFormat external(cfg);
    const auto document = graph_bytes(external, a);
    auto graph = load_graph(external, document);
    check_graph(graph, a, b);
    auto altered = info.m_classes;
    altered.push_back({"Unused", std::nullopt, {}});
    available = codec_ptr->encode(altered);
    LO6RS_TEST_THROWS(load_graph(external, document));
    available = codec_ptr->encode(info.m_classes);
    strings.reset();
    LO6RS_TEST_THROWS(load_graph(external, document));
}
// The versioned, self-describing candidate is an explicit selection. Existing
// readers continue to require their agreed physical revision.
void self_describing_profile() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto legacy = graph_bytes(default_binary_format(), a);
    const auto config = CBinaryConfiguration::selfDescribing();
    const CCompiledBinaryFormat candidate(config);
    const auto bytes = graph_bytes(candidate, a);
    LO6RS_TEST_CHECK(bytes.substr(0, 8) == std::string("LO6B\x05\0\0\0", 8));
    const auto info = inspect(candidate, bytes);
    LO6RS_TEST_CHECK(!info.m_strings.empty() && !info.m_classes.empty() &&
                     info.m_classDictionaryEvidence && info.m_dynamicVocabularyEvidence &&
                     info.m_classDescriptionEvidence.size() == info.m_classes.size());
    LO6RS_TEST_CHECK(candidate.readerKnowledge().analyze({}).complete());
    auto graph = load_graph(candidate, bytes);
    check_graph(graph, a, b);
    LO6RS_TEST_THROWS(load_graph(candidate, legacy));
    LO6RS_TEST_THROWS(load_graph(default_binary_format(), bytes));
    LO6RS_TEST_CHECK(graph_bytes(default_binary_format(), a) == legacy);
    auto corrupt = bytes;
    corrupt.at(static_cast<std::size_t>(info.m_sectionOffsets[2]) - 1) ^= 1;
    LO6RS_TEST_THROWS(inspect(candidate, corrupt));
    LO6RS_TEST_THROWS(load_graph(candidate, corrupt));
    CEntry leaf, decoded;
    leaf.m_number = -7;
    const auto direct = candidate.encodeObject(leaf);
    std::istringstream input(direct);
    candidate.readObjectStrict(input, direct.size(), decoded);
    LO6RS_TEST_CHECK(decoded.m_number == -7 && decoded.m_words == leaf.m_words);
    std::ostringstream tree;
    candidate.writeTree(tree, leaf);
    std::istringstream tree_input(tree.str());
    auto tree_root = candidate.readTreeStrict(tree_input);
    LO6RS_TEST_CHECK(dynamic_cast<const CEntry&>(*tree_root).m_number == -7);
    const CObject* roots[]{&leaf};
    const auto forest = candidate.encodeTreeSection(roots);
    std::istringstream forest_input(forest);
    auto trees = candidate.readTreeSectionStrict(forest_input, forest.size());
    LO6RS_TEST_CHECK(trees.size() == 1 &&
                     dynamic_cast<const CEntry&>(*trees.front()).m_number == -7);
}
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
                                   canonical_class_dictionary(info.m_classes)) ==
                     DigestVerification::MATCH);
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
                               CKnowledgeKey{KnowledgeKind::CLASS_SCHEMA, "document classes"}) !=
                     report.m_verifiable.end());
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
            LO6RS_TEST_CHECK(
                verify_digest(*cfg.m_pClassDescriptionDigest,
                              info.m_classDescriptionEvidence.at(info.m_classes[i].m_name),
                              canonical_class_description(info.m_classes, i)) ==
                DigestVerification::MATCH);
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
void external_class_validation() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    auto cfg = CBinaryConfiguration::packed();
    cfg.m_magic = "LO6B";
    cfg.m_revision = 2;
    cfg.m_sections = {BinarySection::CLASSES, BinarySection::OBJECTS};
    cfg.m_pClassDescriptionDigest = crc32_digest();
    const CCompiledBinaryFormat format(cfg);
    const auto bytes = graph_bytes(format, a);
    const auto info = inspect(format, bytes);
    LO6RS_TEST_CHECK(info.m_classes.empty() && info.m_classDescriptionEvidence.empty());
    LO6RS_TEST_CHECK(info.m_unverifiedClassDescriptionEvidence.size() == 1);
    LO6RS_TEST_CHECK(info.m_unverifiedClassDescriptionEvidence.contains("Entry"));
    auto graph = load_graph(format, bytes);
    check_graph(graph, a, b);
    CContext reordered;
    reordered.select(CEntry::GetStaticClassInfo(), "reordered");
    LO6RS_TEST_THROWS(load_graph(format, bytes, reordered));
    auto broken = bytes;
    broken.at(static_cast<std::size_t>(info.m_sectionOffsets[2]) - 1) ^= 1;
    LO6RS_TEST_CHECK(inspect(format, broken).m_unverifiedClassDescriptionEvidence.size() == 1);
    LO6RS_TEST_THROWS(load_graph(format, broken));
    // A valid evidence table can lack a required class: retain only the count.
    auto missing = bytes;
    const auto begin = static_cast<std::size_t>(info.m_sectionOffsets[1]);
    const auto end = static_cast<std::size_t>(info.m_sectionOffsets[2]);
    missing.erase(begin + 4, end - begin - 4);
    for (std::size_t i = 0; i < 4; ++i)
        missing.at(begin + i) = 0;
    patch64(missing, 28, begin + 4);
    patch64(missing, 36, missing.size());
    LO6RS_TEST_CHECK(inspect(format, missing).m_unverifiedClassDescriptionEvidence.empty());
    LO6RS_TEST_THROWS(load_graph(format, missing));
    const auto report = format.readerKnowledge().analyze({});
    LO6RS_TEST_CHECK(!report.complete());
    LO6RS_TEST_CHECK(
        !report.has({{KnowledgeKind::CLASS_SCHEMA, "document classes"}, KnowledgeFidelity::EXACT}));
    CTreeRoot root, destination;
    root.m_embedded.m_number = 37;
    destination.m_embedded.m_number = -1;
    const auto direct = format.encodeObject(root);
    std::istringstream bad_input(direct);
    LO6RS_TEST_THROWS(format.readObject(bad_input, direct.size(), destination, reordered));
    LO6RS_TEST_CHECK(destination.m_embedded.m_number == -1);
    std::istringstream input(direct);
    format.readObject(input, direct.size(), destination);
    LO6RS_TEST_CHECK(destination.m_embedded.m_number == 37);
    cfg.m_sections = {BinarySection::OBJECTS};
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(cfg));
}
void negotiated_string_dictionary() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto& legacy = default_binary_format();
    auto entries = inspect(legacy, graph_bytes(legacy, a)).m_strings;
    std::reverse(entries.begin(), entries.end());
    entries.emplace_back("unused negotiated string");
    auto cfg = CBinaryConfiguration::selfDescribing();
    cfg.m_pStringDictionaryDigest = crc32_digest();
    cfg.m_externalStrings = [&](const CContext&) -> std::optional<memory::Vector<std::string>> {
        return entries;
    };
    const auto expected = graph_bytes(CCompiledBinaryFormat(cfg), a);
    auto stored_ptr =
        std::make_shared<const CStoredStringDictionaryCodec>(decimal_index(), quoted_string());
    const CWireStringDictionaryContract contract("document strings", stored_ptr, crc32_digest());
    for (bool matching_bool : {false, true}) {
        auto sender_ptr = std::make_shared<CWireStringDictionaryAuthority>(contract, entries);
        auto receiver_ptr = std::make_shared<CWireStringDictionaryReceiver>(
            contract, matching_bool ? std::optional{entries} : std::nullopt);
        cfg.m_externalStrings = negotiated_string_dictionary_provider(sender_ptr);
        const CCompiledBinaryFormat writer(cfg);
        cfg.m_externalStrings = negotiated_string_dictionary_provider(receiver_ptr);
        const CCompiledBinaryFormat reader(cfg);
        std::ostringstream out;
        LO6RS_TEST_THROWS(writer.writeGraph(out, a));
        LO6RS_TEST_CHECK(out.str().empty());
        LO6RS_TEST_THROWS(load_graph(reader, expected));
        const auto offer = sender_ptr->offer();
        const auto reply = receiver_ptr->answer(offer);
        LO6RS_TEST_CHECK(reply.m_decision == (matching_bool ? WireDictionaryDecision::MATCH
                                                            : WireDictionaryDecision::REQUEST));
        auto transfer = sender_ptr->respond(reply);
        if (transfer) {
            LO6RS_TEST_THROWS(writer.writeGraph(out, a));
            LO6RS_TEST_CHECK(out.str().empty());
            LO6RS_TEST_THROWS(load_graph(reader, expected));
            sender_ptr->confirm(receiver_ptr->accept(*transfer));
        }
        writer.writeGraph(out, a);
        LO6RS_TEST_CHECK(out.str() == expected &&
                         out.str().find("unused negotiated string") == std::string::npos);
        auto graph = load_graph(reader, out.str());
        check_graph(graph, a, b);
        LO6RS_TEST_CHECK(inspect(reader, out.str()).m_strings == entries);
        // A prepared format owns the provider and thereby retains the completed session.
        sender_ptr.reset();
        receiver_ptr.reset();
        auto retained = load_graph(reader, graph_bytes(writer, a));
        check_graph(retained, a, b);
    }
    LO6RS_TEST_THROWS(negotiated_string_dictionary_provider(
        std::shared_ptr<const CWireStringDictionaryAuthority>{}));
    LO6RS_TEST_THROWS(negotiated_string_dictionary_provider(
        std::shared_ptr<const CWireStringDictionaryReceiver>{}));
}
void reconciled_string_dictionary() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto& legacy = default_binary_format();
    auto entries = inspect(legacy, graph_bytes(legacy, a)).m_strings;
    auto candidate = entries;
    candidate.pop_back();
    candidate.emplace_back("surplus candidate entry");
    std::reverse(entries.begin(), entries.end());
    const CWireReconciliationContract contract("strings", crc32_digest());
    auto sender_ptr = std::make_shared<CWireReconciliationAuthority>(
        contract, reconciliation_string_entries(entries));
    auto receiver_ptr = std::make_shared<CWireReconciliationReceiver>(
        contract, reconciliation_string_entries(candidate));
    auto cfg = CBinaryConfiguration::selfDescribing();
    cfg.m_pStringDictionaryDigest = crc32_digest();
    cfg.m_externalStrings = reconciled_string_dictionary_provider(sender_ptr);
    const CCompiledBinaryFormat writer(cfg);
    cfg.m_externalStrings = reconciled_string_dictionary_provider(receiver_ptr);
    const CCompiledBinaryFormat reader(cfg);
    std::ostringstream out;
    LO6RS_TEST_THROWS(writer.writeGraph(out, a));
    LO6RS_TEST_CHECK(out.str().empty());
    const CWireReconciliationCodec codec(contract);
    sender_ptr->start(receiver_ptr->answer(sender_ptr->offer()));
    while (sender_ptr->hasQueries()) {
        auto batch =
            std::get<CWireReconciliationBatch>(codec.decode(codec.encode(sender_ptr->nextBatch())));
        auto reply = receiver_ptr->answer(batch);
        sender_ptr->receive(std::get<CWireReconciliationReply>(codec.decode(codec.encode(reply))));
    }
    auto patch =
        std::get<CWireReconciliationPatch>(codec.decode(codec.encode(sender_ptr->patch())));
    LO6RS_TEST_CHECK(patch.m_updates.size() == 1);
    auto confirmation = receiver_ptr->accept(patch);
    LO6RS_TEST_THROWS(writer.writeGraph(out, a));
    sender_ptr->confirm(confirmation);
    writer.writeGraph(out, a);
    auto graph = load_graph(reader, out.str());
    check_graph(graph, a, b);
    auto expected = entries;
    std::sort(expected.begin(), expected.end(), reconciliation_detail::less);
    LO6RS_TEST_CHECK(inspect(reader, out.str()).m_strings == expected);
}
void mixed_graph_channel() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    b.m_number = 91;
    const auto& legacy = default_binary_format();
    const auto info = inspect(legacy, graph_bytes(legacy, a));
    auto candidate = info.m_classes;
    for (auto& cls : candidate)
        if (cls.m_name == "Base")
            cls.m_properties.front().m_name = "old-number";
    const CWireStringDictionaryContract strings(
        "strings",
        std::make_shared<const CStoredStringDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    auto sender = std::make_shared<CWireMixedAuthority>(CWireMixedAuthority::Subjects{
        std::make_shared<CWireStringDictionaryAuthority>(strings, info.m_strings),
        std::make_shared<CWireReconciledClassAuthority>("classes", crc32_digest(),
                                                        info.m_classes)});
    auto subjects = [&] {
        return CWireMixedReceiver::Subjects{
            std::make_shared<CWireStringDictionaryReceiver>(strings),
            std::make_shared<CWireReconciledClassReceiver>("classes", crc32_digest(), candidate)};
    };
    auto receiver = std::make_shared<CWireMixedReceiver>(subjects());
    const CWireMixedMessageCodec messages(
        {class_reconciliation_contract("classes", crc32_digest())});
    const CWireMixedRecordingCodec recording_codec(messages);
    CWireMixedRecording recording;
    auto cfg = CBinaryConfiguration::selfDescribing();
    cfg.m_pStringDictionaryDigest = crc32_digest();
    const CWireGraphWriter writer(sender, cfg, "strings", "classes");
    const CWireGraphReader reader(receiver, cfg, "strings", "classes");
    std::ostringstream out;
    LO6RS_TEST_THROWS(writer.write(out, a));
    LO6RS_TEST_CHECK(out.str().empty());
    std::istringstream unavailable("not consumed");
    LO6RS_TEST_THROWS(reader.read(unavailable));
    LO6RS_TEST_CHECK(unavailable.tellg() == std::streampos(0));
    std::size_t updates = 0;
    while (!sender->ready()) {
        std::optional<CWireMixedEvent> event = sender->offer();
        while (event) {
            if (const auto* patch = std::get_if<CWireReconciliationPatch>(&*event))
                updates += patch->m_updates.size();
            auto incoming = messages.decode(messages.encode(*event));
            recording.m_negotiation.push_back(incoming);
            auto reply = messages.decode(messages.encode(receiver->receive(incoming)));
            recording.m_negotiation.push_back(reply);
            LO6RS_TEST_THROWS(writer.write(out, a));
            event = sender->receive(reply);
        }
    }
    LO6RS_TEST_CHECK(updates == 1 && receiver->ready());
    writer.write(out, a);
    CNonseekable buffer(out.str() + "!");
    std::istream in(&buffer);
    auto graph = reader.read(in);
    check_graph(graph, a, b);
    LO6RS_TEST_CHECK(in.get() == '!');
    recording.m_graphFrames.push_back(out.str());
    const auto restored = recording_codec.decode(recording_codec.encode(recording));
    auto replayed = replay_mixed_wire_receiver(restored, subjects(), recording_codec);
    const CWireGraphReader replay(replayed, cfg, "strings", "classes");
    std::istringstream recorded(restored.m_graphFrames.front());
    graph = replay.read(recorded);
    check_graph(graph, a, b);
    LO6RS_TEST_CHECK(recorded.rdbuf()->sgetc() == EOF);
    auto canonical = reconciled_class_layouts(reconciliation_class_entries(info.m_classes));
    auto direct = cfg;
    direct.m_externalStrings = [strings = info.m_strings](const CContext&) {
        return std::optional(strings);
    };
    direct.m_externalClasses = [canonical](const CContext&) { return std::optional(canonical); };
    LO6RS_TEST_CHECK(out.str().substr(8) == graph_bytes(CCompiledBinaryFormat(direct), a));
}
void negotiated_graph_channel() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    b.m_number = 19;
    const auto& legacy = default_binary_format();
    const auto info = inspect(legacy, graph_bytes(legacy, a));
    auto entries = info.m_strings;
    std::reverse(entries.begin(), entries.end());
    auto layouts = info.m_classes;
    layouts.insert(layouts.begin(), {"Unused", std::nullopt, {}});
    for (std::size_t i = 1; i < layouts.size(); ++i)
        if (layouts[i].m_parent)
            ++*layouts[i].m_parent;
    auto cfg = CBinaryConfiguration::selfDescribing();
    cfg.m_pStringDictionaryDigest = crc32_digest();
    const CWireStringDictionaryContract strings(
        "strings",
        std::make_shared<const CStoredStringDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    const CWireClassDictionaryContract classes(
        "classes",
        std::make_shared<const CStoredClassDictionaryCodec>(decimal_index(), quoted_string()),
        crc32_digest());
    auto direct = cfg;
    direct.m_externalStrings = [entries](const CContext&) { return std::optional(entries); };
    direct.m_externalClasses = [layouts](const CContext&) { return std::optional(layouts); };
    const auto expected = graph_bytes(CCompiledBinaryFormat(direct), a);
    const CWireMessageCodec messages;
    const CWireCaptureCodec capture;
    for (bool match_strings : {false, true})
        for (bool match_classes : {false, true}) {
            auto subjects = [&] {
                return CWireNegotiationReceiver::Subjects{
                    std::make_shared<CWireStringDictionaryReceiver>(
                        strings, match_strings ? std::optional(entries) : std::nullopt),
                    std::make_shared<CWireClassDictionaryReceiver>(
                        classes, match_classes ? std::optional(layouts) : std::nullopt)};
            };
            auto sender_ptr =
                std::make_shared<CWireNegotiationAuthority>(CWireNegotiationAuthority::Subjects{
                    std::make_shared<CWireStringDictionaryAuthority>(strings, entries),
                    std::make_shared<CWireClassDictionaryAuthority>(classes, layouts)});
            auto reader_ptr = std::make_shared<CWireNegotiationReceiver>(subjects());
            const CWireGraphWriter writer(sender_ptr, cfg, "strings", "classes");
            const CWireGraphReader reader(reader_ptr, cfg, "strings", "classes");
            LO6RS_TEST_THROWS(CWireGraphWriter(sender_ptr, direct, "strings", "classes"));
            LO6RS_TEST_THROWS(CWireGraphReader(reader_ptr, cfg, "classes", "strings"));
            std::ostringstream out;
            LO6RS_TEST_THROWS(writer.write(out, a));
            LO6RS_TEST_CHECK(out.str().empty());
            std::istringstream unavailable("not read");
            LO6RS_TEST_THROWS(reader.read(unavailable));
            LO6RS_TEST_CHECK(unavailable.tellg() == std::streampos(0));
            CWireNegotiationCapture trace;
            auto exchange = [&](const CWireDictionaryMessage& message) {
                auto bytes = messages.encode(message);
                auto decoded = messages.decode(bytes);
                trace.push_back(decoded);
                return decoded;
            };
            while (!sender_ptr->ready()) {
                auto offer = exchange(sender_ptr->offer());
                auto reply = exchange(reader_ptr->receive(offer));
                if (auto transfer = sender_ptr->receive(reply)) {
                    auto confirmation = exchange(reader_ptr->receive(exchange(*transfer)));
                    LO6RS_TEST_THROWS(writer.write(out, a));
                    LO6RS_TEST_CHECK(out.str().empty());
                    LO6RS_TEST_CHECK(!sender_ptr->receive(confirmation));
                }
            }
            writer.write(out, a);
            const auto frame = out.str();
            LO6RS_TEST_CHECK(frame.substr(0, 4) == "LWG1" && frame.substr(8) == expected);
            writer.write(out, a);
            CNonseekable buffer(out.str() + "!");
            std::istream input(&buffer);
            auto graph = reader.read(input);
            check_graph(graph, a, b);
            graph = reader.read(input);
            check_graph(graph, a, b);
            LO6RS_TEST_CHECK(input.get() == '!');
            const auto saved = capture.encode(trace);
            const auto replay_ptr = replay_wire_receiver(capture.decode(saved), subjects());
            const CWireGraphReader replay(replay_ptr, cfg, "strings", "classes");
            std::istringstream recorded(frame);
            graph = replay.read(recorded);
            check_graph(graph, a, b);
            CContext limits;
            limits.limits().m_maxGraphBytes = frame.size() - 1;
            std::ostringstream limited_out;
            LO6RS_TEST_THROWS(writer.write(limited_out, a, limits));
            LO6RS_TEST_CHECK(limited_out.str().empty());
            std::istringstream limited_in(frame);
            LO6RS_TEST_THROWS(reader.read(limited_in, limits));
            for (std::size_t n : {std::size_t(0), std::size_t(7), frame.size() - 1}) {
                std::istringstream truncated(frame.substr(0, n));
                LO6RS_TEST_THROWS(reader.read(truncated));
            }
            std::ostringstream trailing;
            lo6rs::serialization::detail::literal(trailing, "LWG1");
            network_index32()->write(trailing, expected.size() + 1);
            lo6rs::serialization::detail::literal(trailing, expected + "!");
            std::istringstream extra(trailing.str());
            LO6RS_TEST_THROWS(reader.read(extra));
        }
}
void external_string_validation() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const CCompiledBinaryFormat legacy(CBinaryConfiguration::dictionary());
    const auto legacy_bytes = graph_bytes(legacy, a);
    auto entries = inspect(legacy, legacy_bytes).m_strings;
    std::reverse(entries.begin(), entries.end());
    entries.emplace_back("unused external entry");
    auto cfg = CBinaryConfiguration::dictionary();
    int calls = 0;
    cfg.m_externalStrings = [&](const CContext&) -> std::optional<memory::Vector<std::string>> {
        ++calls;
        return entries;
    };
    cfg.m_pStringDictionaryDigest = crc32_digest();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(cfg));
    cfg.m_revision = 2;
    const CCompiledBinaryFormat format(cfg);
    const auto bytes = graph_bytes(format, a);
    LO6RS_TEST_CHECK(calls == 1);
    auto graph = load_graph(format, bytes);
    LO6RS_TEST_CHECK(calls == 2);
    check_graph(graph, a, b);
    const auto info = inspect(format, bytes);
    LO6RS_TEST_CHECK(calls == 3 && info.m_strings == entries && info.m_stringDictionaryEvidence);
    LO6RS_TEST_CHECK(bytes.find("unused external entry") == std::string::npos);
    LO6RS_TEST_CHECK(verify_digest(*cfg.m_pStringDictionaryDigest, *info.m_stringDictionaryEvidence,
                                   canonical_string_dictionary(entries)) ==
                     DigestVerification::MATCH);
    const auto report = format.readerKnowledge().analyze({});
    const CKnowledgeKey key{KnowledgeKind::STRING_DICTIONARY, "document strings"};
    LO6RS_TEST_CHECK(!report.complete() && !report.has({key, KnowledgeFidelity::EXACT}));
    const auto known = format.readerKnowledge().analyze({{key, KnowledgeFidelity::EXACT}});
    LO6RS_TEST_CHECK(known.complete());
    LO6RS_TEST_CHECK(std::find(known.m_verifiable.begin(), known.m_verifiable.end(), key) !=
                     known.m_verifiable.end());
    auto altered = bytes;
    altered.at(static_cast<std::size_t>(info.m_sectionOffsets[1]) - 1) ^= 1;
    LO6RS_TEST_THROWS(load_graph(format, altered));
    std::swap(entries[0], entries[1]);
    LO6RS_TEST_THROWS(load_graph(format, bytes));
    LO6RS_TEST_THROWS(inspect(format, bytes));
    std::swap(entries[0], entries[1]);
    auto missing = cfg;
    missing.m_externalStrings = [](const CContext&) -> std::optional<memory::Vector<std::string>> {
        return std::nullopt;
    };
    LO6RS_TEST_THROWS(load_graph(CCompiledBinaryFormat(missing), bytes));
    auto no_digest = cfg;
    no_digest.m_pStringDictionaryDigest.reset();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(no_digest));
    auto no_provider = cfg;
    no_provider.m_externalStrings = {};
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(no_provider));
    auto embedded = no_provider;
    embedded.m_pStringDictionaryDigest.reset();
    LO6RS_TEST_THROWS(load_graph(CCompiledBinaryFormat(embedded), bytes));
    entries.clear();
    std::ostringstream out;
    out << "prefix";
    LO6RS_TEST_THROWS(format.writeGraph(out, a));
    LO6RS_TEST_CHECK(out.str() == "prefix");
    LO6RS_TEST_CHECK(graph_bytes(legacy, a) == legacy_bytes);
}

void independent_string_dictionary_encoding() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const CCompiledBinaryFormat legacy(CBinaryConfiguration::dictionary());
    const auto legacy_bytes = graph_bytes(legacy, a);
    const auto original = inspect(legacy, legacy_bytes);
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_pStringEntryComponent = framed_string(base64_field(quoted_field()));
    cfg.m_pStringCountComponent = decimal_index();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(cfg));
    cfg.m_revision = 2;
    const CCompiledBinaryFormat format(cfg);
    const auto bytes = graph_bytes(format, a);
    const auto info = inspect(format, bytes);
    LO6RS_TEST_CHECK(info.m_strings == original.m_strings);
    std::ostringstream expected;
    cfg.m_pStringCountComponent->write(expected, info.m_strings.size());
    for (const auto& entry : info.m_strings)
        cfg.m_pStringEntryComponent->write(expected, entry, {}, {});
    const auto start = static_cast<std::size_t>(info.m_sectionOffsets[0]);
    const auto end = static_cast<std::size_t>(info.m_sectionOffsets[1]);
    LO6RS_TEST_CHECK(bytes.substr(start, end - start) == expected.str());
    auto graph = load_graph(format, bytes);
    check_graph(graph, a, b);
    auto wrong = cfg;
    wrong.m_pStringEntryComponent = dictionary_string();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(wrong));
    wrong = cfg;
    wrong.m_pStringCountComponent.reset();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(wrong));
    wrong = cfg;
    wrong.m_pStringCountComponent.reset();
    wrong.m_pStringEntryComponent.reset();
    LO6RS_TEST_THROWS(load_graph(CCompiledBinaryFormat(wrong), bytes));
    auto broken = bytes;
    broken.at(end - 1) = '!';
    LO6RS_TEST_THROWS(inspect(format, broken));
    auto bad_count = bytes;
    bad_count.at(start) = '!';
    LO6RS_TEST_THROWS(inspect(format, bad_count));
    wrong = cfg;
    wrong.m_pStringEntryComponent = terminated_string();
    LO6RS_TEST_THROWS(graph_bytes(CCompiledBinaryFormat(wrong), a)); // embedded NUL
    LO6RS_TEST_CHECK(graph_bytes(legacy, a) == legacy_bytes);
}

void independent_class_dictionary_encoding() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const CCompiledBinaryFormat legacy(CBinaryConfiguration::dictionary());
    const auto legacy_bytes = graph_bytes(legacy, a);
    const auto original = inspect(legacy, legacy_bytes);
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_pClassStringComponent = framed_string(base64_field(quoted_field()));
    cfg.m_pClassIndexComponent = decimal_index();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(cfg));
    cfg.m_revision = 2;
    cfg.m_pClassDictionaryDigest = crc32_digest();
    const CCompiledBinaryFormat format(cfg);
    const auto bytes = graph_bytes(format, a);
    const auto info = inspect(format, bytes);
    LO6RS_TEST_CHECK(canonical_class_dictionary(info.m_classes) ==
                     canonical_class_dictionary(original.m_classes));
    LO6RS_TEST_CHECK(info.m_dynamicTypes == original.m_dynamicTypes);
    const auto start = static_cast<std::size_t>(info.m_sectionOffsets[1]);
    std::ostringstream prefix;
    cfg.m_pClassIndexComponent->write(prefix, info.m_classes.size());
    cfg.m_pClassStringComponent->write(prefix, info.m_classes.front().m_name, {}, {});
    LO6RS_TEST_CHECK(bytes.substr(start, prefix.str().size()) == prefix.str());
    // The dedicated metadata representation must agree with the independently
    // stored layout codec, including every nested type descriptor, not just
    // the class count and first name. The dynamic vocabulary and digest follow.
    const CStoredClassDictionaryCodec stored(cfg.m_pClassIndexComponent,
                                             cfg.m_pClassStringComponent);
    const auto encoded_layouts = stored.encode(info.m_classes);
    LO6RS_TEST_CHECK(bytes.substr(start, encoded_layouts.size()) == encoded_layouts);
    LO6RS_TEST_CHECK(canonical_class_dictionary(stored.decode(encoded_layouts)) ==
                     canonical_class_dictionary(info.m_classes));
    auto graph = load_graph(format, bytes);
    check_graph(graph, a, b);
    // Class metadata does not enter the object string pool solely by virtue
    // of being used in a class definition.
    LO6RS_TEST_CHECK(info.m_strings.size() < original.m_strings.size());
    auto bad = bytes;
    bad.at(start) = '!';
    LO6RS_TEST_THROWS(inspect(format, bad));
    bad = bytes;
    bad.at(start + prefix.str().size() - 1) = '!';
    LO6RS_TEST_THROWS(inspect(format, bad));
    auto wrong = cfg;
    wrong.m_pClassStringComponent = dictionary_string();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(wrong));
    wrong = cfg;
    wrong.m_pClassIndexComponent.reset();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(wrong));
    wrong.m_pClassStringComponent.reset();
    LO6RS_TEST_THROWS(load_graph(CCompiledBinaryFormat(wrong), bytes));
    wrong = cfg;
    wrong.m_externalClasses = [classes = original.m_classes](const CContext&) {
        return std::optional{classes};
    };
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(wrong));
    LO6RS_TEST_CHECK(graph_bytes(legacy, a) == legacy_bytes);
}

void external_indexed_class_dictionary() {
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const CCompiledBinaryFormat legacy(CBinaryConfiguration::dictionary());
    const auto legacy_bytes = graph_bytes(legacy, a);
    auto classes = inspect(legacy, legacy_bytes).m_classes;
    // Prepend an unused root entry: every original index must now shift.
    for (auto& cls : classes)
        if (cls.m_parent)
            ++*cls.m_parent;
    classes.insert(classes.begin(), {"UnusedExternalClass", std::nullopt, {}});
    auto cfg = CBinaryConfiguration::dictionary();
    int calls = 0;
    cfg.m_externalClasses =
        [&](const CContext&) -> std::optional<memory::Vector<CBinaryClassLayout>> {
        ++calls;
        return classes;
    };
    cfg.m_pClassDictionaryDigest = crc32_digest();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(cfg));
    cfg.m_revision = 2;
    const CCompiledBinaryFormat format(cfg);
    const auto bytes = graph_bytes(format, a);
    LO6RS_TEST_CHECK(calls == 1);
    auto graph = load_graph(format, bytes);
    LO6RS_TEST_CHECK(calls == 2);
    check_graph(graph, a, b);
    const auto info = inspect(format, bytes);
    LO6RS_TEST_CHECK(calls == 3 && info.m_classes.size() == classes.size() &&
                     info.m_classes[0].m_name == "UnusedExternalClass" &&
                     info.m_classDictionaryEvidence);
    LO6RS_TEST_CHECK(bytes.find("UnusedExternalClass") == std::string::npos);
    LO6RS_TEST_CHECK(verify_digest(*cfg.m_pClassDictionaryDigest, *info.m_classDictionaryEvidence,
                                   canonical_class_dictionary(classes)) ==
                     DigestVerification::MATCH);
    const CKnowledgeFact schema{{KnowledgeKind::CLASS_SCHEMA, "document classes"},
                                KnowledgeFidelity::EXACT};
    const auto report = format.readerKnowledge().analyze({});
    LO6RS_TEST_CHECK(!report.complete() && !report.has(schema));
    LO6RS_TEST_CHECK(format.readerKnowledge().analyze({schema}).complete());
    auto changed = bytes;
    changed.at(static_cast<std::size_t>(info.m_sectionOffsets[2]) - 1) ^= 1;
    LO6RS_TEST_THROWS(load_graph(format, changed));
    const auto saved = classes;
    classes[0].m_name = "DifferentUnusedClass";
    LO6RS_TEST_THROWS(load_graph(format, bytes));
    classes = saved;
    classes.back().m_properties.front().m_name = "different-property";
    LO6RS_TEST_THROWS(graph_bytes(format, a));
    classes = saved;
    classes.back().m_parent = classes.size() - 1;
    LO6RS_TEST_THROWS(inspect(format, bytes));
    classes = saved;
    classes.pop_back();
    LO6RS_TEST_THROWS(graph_bytes(format, a));
    classes = saved;
    auto combined = cfg;
    const auto strings = inspect(legacy, legacy_bytes).m_strings;
    combined.m_externalStrings = [strings](const CContext&) { return std::optional{strings}; };
    combined.m_pStringDictionaryDigest = crc32_digest();
    combined.m_pClassDescriptionDigest = crc32_digest();
    const CCompiledBinaryFormat shared(combined);
    const auto shared_bytes = graph_bytes(shared, a);
    auto shared_graph = load_graph(shared, shared_bytes);
    check_graph(shared_graph, a, b);
    const auto shared_info = inspect(shared, shared_bytes);
    LO6RS_TEST_CHECK(shared_info.m_strings == strings && shared_info.m_stringDictionaryEvidence &&
                     shared_info.m_classDictionaryEvidence &&
                     shared_info.m_classDescriptionEvidence.size() == classes.size());
    const CKnowledgeFact string_fact{{KnowledgeKind::STRING_DICTIONARY, "document strings"},
                                     KnowledgeFidelity::EXACT};
    LO6RS_TEST_CHECK(!shared.readerKnowledge().analyze({schema}).complete());
    LO6RS_TEST_CHECK(shared.readerKnowledge().analyze({schema, string_fact}).complete());
    auto missing = cfg;
    missing.m_externalClasses =
        [](const CContext&) -> std::optional<memory::Vector<CBinaryClassLayout>> {
        return std::nullopt;
    };
    LO6RS_TEST_THROWS(load_graph(CCompiledBinaryFormat(missing), bytes));
    auto no_digest = cfg;
    no_digest.m_pClassDictionaryDigest.reset();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(no_digest));
    auto embedded = cfg;
    embedded.m_externalClasses = {};
    LO6RS_TEST_THROWS(load_graph(CCompiledBinaryFormat(embedded), bytes));
    LO6RS_TEST_CHECK(graph_bytes(legacy, a) == legacy_bytes);
}

void dynamic_vocabulary_validation() {
    CEntry entry;
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_pDynamicVocabularyDigest = crc32_digest();
    cfg.m_revision = 2;
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(cfg));
    cfg.m_revision = 3;
    const CCompiledBinaryFormat empty_format(cfg);
    const auto empty_bytes = graph_bytes(empty_format, entry);
    const auto empty_info = inspect(empty_format, empty_bytes);
    LO6RS_TEST_CHECK(empty_info.m_dynamicTypes.empty() && empty_info.m_dynamicVocabularyEvidence);
    LO6RS_TEST_CHECK(verify_digest(*cfg.m_pDynamicVocabularyDigest,
                                   *empty_info.m_dynamicVocabularyEvidence,
                                   canonical_dynamic_vocabulary({})) == DigestVerification::MATCH);
    configure_dynamic_properties({{"int", integer_type<int>()}, {"text", string_type()}});
    entry.addDynamicProperty("Learned", "int", 12);
    entry.addDynamicProperty("Label", "text", std::string("repeat"));
    cfg.m_pClassStringComponent = quoted_string();
    cfg.m_pClassIndexComponent = decimal_index();
    cfg.m_pClassDictionaryDigest = crc32_digest();
    cfg.m_pClassDescriptionDigest = crc32_digest();
    const CCompiledBinaryFormat checked(cfg);
    const auto bytes = graph_bytes(checked, entry);
    const auto info = inspect(checked, bytes);
    LO6RS_TEST_CHECK(info.m_dynamicTypes.size() == 2 && info.m_dynamicVocabularyEvidence &&
                     info.m_classDictionaryEvidence && !info.m_classDescriptionEvidence.empty());
    LO6RS_TEST_CHECK(verify_digest(*cfg.m_pDynamicVocabularyDigest,
                                   *info.m_dynamicVocabularyEvidence,
                                   canonical_dynamic_vocabulary(info.m_dynamicTypes)) ==
                     DigestVerification::MATCH);
    auto graph = load_graph(checked, bytes);
    LO6RS_TEST_CHECK(graph.root().dynamicProperty("Learned").m_value.get<int>() == 12);
    LO6RS_TEST_CHECK(graph.root().dynamicProperty("Label").m_value.get<std::string>() == "repeat");
    auto broken = bytes;
    const auto end = static_cast<std::size_t>(info.m_sectionOffsets[2]);
    broken.at(end - 1) ^= 1;
    LO6RS_TEST_THROWS(inspect(checked, broken));
    LO6RS_TEST_THROWS(load_graph(checked, broken));
    auto without = cfg;
    without.m_pDynamicVocabularyDigest.reset();
    const CCompiledBinaryFormat no_digest(without);
    LO6RS_TEST_THROWS(load_graph(no_digest, bytes));
    LO6RS_TEST_THROWS(load_graph(checked, graph_bytes(no_digest, entry)));
    const auto report = checked.readerKnowledge().analyze({});
    const CKnowledgeKey key{KnowledgeKind::DYNAMIC_VOCABULARY, "document dynamic types"};
    LO6RS_TEST_CHECK(report.has({key, KnowledgeFidelity::EXACT}));
    LO6RS_TEST_CHECK(std::find(report.m_verifiable.begin(), report.m_verifiable.end(), key) !=
                     report.m_verifiable.end());
    auto invalid = CBinaryConfiguration::packed();
    invalid.m_revision = 3;
    invalid.m_pDynamicVocabularyDigest = crc32_digest();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(invalid));
}

} // namespace
int main() try {
    stored_class_dictionary();
    self_describing_profile();
    global_validation();
    per_class_validation();
    external_class_validation();
    external_string_validation();
    negotiated_string_dictionary();
    negotiated_graph_channel();
    mixed_graph_channel();
    reconciled_string_dictionary();
    independent_string_dictionary_encoding();
    independent_class_dictionary_encoding();
    external_indexed_class_dictionary();
    dynamic_vocabulary_validation();
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
