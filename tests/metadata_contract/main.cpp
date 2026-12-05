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
struct CNative : CObject {
    int value{};
    LO6RS_DECLARE_CLASS(CNative, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CNative, "Native", "Native")
if (const auto* missing = read_environment("LO6RS_TEST_MISSING");
    !missing || std::string_view(missing) != "class") {
    LO6RS_CLASS_METADATA("version", 2);
}
LO6RS_CLASS_METADATA("tag", CTag{42});
LO6RS_CLASS_METADATA("enabled", false);
LO6RS_PROPERTY(value, "Value", integer_type<int>());
if (const auto* missing = read_environment("LO6RS_TEST_MISSING");
    !missing || std::string_view(missing) != "property") {
    LO6RS_PROPERTY_METADATA(value, "priority", 4);
}
LO6RS_PROPERTY_METADATA(value, "visible", false);
LO6RS_PROPERTY_METADATA(value, "enabled", true);
LO6RS_END_CLASS()
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CNative, CUnknownNative, "UnknownNative", "Unknown Native")
struct CBridge : CNative {
    int extra{};
    const CClassInfo* descriptor;
    explicit CBridge(const CClassInfo& d) : descriptor(&d) {}
    const CClassInfo& classInfo() const override {
        return *descriptor;
    }
};
int main() {
    try {
        CHECK(provider_calls() == 1);
        auto& native = CNative::staticClassInfo();
        CHECK(memory::any_cast<int>(native.metadata("version").m_value) == 2);
        CHECK(native.findMetadata("note") == nullptr);
        CHECK(memory::any_cast<CTag>(native.metadata("tag").m_value).m_code == 42);
        CHECK(memory::any_cast<int>(native.property("value").metadata("priority").m_value) == 4);
        CHECK(!memory::any_cast<bool>(native.property("value").metadata("visible").m_value));
        CHECK(!memory::any_cast<bool>(native.metadata("enabled").m_value));
        CHECK(memory::any_cast<bool>(native.property("value").metadata("enabled").m_value));
        CHECK(CUnknownNative::staticClassInfo().findMetadata("version") == nullptr);
        auto descriptor = std::make_unique<CClassInfo>(CName{"runtime", "Runtime"}, &native);
        descriptor->addMetadata("version", 3);
        descriptor->addMetadata("note", std::string{});
        descriptor->addProperty(CName{"extra"}, &CBridge::extra, integer_type<int>());
        descriptor->addPropertyMetadata("extra", "priority", 6);
        auto* const pending_runtime = descriptor.get();
        const auto* runtime_ptr = &register_runtime_class(
            std::move(descriptor), [](const CClassInfo& d) { return std::make_unique<CBridge>(d); });
        CHECK(runtime_ptr == pending_runtime);
        const auto& runtime = *runtime_ptr;
        CHECK(memory::any_cast<int>(runtime.metadata("version").m_value) == 3);
        CHECK(&runtime.property("value") == &native.property("value"));
        CHECK(memory::any_cast<std::string>(runtime.metadata("note").m_value).empty());
        CHECK(memory::any_cast<int>(runtime.property("extra").metadata("priority").m_value) == 6);
        auto instance = runtime.create();
        runtime.property("extra").set(*instance, 17);
        CHECK(dynamic_cast<CBridge&>(*instance).extra == 17);
        auto count = class_registry().size();
        for (int i = 0; i < 10; ++i) {
            auto invalid = std::make_unique<CClassInfo>(CName{"invalid", "Invalid"}, &native);
            if (i == 1)
                invalid->addMetadata("version", 0);
            if (i == 2)
                invalid->addMetadata("version", std::string("2"));
            if (i == 3) {
                invalid->addMetadata("version", 2);
                invalid->addMetadata("priority", 2);
            }
            if (i >= 4)
                invalid->addMetadata("version", 2);
            if (i == 4)
                invalid->addMetadata("undeclared", 1);
            if (i == 5)
                invalid->addMetadata("tag", CTag{0});
            if (i >= 6)
                invalid->addProperty(CName{"extra"}, &CBridge::extra, integer_type<int>());
            if (i == 7)
                invalid->addPropertyMetadata("extra", "priority", 11);
            if (i == 8) {
                invalid->addPropertyMetadata("extra", "priority", 1);
                invalid->addPropertyMetadata("extra", "version", 2);
            }
            if (i == 9)
                invalid->addPropertyMetadata("extra", "priority", std::string("1"));
            bool rejected = false;
            try {
                register_runtime_class(std::move(invalid), [](const CClassInfo& d) {
                    return std::make_unique<CBridge>(d);
                });
            } catch (const std::invalid_argument&) {
                rejected = true;
            }
            CHECK(rejected && class_registry().size() == count);
        }
        CHECK(provider_calls() == 1);
        metadata::CSnapshot snapshot;
        const metadata::CNode* native_node = nullptr;
        for (auto node : snapshot.root().m_children.at(0)->m_children)
            if (node->m_programmatic == "Native")
                native_node = node;
        CHECK(native_node);
        bool found = false;
        for (auto node : native_node->m_children)
            if (node->m_programmatic == "tag" && node->m_attribute) {
                CHECK(memory::any_cast<CTag>(node->m_attribute->m_value).m_code == 42);
                CHECK(node->m_attribute->m_pType->nativeType() == typeid(CTag));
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
            CMetadataSchema schema{{{"x"}, MetadataTarget::BOTH, integer_type<int>(), true},
                                  {{"x"}, MetadataTarget::PROPERTY, integer_type<int>(), false}};
        });
        rejects([] { CMetadataSchema schema{{{"x"}, MetadataTarget::BOTH, {}, true}}; });
        CClassInfo pending(CName{"pending"}, &native);
        pending.addMetadata("version", 2);
        rejects([&] { pending.addMetadata("version", 3); });
        rejects([&] { pending.addPropertyMetadata("value", "priority", 1); });
        pending.addProperty(CName{"extra"}, &CBridge::extra, integer_type<int>());
        pending.addPropertyMetadata("extra", "priority", 1);
        rejects([&] { pending.addPropertyMetadata("extra", "priority", 2); });
        CHECK(runtime.findMetadata("tag") == nullptr);
        bool sealed = false;
        try {
            pending_runtime->addMetadata("note", std::string("late"));
        } catch (const std::logic_error&) {
            sealed = true;
        }
        CHECK(sealed);
        // Inferred classes and properties cannot provide metadata that the
        // missing authoritative definition would have supplied.
        using namespace lo6rs::serialization;
        CContext recovery;
        recovery.m_unknownClasses = UnknownClassPolicy::PRESERVE;
        recovery.m_unknownFields = UnknownFieldPolicy::PRESERVE;
        std::istringstream future(R"({
            "Classes" = [3;"Missing";"Missing";"Native";];
            "Objects" = [3;{"Future" = 12;};
                            {"Future" = 15;};
                            {"Value" = 3;"Future" = 9;};];
        })");
        auto recovered = read_graph(future, format<CLegacyText>(), recovery);
        CHECK(recovered.unknownClasses().size() == 1);
        auto& missing = *recovered.unknownClasses().front();
        CHECK(missing.m_missingRequiredMetadata.size() == 1);
        CHECK(missing.m_missingRequiredMetadata.front() == "version");
        CHECK(missing.m_pDefinitions->find("Future")->m_missingRequiredMetadata.size() == 1);
        CHECK(missing.m_pDefinitions->find("Future")->m_missingRequiredMetadata.front() == "priority");
        auto known = recovered.at(2).genericData();
        CHECK(!known->m_pUnknownClass);
        CHECK(known->m_pUnknownDefinitions->find("Future")->m_missingRequiredMetadata.front() ==
              "priority");
        const std::string forest = R"("Missing" { "Future" = 12; }
