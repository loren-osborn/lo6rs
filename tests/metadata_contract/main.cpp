#include <lo6rs/metadata.hpp>
#include <lo6rs/graph.hpp>
#include <lo6rs/tree.hpp>
#include "custom.hpp"
#include <cstdlib>
#include <iostream>
// Read-only use of the standard environment API; neither executable mutates it.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
static const char* read_environment(const char* name) {
    return std::getenv(name);
}
#ifdef _MSC_VER
#pragma warning(pop)
#endif

using namespace lo6rs;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
    } while (false)
int provider_calls();
struct Native : CObject {
    int value{};
    LO6RS_DECLARE_CLASS(Native, CObject);
};
LO6RS_BEGIN_CLASS(Native, "Native")
if (const auto* missing = read_environment("LO6RS_TEST_MISSING");
    !missing || std::string_view(missing) != "class") {
    LO6RS_CLASS_METADATA("version", 2);
}
LO6RS_CLASS_METADATA("tag", Tag{42});
LO6RS_CLASS_METADATA("enabled", false);
LO6RS_PROPERTY(value, "Value", integer_type<int>());
if (const auto* missing = read_environment("LO6RS_TEST_MISSING");
    !missing || std::string_view(missing) != "property") {
    LO6RS_PROPERTY_METADATA(value, "priority", 4);
}
LO6RS_PROPERTY_METADATA(value, "visible", false);
LO6RS_PROPERTY_METADATA(value, "enabled", true);
LO6RS_END_CLASS()
LO6RS_DEFINE_UNKNOWN_OBJECT(Native, UnknownNative, "Unknown Native")
struct Bridge : Native {
    int extra{};
    const CClassInfo* descriptor;
    explicit Bridge(const CClassInfo& d) : descriptor(&d) {}
    const CClassInfo& class_info() const override {
        return *descriptor;
    }
};
int main() {
    try {
        CHECK(provider_calls() == 1);
        auto& native = Native::static_class_info();
        CHECK(memory::any_cast<int>(native.metadata("version").value) == 2);
        CHECK(native.find_metadata("note") == nullptr);
        CHECK(memory::any_cast<Tag>(native.metadata("tag").value).code == 42);
        CHECK(memory::any_cast<int>(native.property("value").metadata("priority").value) == 4);
        CHECK(!memory::any_cast<bool>(native.property("value").metadata("visible").value));
        CHECK(!memory::any_cast<bool>(native.metadata("enabled").value));
        CHECK(memory::any_cast<bool>(native.property("value").metadata("enabled").value));
        CHECK(UnknownNative::static_class_info().find_metadata("version") == nullptr);
        auto descriptor = std::make_unique<CClassInfo>(Name{"runtime", "Runtime"}, &native);
        descriptor->add_metadata("version", 3);
        descriptor->add_metadata("note", std::string{});
        descriptor->add_property(Name{"extra"}, &Bridge::extra, integer_type<int>());
        descriptor->add_property_metadata("extra", "priority", 6);
        auto* const pending_runtime = descriptor.get();
        const auto* runtime_ptr = &register_runtime_class(
            std::move(descriptor), [](const CClassInfo& d) { return std::make_unique<Bridge>(d); });
        CHECK(runtime_ptr == pending_runtime);
        const auto& runtime = *runtime_ptr;
        CHECK(memory::any_cast<int>(runtime.metadata("version").value) == 3);
        CHECK(&runtime.property("value") == &native.property("value"));
        CHECK(memory::any_cast<std::string>(runtime.metadata("note").value).empty());
        CHECK(memory::any_cast<int>(runtime.property("extra").metadata("priority").value) == 6);
        auto instance = runtime.create();
        runtime.property("extra").set(*instance, 17);
        CHECK(dynamic_cast<Bridge&>(*instance).extra == 17);
        auto count = class_registry().size();
        for (int i = 0; i < 10; ++i) {
            auto invalid = std::make_unique<CClassInfo>(Name{"invalid", "Invalid"}, &native);
            if (i == 1)
                invalid->add_metadata("version", 0);
            if (i == 2)
                invalid->add_metadata("version", std::string("2"));
            if (i == 3) {
                invalid->add_metadata("version", 2);
                invalid->add_metadata("priority", 2);
            }
            if (i >= 4)
                invalid->add_metadata("version", 2);
            if (i == 4)
                invalid->add_metadata("undeclared", 1);
            if (i == 5)
                invalid->add_metadata("tag", Tag{0});
            if (i >= 6)
                invalid->add_property(Name{"extra"}, &Bridge::extra, integer_type<int>());
            if (i == 7)
                invalid->add_property_metadata("extra", "priority", 11);
            if (i == 8) {
                invalid->add_property_metadata("extra", "priority", 1);
                invalid->add_property_metadata("extra", "version", 2);
            }
            if (i == 9)
                invalid->add_property_metadata("extra", "priority", std::string("1"));
            bool rejected = false;
            try {
                register_runtime_class(std::move(invalid), [](const CClassInfo& d) {
                    return std::make_unique<Bridge>(d);
                });
            } catch (const std::invalid_argument&) {
                rejected = true;
            }
            CHECK(rejected && class_registry().size() == count);
        }
        CHECK(provider_calls() == 1);
        metadata::Snapshot snapshot;
        const metadata::Node* native_node = nullptr;
        for (auto node : snapshot.root().children.at(0)->children)
            if (node->programmatic == "Native")
                native_node = node;
        CHECK(native_node);
        bool found = false;
        for (auto node : native_node->children)
            if (node->programmatic == "tag" && node->attribute) {
                CHECK(memory::any_cast<Tag>(node->attribute->value).code == 42);
                CHECK(node->attribute->type->native_type() == typeid(Tag));
                found = true;
            }
        CHECK(found);
        auto rejects = [](auto action) {
            try {
                action();
            } catch (const std::invalid_argument&) {
                return;
            }
            throw std::runtime_error("expected rejection");
        };
        rejects([] {
            CMetadataSchema schema{{{"x"}, MetadataTarget::both, integer_type<int>(), true},
                                  {{"x"}, MetadataTarget::property, integer_type<int>(), false}};
        });
        rejects([] { CMetadataSchema schema{{{"x"}, MetadataTarget::both, {}, true}}; });
        CClassInfo pending(Name{"pending"}, &native);
        pending.add_metadata("version", 2);
        rejects([&] { pending.add_metadata("version", 3); });
        rejects([&] { pending.add_property_metadata("value", "priority", 1); });
        pending.add_property(Name{"extra"}, &Bridge::extra, integer_type<int>());
        pending.add_property_metadata("extra", "priority", 1);
        rejects([&] { pending.add_property_metadata("extra", "priority", 2); });
        CHECK(runtime.find_metadata("tag") == nullptr);
        bool sealed = false;
        try {
            pending_runtime->add_metadata("note", std::string("late"));
        } catch (const std::logic_error&) {
            sealed = true;
        }
        CHECK(sealed);
        // Inferred classes and properties cannot provide metadata that the
        // missing authoritative definition would have supplied.
        using namespace lo6rs::serialization;
        Context recovery;
        recovery.unknown_classes = UnknownClassPolicy::preserve;
        recovery.unknown_fields = UnknownFieldPolicy::preserve;
        std::istringstream future(R"({
            "Classes" = [3;"Missing";"Missing";"Native";];
            "Objects" = [3;{"Future" = 12;};
                            {"Future" = 15;};
                            {"Value" = 3;"Future" = 9;};];
        })");
        auto recovered = read_graph(future, format<CLegacyText>(), recovery);
        CHECK(recovered.unknown_classes().size() == 1);
        auto& missing = *recovered.unknown_classes().front();
        CHECK(missing.missing_required_metadata.size() == 1);
        CHECK(missing.missing_required_metadata.front() == "version");
        CHECK(missing.definitions->find("Future")->missing_required_metadata.size() == 1);
        CHECK(missing.definitions->find("Future")->missing_required_metadata.front() == "priority");
        auto known = recovered.at(2).generic_data();
        CHECK(!known->unknown_class);
        CHECK(known->unknown_definitions->find("Future")->missing_required_metadata.front() ==
              "priority");
        const std::string forest = R"("Missing" { "Future" = 12; }
"Missing" { "Future" = 15; }
"Native" { "Value" = 3; "Future" = 9; }
)";
        std::istringstream tree_input(forest);
        auto trees = read_tree_section(tree_input, forest.size(), format<Text>(), recovery);
        CHECK(trees.size() == 3);
        auto tree_missing = trees[0]->generic_data()->unknown_class;
        CHECK(tree_missing && tree_missing == trees[1]->generic_data()->unknown_class);
        CHECK(tree_missing->definitions->instance_count == 2);
        CHECK(tree_missing->missing_required_metadata == missing.missing_required_metadata);
        CHECK(tree_missing->definitions->find("Future")->missing_required_metadata ==
              missing.definitions->find("Future")->missing_required_metadata);
        CHECK(trees[2]
                  ->generic_data()
                  ->unknown_definitions->find("Future")
                  ->missing_required_metadata.front() == "priority");
        // A consumer's independently parsed descriptor section supplies original
        // value bytes; no metadata placement is imposed on the object grammar.
        auto external = recovery;
        external.capture_unknown_metadata = [](const CUnknownPropertySet& set,
                                               const CUnknownProperty* property, const Format&) {
            memory::Vector<CSerializedMetadata> values;
            if (!property && set.class_name == "Missing") {
                values.push_back({"version", "3"});
                values.push_back({"note", "\"\""});
                values.push_back({"foreign", "  opaque  "});
                values.push_back({"enabled", "true"});
                values.push_back({"enabled", "false"});
                values.push_back({"tag", "<consumer:42>", Tag{42}});
            } else if (property && property->name == "Future") {
                values.push_back({"priority", set.unresolved_class ? "4" : "99"});
                values.push_back({"visible", "false"});
            }
            return values;
        };
        std::istringstream external_tree(forest);
        auto external_trees =
            read_tree_section(external_tree, forest.size(), format<Text>(), external);
        auto inferred = external_trees[0]->generic_data()->unknown_class;
        CHECK(inferred == external_trees[1]->generic_data()->unknown_class);
        CHECK(inferred->missing_required_metadata.empty());
        CHECK(memory::any_cast<int>(inferred->find_metadata("version")->value) == 3);
        CHECK(memory::any_cast<std::string>(inferred->find_metadata("note")->value).empty());
        CHECK(!inferred->find_metadata("foreign") && !inferred->find_metadata("enabled"));
        CHECK(inferred->metadata[2].source.bytes == "  opaque  ");
        CHECK(inferred->metadata[2].status == RecoveredMetadataStatus::unknown_key);
        CHECK(inferred->metadata[3].status == RecoveredMetadataStatus::duplicate_key);
        CHECK(inferred->metadata[4].status == RecoveredMetadataStatus::duplicate_key);
        CHECK(memory::any_cast<Tag>(inferred->find_metadata("tag")->value).code == 42);
        CHECK(inferred->metadata[5].source.bytes == "<consumer:42>");
        auto field = inferred->definitions->find("Future");
        CHECK(field->missing_required_metadata.empty());
        CHECK(memory::any_cast<int>(field->find_metadata("priority")->value) == 4);
        CHECK(!memory::any_cast<bool>(field->find_metadata("visible")->value));
        auto invalid = external_trees[2]->generic_data()->unknown_definitions->find("Future");
        CHECK(invalid->missing_required_metadata.size() == 1 &&
              !invalid->find_metadata("priority"));
        CHECK(invalid->metadata[0].status == RecoveredMetadataStatus::invalid_value);
        CHECK(invalid->metadata[0].source.bytes == "99");
        metadata::Snapshot recovered_snapshot(*external_trees[0]);
        const metadata::Node* recovered_node = nullptr;
        for (auto child : recovered_snapshot.root().children)
            if (child->kind == "recovered definition")
                recovered_node = child;
        CHECK(recovered_node);
        bool found_version = false, found_foreign = false;
        for (auto child : recovered_node->children) {
            if (child->programmatic == "version" && child->attribute)
                found_version = memory::any_cast<int>(child->attribute->value) == 3;
            if (child->programmatic == "foreign" && child->raw_metadata)
                found_foreign = !child->attribute && child->raw_metadata->bytes == "  opaque  ";
        }
        CHECK(found_version && found_foreign);
        std::istringstream external_graph(R"({
            "Classes" = [3;"Missing";"Missing";"Native";];
            "Objects" = [3;{"Future" = 12;};
                            {"Future" = 15;};
                            {"Value" = 3;"Future" = 9;};];
        })");
        auto graph_metadata = read_graph(external_graph, format<CLegacyText>(), external);
        CHECK(memory::any_cast<int>(
                  graph_metadata.unknown_classes()[0]->find_metadata("version")->value) == 3);
        // Metadata callback failure participates in direct-object rollback.
        Native destination;
        destination.value = 7;
        auto rejected = recovery;
        rejected.capture_unknown_metadata = [](auto&, auto*,
                                               auto&) -> memory::Vector<CSerializedMetadata> {
            throw std::runtime_error("consumer capture failure");
        };
        std::istringstream changed(R"({"Value" = 2; "Future" = 10;})");
        auto read_rejects = [](auto action) {
            try {
                action();
            } catch (const std::runtime_error&) {
                return;
            }
            throw std::logic_error("expected read rejection");
        };
        read_rejects([&] { read_object(changed, destination, format<Text>(), rejected); });
        CHECK(destination.value == 7 && !destination.generic_data());
        rejected.capture_unknown_metadata = [](auto&, auto*, auto&) {
            return memory::Vector<CSerializedMetadata>{{"priority", memory::String(100, '1')}};
        };
        rejected.max_graph_bytes = 32;
        std::istringstream oversized(R"({"Value" = 2; "Future" = 10;})");
        read_rejects([&] { read_object(oversized, destination, format<Text>(), rejected); });
        CHECK(destination.value == 7 && !destination.generic_data());
        CHECK(class_registry().size() == count);
        CHECK(provider_calls() == 1);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
