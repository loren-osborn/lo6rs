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
static const char* read_environment(const char* name_ptr) {
    return std::getenv(name_ptr);
}
#ifdef _MSC_VER
#pragma warning(pop)
#endif

using namespace lo6rs;
#define LO6RS_TEST_CHECK(x)                                                                        \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
    } while (false)
int provider_calls();
struct CNative : CObject {
    int m_value{};
    LO6RS_DECLARE_CLASS(CNative, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CNative, "Native", "Native")
if (const auto* missing_ptr = read_environment("LO6RS_TEST_MISSING");
    !missing_ptr || std::string_view(missing_ptr) != "class") {
    LO6RS_CLASS_METADATA("version", 2);
}
LO6RS_CLASS_METADATA("tag", CTag{42});
LO6RS_CLASS_METADATA("enabled", false);
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
if (const auto* missing_ptr = read_environment("LO6RS_TEST_MISSING");
    !missing_ptr || std::string_view(missing_ptr) != "property") {
    LO6RS_PROPERTY_METADATA_NAMED("value", "priority", 4);
}
LO6RS_PROPERTY_METADATA_NAMED("value", "visible", false);
LO6RS_PROPERTY_METADATA_NAMED("value", "enabled", true);
LO6RS_END_CLASS()
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CNative, CUnknownNative, "UnknownNative", "Unknown Native")
struct CBridge : CNative {
    LO6RS_DECLARE_NATIVE_CAST(CBridge, CNative);
    int m_extra{};
    const CClassInfo* m_pDescriptor;
    explicit CBridge(const CClassInfo& d) : m_pDescriptor(&d) {}
    const CClassInfo& GetClassInfo() const override {
        return *m_pDescriptor;
    }
};
int main() {
    try {
        LO6RS_TEST_CHECK(provider_calls() == 1);
        auto& native = CNative::GetStaticClassInfo();
        LO6RS_TEST_CHECK(memory::any_cast<int>(native.metadata("version").m_value) == 2);
        LO6RS_TEST_CHECK(native.findMetadata("note") == nullptr);
        LO6RS_TEST_CHECK(memory::any_cast<CTag>(native.metadata("tag").m_value).m_code == 42);
        LO6RS_TEST_CHECK(
            memory::any_cast<int>(native.property("value").metadata("priority").m_value) == 4);
        LO6RS_TEST_CHECK(
            !memory::any_cast<bool>(native.property("value").metadata("visible").m_value));
        LO6RS_TEST_CHECK(!memory::any_cast<bool>(native.metadata("enabled").m_value));
        LO6RS_TEST_CHECK(
            memory::any_cast<bool>(native.property("value").metadata("enabled").m_value));
        LO6RS_TEST_CHECK(CUnknownNative::GetStaticClassInfo().findMetadata("version") == nullptr);
        auto descriptor_ptr = std::make_unique<CClassInfo>(CName{"runtime", "Runtime"}, &native);
        descriptor_ptr->addMetadata("version", 3);
        descriptor_ptr->addMetadata("note", std::string{});
        descriptor_ptr->addProperty(CName{"extra"}, &CBridge::m_extra, integer_type<int>());
        descriptor_ptr->addPropertyMetadata("extra", "priority", 6);
        auto* const pending_runtime_ptr = descriptor_ptr.get();
        const auto* runtime_ptr =
            &register_runtime_class(std::move(descriptor_ptr), [](const CClassInfo& d) {
                return std::make_unique<CBridge>(d);
            });
        LO6RS_TEST_CHECK(runtime_ptr == pending_runtime_ptr);
        const auto& runtime = *runtime_ptr;
        LO6RS_TEST_CHECK(memory::any_cast<int>(runtime.metadata("version").m_value) == 3);
        LO6RS_TEST_CHECK(&runtime.property("value") == &native.property("value"));
        LO6RS_TEST_CHECK(memory::any_cast<std::string>(runtime.metadata("note").m_value).empty());
        LO6RS_TEST_CHECK(
            memory::any_cast<int>(runtime.property("extra").metadata("priority").m_value) == 6);
        auto instance_ptr = runtime.create();
        runtime.property("extra").set(*instance_ptr, 17);
        LO6RS_TEST_CHECK(dynamic_cast<CBridge&>(*instance_ptr).m_extra == 17);
        auto count = class_registry().size();
        for (int i = 0; i < 10; ++i) {
            auto invalid_ptr = std::make_unique<CClassInfo>(CName{"invalid", "Invalid"}, &native);
            if (i == 1)
                invalid_ptr->addMetadata("version", 0);
            if (i == 2)
                invalid_ptr->addMetadata("version", std::string("2"));
            if (i == 3) {
                invalid_ptr->addMetadata("version", 2);
                invalid_ptr->addMetadata("priority", 2);
            }
            if (i >= 4)
                invalid_ptr->addMetadata("version", 2);
            if (i == 4)
                invalid_ptr->addMetadata("undeclared", 1);
            if (i == 5)
                invalid_ptr->addMetadata("tag", CTag{0});
            if (i >= 6)
                invalid_ptr->addProperty(CName{"extra"}, &CBridge::m_extra, integer_type<int>());
            if (i == 7)
                invalid_ptr->addPropertyMetadata("extra", "priority", 11);
            if (i == 8) {
                invalid_ptr->addPropertyMetadata("extra", "priority", 1);
                invalid_ptr->addPropertyMetadata("extra", "version", 2);
            }
            if (i == 9)
                invalid_ptr->addPropertyMetadata("extra", "priority", std::string("1"));
            bool rejected_bool = false;
            try {
                register_runtime_class(std::move(invalid_ptr), [](const CClassInfo& d) {
                    return std::make_unique<CBridge>(d);
                });
            } catch (const std::invalid_argument&) {
                rejected_bool = true;
            }
            LO6RS_TEST_CHECK(rejected_bool && class_registry().size() == count);
        }
        LO6RS_TEST_CHECK(provider_calls() == 1);
        metadata::CSnapshot snapshot;
        const metadata::CNode* native_node_ptr = nullptr;
        for (auto node_ptr : snapshot.root().m_children.at(0)->m_children)
            if (node_ptr->m_programmatic == "Native")
                native_node_ptr = node_ptr;
        LO6RS_TEST_CHECK(native_node_ptr);
        bool found = false;
        for (auto node_ptr : native_node_ptr->m_children)
            if (node_ptr->m_programmatic == "tag" && node_ptr->m_attribute) {
                LO6RS_TEST_CHECK(memory::any_cast<CTag>(node_ptr->m_attribute->m_value).m_code ==
                                 42);
                LO6RS_TEST_CHECK(node_ptr->m_attribute->m_pType->nativeType() ==
                                 ilcpl::type_id<CTag>());
                found = true;
            }
        LO6RS_TEST_CHECK(found);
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
        pending.addProperty(CName{"extra"}, &CBridge::m_extra, integer_type<int>());
        pending.addPropertyMetadata("extra", "priority", 1);
        rejects([&] { pending.addPropertyMetadata("extra", "priority", 2); });
        LO6RS_TEST_CHECK(runtime.findMetadata("tag") == nullptr);
        bool sealed_bool = false;
        try {
            pending_runtime_ptr->addMetadata("note", std::string("late"));
        } catch (const std::logic_error&) {
            sealed_bool = true;
        }
        LO6RS_TEST_CHECK(sealed_bool);
        // Inferred classes and properties cannot provide metadata that the
        // missing authoritative definition would have supplied.
        using namespace lo6rs::serialization;
        CContext recovery;
        recovery.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        recovery.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
        std::istringstream future(R"({
            "Classes" = [3;"Missing";"Missing";"Native";];
            "Objects" = [3;{"Future" = 12;};
                            {"Future" = 15;};
                            {"Value" = 3;"Future" = 9;};];
        })");
        auto recovered = read_graph(future, format<CLegacyText>(), recovery);
        LO6RS_TEST_CHECK(recovered.unknownClasses().size() == 1);
        auto& missing = *recovered.unknownClasses().front();
        LO6RS_TEST_CHECK(missing.m_missingRequiredMetadata.size() == 1);
        LO6RS_TEST_CHECK(missing.m_missingRequiredMetadata.front() == "version");
        LO6RS_TEST_CHECK(missing.m_pDefinitions->find("Future")->m_missingRequiredMetadata.size() ==
                         1);
        LO6RS_TEST_CHECK(
            missing.m_pDefinitions->find("Future")->m_missingRequiredMetadata.front() ==
            "priority");
        auto known_ptr = recovered.at(2).genericData();
        LO6RS_TEST_CHECK(!known_ptr->m_pUnknownClass);
        LO6RS_TEST_CHECK(
            known_ptr->m_pUnknownDefinitions->find("Future")->m_missingRequiredMetadata.front() ==
            "priority");
        const std::string forest = R"("Missing" { "Future" = 12; }
"Missing" { "Future" = 15; }
"Native" { "Value" = 3; "Future" = 9; }
)";
        std::istringstream tree_input(forest);
        auto trees = read_tree_section(tree_input, forest.size(), format<CText>(), recovery);
        LO6RS_TEST_CHECK(trees.size() == 3);
        auto tree_missing_ptr = trees[0]->genericData()->m_pUnknownClass;
        LO6RS_TEST_CHECK(tree_missing_ptr &&
                         tree_missing_ptr == trees[1]->genericData()->m_pUnknownClass);
        LO6RS_TEST_CHECK(tree_missing_ptr->m_pDefinitions->m_instanceCount == 2);
        LO6RS_TEST_CHECK(tree_missing_ptr->m_missingRequiredMetadata ==
                         missing.m_missingRequiredMetadata);
        LO6RS_TEST_CHECK(
            tree_missing_ptr->m_pDefinitions->find("Future")->m_missingRequiredMetadata ==
            missing.m_pDefinitions->find("Future")->m_missingRequiredMetadata);
        LO6RS_TEST_CHECK(trees[2]
                             ->genericData()
                             ->m_pUnknownDefinitions->find("Future")
                             ->m_missingRequiredMetadata.front() == "priority");
        // A consumer's independently parsed descriptor section supplies original
        // value bytes; no metadata placement is imposed on the object grammar.
        auto external = recovery;
        external.policy().m_captureUnknownMetadata = [](const CUnknownPropertySet& set,
                                                        const CUnknownProperty* property_ptr,
                                                        const CFormat&) {
            memory::Vector<CSerializedMetadata> values;
            if (!property_ptr && set.m_className == "Missing") {
                values.push_back({"version", "3"});
                values.push_back({"note", "\"\""});
                values.push_back({"foreign", "  opaque  "});
                values.push_back({"enabled", "true"});
                values.push_back({"enabled", "false"});
                values.push_back({"tag", "<consumer:42>", CTag{42}});
            } else if (property_ptr && property_ptr->m_name == "Future") {
                values.push_back({"priority", set.m_bUnresolvedClass ? "4" : "99"});
                values.push_back({"visible", "false"});
            }
            return values;
        };
        std::istringstream external_tree(forest);
        auto external_trees =
            read_tree_section(external_tree, forest.size(), format<CText>(), external);
        auto inferred_ptr = external_trees[0]->genericData()->m_pUnknownClass;
        LO6RS_TEST_CHECK(inferred_ptr == external_trees[1]->genericData()->m_pUnknownClass);
        LO6RS_TEST_CHECK(inferred_ptr->m_missingRequiredMetadata.empty());
        LO6RS_TEST_CHECK(memory::any_cast<int>(inferred_ptr->findMetadata("version")->m_value) ==
                         3);
        LO6RS_TEST_CHECK(
            memory::any_cast<std::string>(inferred_ptr->findMetadata("note")->m_value).empty());
        LO6RS_TEST_CHECK(!inferred_ptr->findMetadata("foreign") &&
                         !inferred_ptr->findMetadata("enabled"));
        LO6RS_TEST_CHECK(inferred_ptr->m_metadata[2].m_source.m_bytes == "  opaque  ");
        LO6RS_TEST_CHECK(inferred_ptr->m_metadata[2].m_status ==
                         RecoveredMetadataStatus::UNKNOWN_KEY);
        LO6RS_TEST_CHECK(inferred_ptr->m_metadata[3].m_status ==
                         RecoveredMetadataStatus::DUPLICATE_KEY);
        LO6RS_TEST_CHECK(inferred_ptr->m_metadata[4].m_status ==
                         RecoveredMetadataStatus::DUPLICATE_KEY);
        LO6RS_TEST_CHECK(
            memory::any_cast<CTag>(inferred_ptr->findMetadata("tag")->m_value).m_code == 42);
        LO6RS_TEST_CHECK(inferred_ptr->m_metadata[5].m_source.m_bytes == "<consumer:42>");
        auto field_ptr = inferred_ptr->m_pDefinitions->find("Future");
        LO6RS_TEST_CHECK(field_ptr->m_missingRequiredMetadata.empty());
        LO6RS_TEST_CHECK(memory::any_cast<int>(field_ptr->findMetadata("priority")->m_value) == 4);
        LO6RS_TEST_CHECK(!memory::any_cast<bool>(field_ptr->findMetadata("visible")->m_value));
        auto invalid_ptr = external_trees[2]->genericData()->m_pUnknownDefinitions->find("Future");
        LO6RS_TEST_CHECK(invalid_ptr->m_missingRequiredMetadata.size() == 1 &&
                         !invalid_ptr->findMetadata("priority"));
        LO6RS_TEST_CHECK(invalid_ptr->m_metadata[0].m_status ==
                         RecoveredMetadataStatus::INVALID_VALUE);
        LO6RS_TEST_CHECK(invalid_ptr->m_metadata[0].m_source.m_bytes == "99");
        metadata::CSnapshot recovered_snapshot(*external_trees[0]);
        const metadata::CNode* recovered_node_ptr = nullptr;
        for (auto child_ptr : recovered_snapshot.root().m_children)
            if (child_ptr->m_kind == "recovered definition")
                recovered_node_ptr = child_ptr;
        LO6RS_TEST_CHECK(recovered_node_ptr);
        bool found_version_bool = false, found_foreign_bool = false;
        for (auto child_ptr : recovered_node_ptr->m_children) {
            if (child_ptr->m_programmatic == "version" && child_ptr->m_attribute)
                found_version_bool = memory::any_cast<int>(child_ptr->m_attribute->m_value) == 3;
            if (child_ptr->m_programmatic == "foreign" && child_ptr->m_rawMetadata)
                found_foreign_bool =
                    !child_ptr->m_attribute && child_ptr->m_rawMetadata->m_bytes == "  opaque  ";
        }
        LO6RS_TEST_CHECK(found_version_bool && found_foreign_bool);
        std::istringstream external_graph(R"({
            "Classes" = [3;"Missing";"Missing";"Native";];
            "Objects" = [3;{"Future" = 12;};
                            {"Future" = 15;};
                            {"Value" = 3;"Future" = 9;};];
        })");
        auto graph_metadata = read_graph(external_graph, format<CLegacyText>(), external);
        LO6RS_TEST_CHECK(
            memory::any_cast<int>(
                graph_metadata.unknownClasses()[0]->findMetadata("version")->m_value) == 3);
        // Metadata callback failure participates in direct-object rollback.
        CNative destination;
        destination.m_value = 7;
        auto rejected = recovery;
        rejected.policy().m_captureUnknownMetadata =
            [](auto&, auto*, auto&) -> memory::Vector<CSerializedMetadata> {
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
        LO6RS_TEST_CHECK(destination.m_value == 7 && !destination.genericData());
        rejected.policy().m_captureUnknownMetadata = [](auto&, auto*, auto&) {
            return memory::Vector<CSerializedMetadata>{{"priority", memory::String(100, '1')}};
        };
        rejected.limits().m_maxGraphBytes = 32;
        std::istringstream oversized(R"({"Value" = 2; "Future" = 10;})");
        read_rejects([&] { read_object(oversized, destination, format<CText>(), rejected); });
        LO6RS_TEST_CHECK(destination.m_value == 7 && !destination.genericData());
        LO6RS_TEST_CHECK(class_registry().size() == count);
        LO6RS_TEST_CHECK(provider_calls() == 1);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
