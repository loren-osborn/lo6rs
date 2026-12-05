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
    const CClassInfo& classInfo() const override {
        return *descriptor;
    }
};
int main() {
    try {
        CHECK(provider_calls() == 1);
        auto& native = Native::staticClassInfo();
        CHECK(memory::any_cast<int>(native.metadata("version").value) == 2);
        CHECK(native.findMetadata("note") == nullptr);
        CHECK(memory::any_cast<Tag>(native.metadata("tag").value).code == 42);
        CHECK(memory::any_cast<int>(native.property("value").metadata("priority").value) == 4);
        CHECK(!memory::any_cast<bool>(native.property("value").metadata("visible").value));
        CHECK(!memory::any_cast<bool>(native.metadata("enabled").value));
        CHECK(memory::any_cast<bool>(native.property("value").metadata("enabled").value));
        CHECK(UnknownNative::staticClassInfo().findMetadata("version") == nullptr);
        auto descriptor = std::make_unique<CClassInfo>(CName{"runtime", "Runtime"}, &native);
        descriptor->addMetadata("version", 3);
        descriptor->addMetadata("note", std::string{});
        descriptor->addProperty(CName{"extra"}, &Bridge::extra, integer_type<int>());
        descriptor->addPropertyMetadata("extra", "priority", 6);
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
                invalid->addMetadata("tag", Tag{0});
            if (i >= 6)
                invalid->addProperty(CName{"extra"}, &Bridge::extra, integer_type<int>());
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
                    return std::make_unique<Bridge>(d);
                });
            } catch (const std::invalid_argument&) {
                rejected = true;
            }
            CHECK(rejected && class_registry().size() == count);
        }
        CHECK(provider_calls() == 1);
        metadata::CSnapshot snapshot;
        const metadata::CNode* native_node = nullptr;
        for (auto node : snapshot.root().children.at(0)->children)
            if (node->m_programmatic == "Native")
                native_node = node;
        CHECK(native_node);
        bool found = false;
        for (auto node : native_node->children)
            if (node->m_programmatic == "tag" && node->attribute) {
                CHECK(memory::any_cast<Tag>(node->attribute->value).code == 42);
                CHECK(node->attribute->type->nativeType() == typeid(Tag));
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
        pending.addProperty(CName{"extra"}, &Bridge::extra, integer_type<int>());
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
        recovery.unknown_classes = UnknownClassPolicy::PRESERVE;
        recovery.m_unknownFields = UnknownFieldPolicy::PRESERVE;
        std::istringstream future(R"({
            "Classes" = [3;"Missing";"Missing";"Native";];
            "Objects" = [3;{"Future" = 12;};
                            {"Future" = 15;};
                            {"Value" = 3;"Future" = 9;};];
        })");
        auto recovered = read_graph(future, format<CLegacyText>(), recovery);
        CHECK(recovered.unknown_classes().size() == 1);
        auto& missing = *recovered.unknown_classes().front();
        CHECK(missing.m_missingRequiredMetadata.size() == 1);
        CHECK(missing.m_missingRequiredMetadata.front() == "version");
        CHECK(missing.definitions->find("Future")->m_missingRequiredMetadata.size() == 1);
        CHECK(missing.definitions->find("Future")->m_missingRequiredMetadata.front() == "priority");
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
        CHECK(tree_missing->definitions->m_instanceCount == 2);
        CHECK(tree_missing->m_missingRequiredMetadata == missing.m_missingRequiredMetadata);
        CHECK(tree_missing->definitions->find("Future")->m_missingRequiredMetadata ==
              missing.definitions->find("Future")->m_missingRequiredMetadata);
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
            if (!property && set.class_name == "Missing") {
                values.push_back({"version", "3"});
                values.push_back({"note", "\"\""});
                values.push_back({"foreign", "  opaque  "});
                values.push_back({"enabled", "true"});
                values.push_back({"enabled", "false"});
                values.push_back({"tag", "<consumer:42>", Tag{42}});
            } else if (property && property->name == "Future") {
                values.push_back({"priority", set.m_unresolvedClass ? "4" : "99"});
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
        CHECK(memory::any_cast<int>(inferred->findMetadata("version")->value) == 3);
        CHECK(memory::any_cast<std::string>(inferred->findMetadata("note")->value).empty());
        CHECK(!inferred->findMetadata("foreign") && !inferred->findMetadata("enabled"));
        CHECK(inferred->metadata[2].source.bytes == "  opaque  ");
        CHECK(inferred->metadata[2].status == RecoveredMetadataStatus::UNKNOWN_KEY);
        CHECK(inferred->metadata[3].status == RecoveredMetadataStatus::DUPLICATE_KEY);
        CHECK(inferred->metadata[4].status == RecoveredMetadataStatus::DUPLICATE_KEY);
        CHECK(memory::any_cast<Tag>(inferred->findMetadata("tag")->value).code == 42);
        CHECK(inferred->metadata[5].source.bytes == "<consumer:42>");
        auto field = inferred->definitions->find("Future");
        CHECK(field->m_missingRequiredMetadata.empty());
        CHECK(memory::any_cast<int>(field->findMetadata("priority")->value) == 4);
        CHECK(!memory::any_cast<bool>(field->findMetadata("visible")->value));
        auto invalid = external_trees[2]->genericData()->m_pUnknownDefinitions->find("Future");
        CHECK(invalid->m_missingRequiredMetadata.size() == 1 &&
              !invalid->findMetadata("priority"));
        CHECK(invalid->metadata[0].status == RecoveredMetadataStatus::INVALID_VALUE);
        CHECK(invalid->metadata[0].source.bytes == "99");
        metadata::CSnapshot recovered_snapshot(*external_trees[0]);
        const metadata::CNode* recovered_node = nullptr;
        for (auto child : recovered_snapshot.root().children)
            if (child->kind == "recovered definition")
                recovered_node = child;
        CHECK(recovered_node);
        bool found_version = false, found_foreign = false;
        for (auto child : recovered_node->children) {
            if (child->m_programmatic == "version" && child->attribute)
                found_version = memory::any_cast<int>(child->attribute->value) == 3;
            if (child->m_programmatic == "foreign" && child->raw_metadata)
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
                  graph_metadata.unknown_classes()[0]->findMetadata("version")->value) == 3);
        // Metadata callback failure participates in direct-object rollback.
        Native destination;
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