"Missing" { "Future" = 15; }
"Native" { "Value" = 3; "Future" = 9; }
)";
        std::istringstream tree_input(forest);
        auto trees = read_tree_section(tree_input, forest.size(), format<CText>(), recovery);
        CHECK(trees.size() == 3);
        auto tree_missing = trees[0]->genericData()->m_pUnknownClass;
        CHECK(tree_missing && tree_missing == trees[1]->genericData()->m_pUnknownClass);
        CHECK(tree_missing->m_pDefinitions->m_instanceCount == 2);
        CHECK(tree_missing->m_missingRequiredMetadata == missing.m_missingRequiredMetadata);
        CHECK(tree_missing->m_pDefinitions->find("Future")->m_missingRequiredMetadata ==
              missing.m_pDefinitions->find("Future")->m_missingRequiredMetadata);
        CHECK(trees[2]
                  ->genericData()
                  ->m_pUnknownDefinitions->find("Future")
                  ->m_missingRequiredMetadata.front() == "priority");
        // A consumer's independently parsed descriptor section supplies original
        // value bytes; no metadata placement is imposed on the object grammar.
        auto external = recovery;
        external.m_captureUnknownMetadata = [](const CUnknownPropertySet& set,
                                               const CUnknownProperty* property, const CFormat&) {
            memory::Vector<CSerializedMetadata> values;
            if (!property && set.m_className == "Missing") {
                values.push_back({"version", "3"});
                values.push_back({"note", "\"\""});
                values.push_back({"foreign", "  opaque  "});
                values.push_back({"enabled", "true"});
                values.push_back({"enabled", "false"});
                values.push_back({"tag", "<consumer:42>", CTag{42}});
            } else if (property && property->m_name == "Future") {
                values.push_back({"priority", set.m_bUnresolvedClass ? "4" : "99"});
                values.push_back({"visible", "false"});
            }
            return values;
        };
        std::istringstream external_tree(forest);
        auto external_trees =
            read_tree_section(external_tree, forest.size(), format<CText>(), external);
        auto inferred = external_trees[0]->genericData()->m_pUnknownClass;
        CHECK(inferred == external_trees[1]->genericData()->m_pUnknownClass);
        CHECK(inferred->m_missingRequiredMetadata.empty());
        CHECK(memory::any_cast<int>(inferred->findMetadata("version")->m_value) == 3);
        CHECK(memory::any_cast<std::string>(inferred->findMetadata("note")->m_value).empty());
        CHECK(!inferred->findMetadata("foreign") && !inferred->findMetadata("enabled"));
        CHECK(inferred->m_metadata[2].m_source.m_bytes == "  opaque  ");
        CHECK(inferred->m_metadata[2].m_status == RecoveredMetadataStatus::UNKNOWN_KEY);
        CHECK(inferred->m_metadata[3].m_status == RecoveredMetadataStatus::DUPLICATE_KEY);
        CHECK(inferred->m_metadata[4].m_status == RecoveredMetadataStatus::DUPLICATE_KEY);
        CHECK(memory::any_cast<CTag>(inferred->findMetadata("tag")->m_value).m_code == 42);
        CHECK(inferred->m_metadata[5].m_source.m_bytes == "<consumer:42>");
        auto field = inferred->m_pDefinitions->find("Future");
        CHECK(field->m_missingRequiredMetadata.empty());
        CHECK(memory::any_cast<int>(field->findMetadata("priority")->m_value) == 4);
        CHECK(!memory::any_cast<bool>(field->findMetadata("visible")->m_value));
        auto invalid = external_trees[2]->genericData()->m_pUnknownDefinitions->find("Future");
        CHECK(invalid->m_missingRequiredMetadata.size() == 1 &&
              !invalid->findMetadata("priority"));
        CHECK(invalid->m_metadata[0].m_status == RecoveredMetadataStatus::INVALID_VALUE);
        CHECK(invalid->m_metadata[0].m_source.m_bytes == "99");
        metadata::CSnapshot recovered_snapshot(*external_trees[0]);
        const metadata::CNode* recovered_node = nullptr;
        for (auto child : recovered_snapshot.root().m_children)
            if (child->m_kind == "recovered definition")
                recovered_node = child;
        CHECK(recovered_node);
        bool found_version = false, found_foreign = false;
        for (auto child : recovered_node->m_children) {
            if (child->m_programmatic == "version" && child->m_attribute)
                found_version = memory::any_cast<int>(child->m_attribute->m_value) == 3;
            if (child->m_programmatic == "foreign" && child->m_rawMetadata)
                found_foreign = !child->m_attribute && child->m_rawMetadata->m_bytes == "  opaque  ";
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
                  graph_metadata.unknownClasses()[0]->findMetadata("version")->m_value) == 3);
        // Metadata callback failure participates in direct-object rollback.
        CNative destination;
        destination.value = 7;
        auto rejected = recovery;
        rejected.m_captureUnknownMetadata = [](auto&, auto*,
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
        read_rejects([&] { read_object(changed, destination, format<CText>(), rejected); });
        CHECK(destination.value == 7 && !destination.genericData());
        rejected.m_captureUnknownMetadata = [](auto&, auto*, auto&) {
            return memory::Vector<CSerializedMetadata>{{"priority", memory::String(100, '1')}};
        };
        rejected.m_maxGraphBytes = 32;
        std::istringstream oversized(R"({"Value" = 2; "Future" = 10;})");
        read_rejects([&] { read_object(oversized, destination, format<CText>(), rejected); });
        CHECK(destination.value == 7 && !destination.genericData());
        CHECK(class_registry().size() == count);
        CHECK(provider_calls() == 1);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
