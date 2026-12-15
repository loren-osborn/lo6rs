#include "fixture.hpp"

void recover_bounded_objects_and_forests() {
    const auto& f = default_stream_binary();
    CContext future;
    future.select(CEntry::GetStaticClassInfo(), "future");
    CEntry a, b;
    a.m_name = "first known";
    a.m_future = "first hidden";
    b.m_future = "second hidden";
    const auto bytes = f.encodeObject(a, future);
    CEntry target;
    CNonseekable source(bytes + "tail");
    std::istream input(&source);
    f.readObjectPermissive<CEntry>(input, bytes.size(), target);
    LO6RS_TEST_CHECK(input.peek() == 't');
    LO6RS_TEST_CHECK(target.m_name == a.m_name && target.genericProperties().size() == 1);
    LO6RS_TEST_CHECK(f.encodeObject(target) == bytes);
    // Failed loads must preserve both native and retained opaque data.
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        std::istringstream truncated(bytes.substr(0, n));
        LO6RS_TEST_THROWS(f.readObjectPermissive<CEntry>(truncated, bytes.size(), target));
        LO6RS_TEST_CHECK(f.encodeObject(target) == bytes);
    }
    std::istringstream trailing(bytes + "!");
    LO6RS_TEST_THROWS(f.readObjectPermissive<CEntry>(trailing, bytes.size() + 1, target));
    LO6RS_TEST_CHECK(f.encodeObject(target) == bytes);
    CContext reject_metadata;
    reject_metadata.policy().m_captureUnknownMetadata =
        [](const auto&, const auto*, const auto&) -> memory::Vector<CSerializedMetadata> {
        throw CLegacyException("injected metadata failure");
    };
    std::istringstream rejected(bytes);
    LO6RS_TEST_THROWS(
        f.readObjectPermissive<CEntry>(rejected, bytes.size(), target, reject_metadata));
    LO6RS_TEST_CHECK(f.encodeObject(target) == bytes);
    target.m_name = "new understood value";
    auto edited = f.encodeObject(target);
    CEntry authoritative;
    std::istringstream edited_input(edited);
    f.readObjectStrict(edited_input, edited.size(), authoritative, future);
    LO6RS_TEST_CHECK(authoritative.m_name == target.m_name && authoritative.m_future == a.m_future);
    CContext external;
    external.bind("external", b);
    std::istringstream external_input(bytes);
    LO6RS_TEST_THROWS(
        f.readObjectPermissive<CEntry>(external_input, bytes.size(), target, external));
    LO6RS_TEST_CHECK(f.encodeObject(target) == edited);
    LO6RS_TEST_THROWS(f.encodeObject(target, external));
    // An unknown reference must not become an unvalidated external ID merely
    // because the caller omitted the original reference context on recovery.
    CEntry referencing;
    referencing.m_pFutureLink = memory::make_shared<CEntry>();
    CContext reference_profile;
    reference_profile.select(CEntry::GetStaticClassInfo(), "future-graph");
    reference_profile.bind("1", *referencing.m_pFutureLink);
    auto reference_bytes = f.encodeObject(referencing, reference_profile);
    std::istringstream reference_input(reference_bytes);
    LO6RS_TEST_THROWS(
        f.readObjectPermissive<CEntry>(reference_input, reference_bytes.size(), target));
    LO6RS_TEST_CHECK(f.encodeObject(target) == edited);
    CEntry resolved;
    std::istringstream reference_strict(reference_bytes);
    f.readObjectStrict(reference_strict, reference_bytes.size(), resolved, reference_profile);
    LO6RS_TEST_CHECK(resolved.m_pFutureLink == referencing.m_pFutureLink);

    std::ostringstream cross_mode;
    LO6RS_TEST_THROWS(f.writeTree(cross_mode, target));
    LO6RS_TEST_CHECK(cross_mode.str().empty());

    // Even if only an embedded object captured a field, the direct root must
    // own provenance. Attach it within the destination rollback boundary.
    CTreeRoot parent, restored_parent;
    parent.m_embedded.m_future = "embedded hidden value";
    auto embedded = f.encodeObject(parent, future);
    std::istringstream embedded_input(embedded);
    f.readObjectPermissive<CEntry, CTreeRoot>(embedded_input, embedded.size(), restored_parent);
    LO6RS_TEST_CHECK(restored_parent.genericData() &&
                     restored_parent.genericData()->m_pStreamProvenance);
    LO6RS_TEST_CHECK(f.encodeObject(restored_parent) == embedded);

    CBase ordinary;
    const CObject* roots[] = {&ordinary, &a, &b};
    auto forest = f.encodeTreeSection(roots, future);
    CNonseekable forest_source(forest + "tail");
    std::istream forest_input(&forest_source);
    auto recovered = f.readTreeSectionPermissive<CEntry, CBase>(forest_input, forest.size());
    LO6RS_TEST_CHECK(forest_input.peek() == 't' && recovered.size() == 3);
    const CObject* replay[] = {recovered[0].get(), recovered[1].get(), recovered[2].get()};
    LO6RS_TEST_CHECK(f.encodeTreeSection(replay) == forest);
    LO6RS_TEST_CHECK(recovered[0]->genericData() &&
                     recovered[0]->genericData()->m_pStreamProvenance);
    LO6RS_TEST_CHECK(recovered[0]->genericData()->m_pStreamProvenance ==
                     recovered[2]->genericData()->m_pStreamProvenance);
    dynamic_cast<CEntry&>(*recovered[2]).m_name = "new forest value";
    auto forest_edited = f.encodeTreeSection(replay);
    std::istringstream forest_read(forest_edited);
    auto real = f.readTreeSectionStrict(forest_read, forest_edited.size(), future);
    LO6RS_TEST_CHECK(dynamic_cast<CEntry&>(*real[1]).m_future == a.m_future);
    LO6RS_TEST_CHECK(dynamic_cast<CEntry&>(*real[2]).m_future == b.m_future);
    LO6RS_TEST_CHECK(dynamic_cast<CEntry&>(*real[2]).m_name == "new forest value");
    std::istringstream independent(forest);
    auto other = f.readTreeSectionPermissive<CEntry, CBase>(independent, forest.size());
    replay[0] = other[0].get(); // even an opaque-free root has provenance
    LO6RS_TEST_THROWS(f.encodeTreeSection(replay));
    std::istringstream short_forest(forest.substr(0, forest.size() - 1));
    LO6RS_TEST_THROWS(f.readTreeSectionPermissive<CEntry, CBase>(short_forest, forest.size()));
    auto empty = f.encodeTreeSection({});
    std::istringstream empty_input(empty);
    LO6RS_TEST_CHECK(f.readTreeSectionPermissive<CEntry>(empty_input, empty.size()).empty());
}
