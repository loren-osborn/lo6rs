#include <lo6rs/metadata.hpp>
#include <lo6rs/tree.hpp>
#include "custom.hpp"
#include <cstdlib>
#include <iostream>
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
if (const auto* missing = std::getenv("LO6RS_TEST_MISSING");
    !missing || std::string_view(missing) != "class") {
    LO6RS_CLASS_METADATA("version", 2);
}
LO6RS_CLASS_METADATA("tag", Tag{42});
LO6RS_CLASS_METADATA("enabled", false);
LO6RS_PROPERTY(value, "Value", integer_type<int>());
if (const auto* missing = std::getenv("LO6RS_TEST_MISSING");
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
        CHECK(std::any_cast<int>(native.metadata("version").value) == 2);
        CHECK(native.find_metadata("note") == nullptr);
        CHECK(std::any_cast<Tag>(native.metadata("tag").value).code == 42);
        CHECK(std::any_cast<int>(native.property("value").metadata("priority").value) == 4);
        CHECK(!std::any_cast<bool>(native.property("value").metadata("visible").value));
        CHECK(!std::any_cast<bool>(native.metadata("enabled").value));
        CHECK(std::any_cast<bool>(native.property("value").metadata("enabled").value));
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
        CHECK(std::any_cast<int>(runtime.metadata("version").value) == 3);
        CHECK(&runtime.property("value") == &native.property("value"));
        CHECK(std::any_cast<std::string>(runtime.metadata("note").value).empty());
        CHECK(std::any_cast<int>(runtime.property("extra").metadata("priority").value) == 6);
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
                CHECK(std::any_cast<Tag>(node->attribute->value).code == 42);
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
            MetadataSchema schema{{{"x"}, MetadataTarget::both, integer_type<int>(), true},
                                  {{"x"}, MetadataTarget::property, integer_type<int>(), false}};
        });
        rejects([] { MetadataSchema schema{{{"x"}, MetadataTarget::both, {}, true}}; });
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
        auto recovered = read_graph(future, format<LegacyText>(), recovery);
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
        CHECK(trees[2]->generic_data()->unknown_definitions->find("Future")
                  ->missing_required_metadata.front() == "priority");
        CHECK(class_registry().size() == count);
        CHECK(provider_calls() == 1);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
