#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...) do { if (!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while (false)
#define THROWS(...) do { bool caught = false; try { (void)(__VA_ARGS__); } catch (const std::exception&) { caught = true; } CHECK(caught); } while (false)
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
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Root, "Root")
LO6RS_PROPERTY(children, "Children", sequence_type<std::shared_ptr<Leaf>>(shared_object_type<Leaf>()));
LO6RS_PROPERTY(values, "Values", sequence_type<std::optional<std::array<int, 2>>>(optional_type(array_type<int, 2>(integer_type<int>()))));
LO6RS_END_CLASS()
class Nonseekable : public std::streambuf {
    std::string bytes_;
public:
    explicit Nonseekable(std::string bytes) : bytes_(std::move(bytes)) { setg(bytes_.data(), bytes_.data(), bytes_.data()+bytes_.size()); }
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
        root.values = {std::array<int, 2>{3,4}, std::nullopt};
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
        CHECK(copy->children[0]->value == 1 && dynamic_cast<Other&>(*copy->children[1]).label == "a" && !copy->children[2]);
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
        auto read = [&](std::string text, Context c = {}) { std::istringstream s(std::move(text)); return read_tree(s, f, c); };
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
        const std::string insertion = "        \"Leaf\" {\n            \"Value\" = 9;\n        };\n";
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
        Context denied;
        denied.allow_graph_class = [](const CClassInfo& c) { return &c != &Other::static_class_info(); };
        THROWS(read(expected, denied));
        Context small;
        small.max_collection = 2;
        THROWS(read(expected, small));
        Context shallow;
        shallow.max_depth = 2;
        THROWS(read(expected, shallow));
        THROWS(read(expected.substr(0, expected.size()-3)));
        root.children.push_back(a);
        std::ostringstream duplicate;
        THROWS(write_tree(duplicate, root, f));
        CHECK(duplicate.str().empty());
        std::cout << "merge text tree PASS\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
