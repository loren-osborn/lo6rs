#include "fixture.hpp"

void recover_bounded_objects_and_forests() {
    const auto& f = default_stream_binary();
    CContext future;
    future.select(CEntry::staticClassInfo(), "future");
    CEntry a, b;
    a.name = "first known";
    a.future = "first hidden";
    b.future = "second hidden";
    const auto bytes = f.encode_object(a, future);
    CEntry target;
    Nonseekable source(bytes + "tail");
    std::istream input(&source);
    f.read_object_permissive<CEntry>(input, bytes.size(), target);
    CHECK(input.peek() == 't');
    CHECK(target.name == a.name && target.genericProperties().size() == 1);
    CHECK(f.encode_object(target) == bytes);
    // Failed loads must preserve both native and retained opaque data.
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        std::istringstream truncated(bytes.substr(0, n));
        THROWS(f.read_object_permissive<CEntry>(truncated, bytes.size(), target));
        CHECK(f.encode_object(target) == bytes);
    }
    std::istringstream trailing(bytes + "!");
    THROWS(f.read_object_permissive<CEntry>(trailing, bytes.size() + 1, target));
    CHECK(f.encode_object(target) == bytes);
    CContext reject_metadata;
    reject_metadata.capture_unknown_metadata =
        [](const auto&, const auto*, const auto&) -> memory::Vector<CSerializedMetadata> {
        throw CError("injected metadata failure");
    };
    std::istringstream rejected(bytes);
    THROWS(f.read_object_permissive<CEntry>(rejected, bytes.size(), target, reject_metadata));
    CHECK(f.encode_object(target) == bytes);
    target.name = "new understood value";
    auto edited = f.encode_object(target);
    CEntry authoritative;
    std::istringstream edited_input(edited);
    f.read_object_strict(edited_input, edited.size(), authoritative, future);
    CHECK(authoritative.name == target.name && authoritative.future == a.future);
    CContext external;
    external.bind("external", b);
    std::istringstream external_input(bytes);
    THROWS(f.read_object_permissive<CEntry>(external_input, bytes.size(), target, external));
    CHECK(f.encode_object(target) == edited);
    THROWS(f.encode_object(target, external));
    // An unknown reference must not become an unvalidated external ID merely
    // because the caller omitted the original reference context on recovery.
    CEntry referencing;
    referencing.future_link = memory::make_shared<CEntry>();
    CContext reference_profile;
    reference_profile.select(CEntry::staticClassInfo(), "future-graph");
    reference_profile.bind("1", *referencing.future_link);
    auto reference_bytes = f.encode_object(referencing, reference_profile);
    std::istringstream reference_input(reference_bytes);
    THROWS(f.read_object_permissive<CEntry>(reference_input, reference_bytes.size(), target));
    CHECK(f.encode_object(target) == edited);
    CEntry resolved;
    std::istringstream reference_strict(reference_bytes);
    f.read_object_strict(reference_strict, reference_bytes.size(), resolved, reference_profile);
    CHECK(resolved.future_link == referencing.future_link);

    std::ostringstream cross_mode;
    THROWS(f.write_tree(cross_mode, target));
    CHECK(cross_mode.str().empty());

    // Even if only an embedded object captured a field, the direct root must
    // own provenance. Attach it within the destination rollback boundary.
    TreeRoot parent, restored_parent;
    parent.embedded.future = "embedded hidden value";
    auto embedded = f.encode_object(parent, future);
    std::istringstream embedded_input(embedded);
    f.read_object_permissive<CEntry, TreeRoot>(embedded_input, embedded.size(), restored_parent);
    CHECK(restored_parent.genericData() && restored_parent.genericData()->stream_provenance);
    CHECK(f.encode_object(restored_parent) == embedded);

    Base ordinary;
    const CObject* roots[] = {&ordinary, &a, &b};
    auto forest = f.encode_tree_section(roots, future);
    Nonseekable forest_source(forest + "tail");
    std::istream forest_input(&forest_source);
    auto recovered = f.read_tree_section_permissive<CEntry, Base>(forest_input, forest.size());
    CHECK(forest_input.peek() == 't' && recovered.size() == 3);
    const CObject* replay[] = {recovered[0].get(), recovered[1].get(), recovered[2].get()};
    CHECK(f.encode_tree_section(replay) == forest);
    CHECK(recovered[0]->genericData() && recovered[0]->genericData()->stream_provenance);
    CHECK(recovered[0]->genericData()->stream_provenance ==
          recovered[2]->genericData()->stream_provenance);
    dynamic_cast<CEntry&>(*recovered[2]).name = "new forest value";
    auto forest_edited = f.encode_tree_section(replay);
    std::istringstream forest_read(forest_edited);
    auto real = f.read_tree_section_strict(forest_read, forest_edited.size(), future);
    CHECK(dynamic_cast<CEntry&>(*real[1]).future == a.future);
    CHECK(dynamic_cast<CEntry&>(*real[2]).future == b.future);
    CHECK(dynamic_cast<CEntry&>(*real[2]).name == "new forest value");
    std::istringstream independent(forest);
    auto other = f.read_tree_section_permissive<CEntry, Base>(independent, forest.size());
    replay[0] = other[0].get(); // even an opaque-free root has provenance
    THROWS(f.encode_tree_section(replay));
    std::istringstream short_forest(forest.substr(0, forest.size() - 1));
    THROWS(f.read_tree_section_permissive<CEntry, Base>(short_forest, forest.size()));
    auto empty = f.encode_tree_section({});
    std::istringstream empty_input(empty);
    CHECK(f.read_tree_section_permissive<CEntry>(empty_input, empty.size()).empty());
}
