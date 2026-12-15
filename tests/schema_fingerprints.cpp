#include <lo6rs/binary/schema_fingerprints.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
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
    throw std::runtime_error("invalid canonical fingerprint input accepted");
}
std::vector<CBinaryClassLayout> classes() {
    return {{"Base", {}, {{"health", {"integer", {"signed", "32"}, {}}}}},
            {"Other", {}, {}},
            {"Player",
             0,
             {{"name", {"string", {}, {}}},
              {"items", {"sequence", {}, {{"integer", {"unsigned", "16"}, {}}}}}}}};
}
void schemas() {
    const auto original = classes();
    const auto bytes = canonical_class_dictionary(original);
    const auto player = canonical_class_description(original, 2);
    const auto crc = crc32_digest();
    const auto evidence = make_digest_evidence(*crc, bytes);
    check(verify_digest(*crc, evidence, canonical_class_dictionary(classes())) ==
              DigestVerification::MATCH,
          "same schema differs");
    auto reordered = original;
    std::swap(reordered[0], reordered[1]);
    reordered[2].m_parent = 1;
    check(canonical_class_dictionary(reordered) != bytes, "dictionary order lost");
    check(canonical_class_description(reordered, 2) == player,
          "unrelated class indices affected class fingerprint");
    for (int i = 0; i < 100; ++i)
        reordered.push_back({"Unrelated" + std::to_string(i), {}, {}});
    check(canonical_class_description(reordered, 2, {player.size(), 64}) == player,
          "unrelated class count consumed per-class byte budget");
    auto changed = original;
    changed[0].m_properties[0].m_type.m_settings[1] = "16";
    check(canonical_class_description(changed, 2) != player, "inherited layout omitted");
    check(verify_digest(*crc, evidence, canonical_class_dictionary(changed)) ==
              DigestVerification::MISMATCH,
          "changed schema matched golden CRC");
    changed = original;
    std::swap(changed[2].m_properties[0], changed[2].m_properties[1]);
    check(canonical_class_description(changed, 2) != player, "property order omitted");
    changed = original;
    changed[2].m_properties[1].m_type.m_children[0].m_settings[0] = "signed";
    check(canonical_class_dictionary(changed) != bytes, "nested type parameters omitted");
    check(canonical_class_description(original, 0) !=
              canonical_class_dictionary(std::span<const CBinaryClassLayout>(original).first(1)),
          "fingerprint domain missing");
    rejects([&] { (void)canonical_class_description(original, original.size()); });
    changed = original;
    changed[2].m_parent = 2;
    rejects([&] { (void)canonical_class_dictionary(changed); });
    changed = original;
    changed[1].m_name = "Base";
    rejects([&] { (void)canonical_class_dictionary(changed); });
    changed = original;
    changed[2].m_properties[0].m_name = "health";
    rejects([&] { (void)canonical_class_dictionary(changed); });
    rejects([&] { (void)canonical_class_dictionary(original, {10, 64}); });
    rejects([&] { (void)canonical_class_dictionary(original, {4096, 1}); });
    check(canonical_class_dictionary(original, {bytes.size(), 64}) == bytes,
          "exact byte budget rejected");
}
void dynamic_vocabulary() {
    std::vector<CBinaryPropertyLayout> types{{"int", {"integer", {"signed", "32"}, {}}},
                                             {"list", {"sequence", {}, {{"string", {}, {}}}}}};
    const auto bytes = canonical_dynamic_vocabulary(types);
    check(bytes != canonical_class_dictionary({}), "dynamic fingerprint domain omitted");
    check(canonical_dynamic_vocabulary(types, {bytes.size(), 64}) == bytes,
          "exact dynamic fingerprint budget rejected");
    auto changed = types;
    std::swap(changed[0], changed[1]);
    check(canonical_dynamic_vocabulary(changed) != bytes, "dynamic vocabulary order omitted");
    changed = types;
    changed[1].m_type.m_children[0].m_tag = "bytes";
    check(canonical_dynamic_vocabulary(changed) != bytes, "nested dynamic type omitted");
    changed = types;
    changed[1].m_name = changed[0].m_name;
    rejects([&] { (void)canonical_dynamic_vocabulary(changed); });
    changed[1].m_name.clear();
    rejects([&] { (void)canonical_dynamic_vocabulary(changed); });
    rejects([&] { (void)canonical_dynamic_vocabulary(types, {bytes.size() - 1, 64}); });
    rejects([&] { (void)canonical_dynamic_vocabulary(types, {4096, 1}); });
    check(!canonical_dynamic_vocabulary({}).empty(), "empty dynamic vocabulary invalid");
}
void mappings() {
    std::vector<std::optional<std::string>> entries{"", "Wood", std::nullopt, "Steel"};
    const auto original = canonical_resource_mapping("textures", entries);
    auto changed = entries;
    std::swap(changed[1], changed[3]);
    check(canonical_resource_mapping("textures", changed) != original,
          "resource index order omitted");
    changed = entries;
    changed[2] = "";
    check(canonical_resource_mapping("textures", changed) != original,
          "hole conflated with empty entry");
    check(canonical_resource_mapping("sounds", entries) != original, "catalog identity omitted");
    rejects([&] { (void)canonical_resource_mapping("", entries); });
    rejects([&] { (void)canonical_resource_mapping("textures", entries, {10, 64}); });
}
} // namespace
int main() try {
    schemas();
    mappings();
    dynamic_vocabulary();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
