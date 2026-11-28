#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct Leaf : CObject {
    int value = 1;
    LO6RS_DECLARE_CLASS(Leaf, CObject);
};
struct Other : Leaf {
    std::string label = "a";
    LO6RS_DECLARE_CLASS(Other, Leaf);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Leaf, UnknownLeaf, "Unknown Merge Leaf")
struct Root : CObject {
    std::vector<std::shared_ptr<Leaf>> children;
    std::vector<std::optional<std::array<int, 2>>> values;
    LO6RS_DECLARE_CLASS(Root, CObject);
};
LO6RS_BEGIN_CLASS(Leaf, "Leaf")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Other, "Other")
LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_PROFILE_NAMED("historical", "Historical Other", "missing", "Missing", {{"label", "Label"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Root, "Root")
LO6RS_PROPERTY(children, "Children",
               sequence_type<std::shared_ptr<Leaf>>(shared_object_type<Leaf>()));
LO6RS_PROPERTY(values, "Values",
               sequence_type<std::optional<std::array<int, 2>>>(
                   optional_type(array_type<int, 2>(integer_type<int>()))));
LO6RS_END_CLASS()
class Nonseekable : public std::streambuf {
    std::string bytes_;

public:
    explicit Nonseekable(std::string bytes) : bytes_(std::move(bytes)) {
        setg(bytes_.data(), bytes_.data(), bytes_.data() + bytes_.size());
    }
};
int main() {
    try {
        auto& f = format<MergeText>();
        // Old counted data must have an explicit, independently selectable tag.
        auto& legacy = format<LegacyText>();
        CHECK(legacy.id == "legacy-text" && !legacy.sequence_has_item && !legacy.inline_graph);
        std::stringstream counted;
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), legacy, counted,
                       std::vector<int>{3, 4}, {});
        CHECK(counted.str() == "[2;3;4;]");
        CHECK(read_dispatch<std::vector<int>>(static_cast<ConfiguredFormats*>(nullptr), legacy,
                                              counted, {}) == std::vector<int>({3, 4}));
        std::istringstream truncated("[2;3;]");
        THROWS(read_dispatch<std::vector<int>>(static_cast<ConfiguredFormats*>(nullptr), legacy,
                                               truncated, {}));
        std::istringstream uncounted("[3;4;]");
        THROWS(read_dispatch<std::vector<int>>(static_cast<ConfiguredFormats*>(nullptr), legacy,
                                               uncounted, {}));
        Root root;
        auto a = std::make_shared<Leaf>();
        auto b = std::make_shared<Other>();
        b->value = 2;
        root.children = {a, b, nullptr};
        root.values = {std::array<int, 2>{3, 4}, std::nullopt};
        std::ostringstream out;
        write_tree(out, root, f);
        const std::string expected = R"("Root" {
    "Children" = [
        "Leaf" {
            "Value" = 1;
        };
        "Other" {
            "Value" = 2;
            "Label" = "a";
        };
        "";
    ];
    "Values" = [
        [
            [
                3;
                4;
            ];
        ];
        [];
    ];
}
)";
        CHECK(out.str() == expected);
        Nonseekable buffer(expected);
        std::istream in(&buffer);
        auto copy = std::dynamic_pointer_cast<Root>(read_tree(in, f));
        CHECK(copy && copy->children.size() == 3 && copy->values == root.values);
        CHECK(copy->children[0]->value == 1 &&
              dynamic_cast<Other&>(*copy->children[1]).label == "a" && !copy->children[2]);
        std::ostringstream again;
        write_tree(again, *copy, f);
        CHECK(again.str() == expected);
        for (auto codec : {&format<Binary>(), &format<Wire>()}) {
            std::stringstream bytes;
            write_tree(bytes, root, *codec);
            auto restored = std::dynamic_pointer_cast<Root>(read_tree(bytes, *codec));
            CHECK(restored && restored->children.size() == 3 && restored->values == root.values);
            CHECK(dynamic_cast<Other&>(*restored->children[1]).label == "a");
        }
        auto read = [&](std::string text, Context c = {}) {
            std::istringstream s(std::move(text));
            return read_tree(s, f, c);
        };
        // Independent branches of a tree document edit a property and insert
        // an element. Neither requires rewriting a count or assigning IDs.
        auto edit_branch = std::dynamic_pointer_cast<Root>(read(expected));
        edit_branch->children[0]->value = 8;
        auto edited = expected;
        edited.replace(edited.find("\"Value\" = 1;"), 12, "\"Value\" = 8;");
        std::ostringstream edited_out;
        write_tree(edited_out, *edit_branch, f);
        CHECK(edited_out.str() == edited);
        auto insert_branch = std::dynamic_pointer_cast<Root>(read(expected));
        auto added = std::make_shared<Leaf>();
        added->value = 9;
        insert_branch->children.insert(insert_branch->children.begin() + 2, added);
        const std::string insertion =
            "        \"Leaf\" {\n            \"Value\" = 9;\n        };\n";
        auto inserted = expected;
        inserted.insert(inserted.find("        \"\";"), insertion);
        std::ostringstream inserted_out;
        write_tree(inserted_out, *insert_branch, f);
        CHECK(inserted_out.str() == inserted);
        auto merged = edited;
        merged.insert(merged.find("        \"\";"), insertion);
        auto combined = std::dynamic_pointer_cast<Root>(read(merged));
        CHECK(combined && combined->children.size() == 4);
        CHECK(combined->children[0]->value == 8 && combined->children[2]->value == 9);
        std::ostringstream combined_out;
        write_tree(combined_out, *combined, f);
        CHECK(combined_out.str() == merged);
        auto wrong = expected;
        wrong.replace(wrong.find("\"Leaf\""), 6, "\"Root\"");
        THROWS(read(wrong));
        auto missing = expected;
        missing.replace(missing.find("\"Other\""), 7, "\"Missing\"");
        THROWS(read(missing));
        Context preserve;
        preserve.unknown_classes = UnknownClassPolicy::preserve;
        auto recovered = std::dynamic_pointer_cast<Root>(read(missing, preserve));
        CHECK(recovered && recovered->children.size() == 3);
        auto unknown = std::dynamic_pointer_cast<UnknownLeaf>(recovered->children[1]);
        CHECK(unknown && unknown->value == 2);
        CHECK(unknown->generic_data()->unknown_class_name == "Missing" &&
              unknown->generic_data()->unknown_base == &Leaf::static_class_info());
        CHECK(unknown->generic_properties().size() == 1 &&
              unknown->generic_properties()[0].key == "Label");
        std::ostringstream recovered_out;
        write_tree(recovered_out, *recovered, f, preserve);
        CHECK(recovered_out.str() == missing);
        std::ostringstream strict_out;
        THROWS(write_tree(strict_out, *recovered, f));
        CHECK(strict_out.str().empty());
        std::ostringstream wrong_format;
        THROWS(write_tree(wrong_format, *recovered, format<Binary>(), preserve));
        CHECK(wrong_format.str().empty());
        Context historical;
        historical.select(Other::static_class_info(), "historical");
        auto authoritative = std::dynamic_pointer_cast<Root>(read(recovered_out.str(), historical));
        CHECK(dynamic_cast<Other&>(*authoritative->children[1]).label == "a");
        Context reject_unknown = preserve;
        reject_unknown.allow_graph_class = [](const CClassInfo&) { return true; };
        THROWS(read(missing, reject_unknown));
        reject_unknown.allow_unknown_graph_class = [](std::string_view name,
                                                      const CClassInfo& base) {
            return name == "Missing" && &base == &Leaf::static_class_info();
        };
        CHECK(read(missing, reject_unknown));
        reject_unknown.allow_unknown_graph_class = [](std::string_view, const CClassInfo&) {
            return false;
        };
        THROWS(read(missing, reject_unknown));
        std::ostringstream denied_unknown;
        THROWS(write_tree(denied_unknown, *recovered, f, reject_unknown));
        CHECK(denied_unknown.str().empty());
        THROWS(read(missing.substr(0, missing.find("\"Label\"") + 12), preserve));
        THROWS(read(wrong, preserve));
        const std::string unknown_root = "\"Missing\" {\n    \"Value\" = 4;\n}\n";
        const auto forest = unknown_root + missing;
        std::istringstream ambiguous(forest);
        THROWS(read_tree_section(ambiguous, forest.size(), f, preserve));
        Context hinted = preserve;
        hinted.unknown_base_for = [](std::string_view name) -> const CClassInfo* {
            return name == "Missing" ? &Leaf::static_class_info() : nullptr;
        };
        std::istringstream hinted_forest(forest);
        auto roots = read_tree_section(hinted_forest, forest.size(), f, hinted);
        CHECK(roots.size() == 2 && dynamic_cast<UnknownLeaf&>(*roots[0]).value == 4);
        const CObject* root_views[] = {roots[0].get(), roots[1].get()};
        CHECK(encode_tree_section(root_views, f, hinted) == forest);
        // Reversing the roots permits a later less-specific constraint.
        const auto reversed = missing + unknown_root;
        std::istringstream reversed_input(reversed);
        auto reversed_roots = read_tree_section(reversed_input, reversed.size(), f, preserve);
        CHECK(reversed_roots.size() == 2 &&
              dynamic_cast<UnknownLeaf&>(*reversed_roots[1]).value == 4);
        Context root_hint = preserve;
        root_hint.unknown_root_base = &Leaf::static_class_info();
        CHECK(std::dynamic_pointer_cast<UnknownLeaf>(read(unknown_root, root_hint)));
        root_hint.unknown_root_base = &Other::static_class_info();
        THROWS(read(unknown_root, root_hint)); // no placeholder factory for Other
        const auto& custom = format<CustomTreeBody>();
        std::istringstream custom_known(expected);
        CHECK(read_tree(custom_known, custom, preserve));
        std::istringstream custom_in(missing);
        THROWS(read_tree(custom_in, custom, preserve));
        Context denied;
        denied.allow_graph_class = [](const CClassInfo& c) {
            return &c != &Other::static_class_info();
        };
        THROWS(read(expected, denied));
        Context small;
        small.max_collection = 2;
        THROWS(read(expected, small));
        Context shallow;
        shallow.max_depth = 2;
        THROWS(read(expected, shallow));
        THROWS(read(expected.substr(0, expected.size() - 3)));
        root.children.push_back(a);
        std::ostringstream duplicate;
        THROWS(write_tree(duplicate, root, f));
        CHECK(duplicate.str().empty());
        std::cout << "merge text tree PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
