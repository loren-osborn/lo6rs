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
struct EmbeddedRoot : CObject {
    Leaf single;
    std::vector<std::optional<Leaf>> nested;
    Leaf omitted;
    LO6RS_DECLARE_CLASS(EmbeddedRoot, CObject);
};
LO6RS_BEGIN_CLASS(EmbeddedRoot, "Embedded Root")
LO6RS_PROPERTY(single, "Single", object_type<Leaf>());
LO6RS_PROPERTY(nested, "Nested",
               sequence_type<std::optional<Leaf>>(optional_type(object_type<Leaf>())));
LO6RS_PROPERTY(omitted, "Omitted", object_type<Leaf>());
LO6RS_PROFILE("partial", "Partial Embedded Root", {{"single", "Single"}, {"nested", "Nested"}});
LO6RS_END_CLASS()
struct Branch : CObject {
    std::shared_ptr<Leaf> link;
    LO6RS_DECLARE_CLASS(Branch, CObject);
};
LO6RS_BEGIN_CLASS(Branch, "Branch")
LO6RS_PROPERTY(link, "Link", shared_object_type<Leaf>());
LO6RS_END_CLASS()
LO6RS_DEFINE_UNKNOWN_OBJECT(Branch, UnknownBranch, "Unknown Merge Branch")
struct NarrowRoot : CObject {
    std::shared_ptr<CObject> broad_leaf, broad_branch;
    std::shared_ptr<Branch> narrow_branch;
    LO6RS_DECLARE_CLASS(NarrowRoot, CObject);
};
LO6RS_BEGIN_CLASS(NarrowRoot, "Narrow Root")
LO6RS_PROPERTY(broad_leaf, "Broad Leaf", shared_object_type<CObject>());
LO6RS_PROPERTY(broad_branch, "Broad Branch", shared_object_type<CObject>());
LO6RS_PROPERTY(narrow_branch, "Narrow Branch", shared_object_type<Branch>());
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
        // Hand-authored recovery body: retain the original CRLF, field order,
        // escaped key, separator, and indentation. New fields use normal Text
        // indentation; undo restores the exact original layout.
        const std::string unusual =
            "\"Leaf\" {\r\n\t\"Value\"=1;\r\n \t\"Ex\\\"tra\" \t= \t[3; 4;] \t;\r\n}\n";
        Context layout_recovery;
        layout_recovery.unknown_fields = UnknownFieldPolicy::preserve;
        auto layout_leaf = std::dynamic_pointer_cast<Leaf>(read(unusual, layout_recovery));
        CHECK(layout_leaf && layout_leaf->value == 1);
        CHECK(layout_leaf->generic_properties().size() == 1);
        std::ostringstream unusual_out;
        write_tree(unusual_out, *layout_leaf, f, layout_recovery);
        CHECK(unusual_out.str() == unusual);
        Leaf copied = *layout_leaf;
        std::ostringstream copy_layout;
        write_tree(copy_layout, copied, f, layout_recovery);
        CHECK(copy_layout.str() == unusual);
        editor::Session layout_editor;
        layout_editor.select(*layout_leaf);
        layout_editor.add_generic_text("New", "8");
        auto added_layout = unusual;
        added_layout.insert(added_layout.rfind("\r\n}"), "\n    \"New\" = 8;");
        std::ostringstream added_out;
        write_tree(added_out, *layout_leaf, f, layout_recovery);
        CHECK(added_out.str() == added_layout);
        CHECK(layout_editor.undo());
        std::ostringstream undo_layout;
        write_tree(undo_layout, *layout_leaf, f, layout_recovery);
        CHECK(undo_layout.str() == unusual);
        auto injected = std::make_unique<GenericData>(*layout_leaf->generic_data());
        injected->layout->fields.at("Ex\"tra").prefix = "bad";
        layout_leaf->replace_generic_data(std::move(injected));
        std::ostringstream invalid_layout;
        THROWS(write_tree(invalid_layout, *layout_leaf, f, layout_recovery));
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
        auto narrowed = read_tree_section(ambiguous, forest.size(), f, preserve);
        CHECK(narrowed.size() == 2 && dynamic_cast<UnknownLeaf&>(*narrowed[0]).value == 4);
        const std::string iterative = R"("Narrow Root" {
    "Broad Leaf" = "Future Leaf" {
        "Value" = 9;
    };
    "Broad Branch" = "Future Branch" {
        "Link" = "Future Leaf" {
            "Value" = 8;
        };
    };
    "Narrow Branch" = "Future Branch" {
        "Link" = "";
    };
})";
        Context narrowing = preserve;
        narrowing.allow_unknown_graph_class = [](std::string_view name, const CClassInfo& base) {
            return (name == "Future Leaf" && &base == &Leaf::static_class_info()) ||
                   (name == "Future Branch" && &base == &Branch::static_class_info());
        };
        memory::UnorderedMap<std::string, int> loads;
        narrowing.load_graph_class = [&](std::string_view name, const Format&) {
            ++loads[std::string(name)];
        };
        Nonseekable iterative_input(iterative + "TAIL");
        std::istream iterative_stream(&iterative_input);
        auto iterative_root =
            std::dynamic_pointer_cast<NarrowRoot>(read_tree(iterative_stream, f, narrowing));
        CHECK(iterative_root && dynamic_cast<UnknownLeaf&>(*iterative_root->broad_leaf).value == 9);
        auto& branch = dynamic_cast<UnknownBranch&>(*iterative_root->broad_branch);
        CHECK(dynamic_cast<UnknownLeaf&>(*branch.link).value == 8);
        CHECK(branch.link->generic_data()->unknown_class ==
              iterative_root->broad_leaf->generic_data()->unknown_class);
        CHECK(branch.link->generic_data()->unknown_definitions->instance_count == 2);
        CHECK(dynamic_cast<UnknownBranch*>(iterative_root->narrow_branch.get()));
        CHECK(std::string(std::istreambuf_iterator<char>(iterative_stream), {}) == "TAIL");
        CHECK(loads.size() == 2 && loads.at("Future Leaf") == 1 && loads.at("Future Branch") == 1);
        std::ostringstream iterative_out;
        write_tree(iterative_out, *iterative_root, f, narrowing);
        CHECK(iterative_out.str() == iterative + "\n");
        Context truncated_discovery = preserve;
        truncated_discovery.max_graph_bytes = iterative.size() - 1;
        THROWS(read(iterative, truncated_discovery));
        auto opaque = iterative;
        auto leaf_end = opaque.find(";", opaque.find("Value"));
        opaque.insert(leaf_end + 1, "\n        \"Opaque\" = \"Future opaque\" {\"Value\" = 7;};");
        auto opaque_root = std::dynamic_pointer_cast<NarrowRoot>(read(opaque, narrowing));
        CHECK(opaque_root->broad_leaf->generic_properties().size() == 1);
        CHECK(!loads.contains("Future opaque"));
        auto conflict = iterative;
        auto leaf_at = conflict.find("Future Leaf", conflict.find("Link"));
        conflict.replace(leaf_at, std::string_view("Future Leaf").size(), "Future Branch");
        THROWS(read(conflict, preserve));
        auto rejected_hint = preserve;
        rejected_hint.unknown_base_for = [](std::string_view name) -> const CClassInfo* {
            return name == "Future Leaf" ? &CObject::static_class_info() : nullptr;
        };
        THROWS(read(iterative, rejected_hint));
        Context hinted = preserve;
        hinted.unknown_base_for = [](std::string_view name) -> const CClassInfo* {
            return name == "Missing" ? &Leaf::static_class_info() : nullptr;
        };
        std::istringstream hinted_forest(forest);
        auto roots = read_tree_section(hinted_forest, forest.size(), f, hinted);
        CHECK(roots.size() == 2 && dynamic_cast<UnknownLeaf&>(*roots[0]).value == 4);
        // Population evidence spans all owning roots and descendants, including
        // unresolved instances that have no opaque fields of their own.
        auto inferred = hinted;
        inferred.promote_unknown_properties = true;
        auto text_type = string_type();
        inferred.unknown_property_candidates = [=](const CUnknownPropertySet&,
                                                   const CUnknownProperty&, const Format&) {
            return memory::Vector<TypePtr>{text_type};
        };
        std::istringstream population_input(forest);
        auto population = read_tree_section(population_input, forest.size(), f, inferred);
        auto* first = population[0]->generic_data();
        auto nested = std::dynamic_pointer_cast<Root>(population[1])->children[1];
        auto* second = nested->generic_data();
        CHECK(first && second && first->unknown_class && first->unknown_definitions);
        CHECK(first->unknown_class == second->unknown_class);
        CHECK(first->unknown_definitions == second->unknown_definitions);
        CHECK(first->unknown_definitions->instance_count == 2);
        auto label = first->unknown_definitions->find("Label");
        CHECK(label && label->observed_instances == 1 && label->suggested_type == text_type);
        CHECK(second->properties.front().promoted->get<std::string>() == "a");
        CHECK(first->properties.empty());
        const CObject* population_views[] = {population[0].get(), population[1].get()};
        CHECK(encode_tree_section(population_views, f, inferred) == forest);
        editor::Session session;
        session.select(*nested);
        session.edit_promoted("Label", std::string("changed"));
        CHECK(nested->generic_properties()[0].promoted->get<std::string>() == "changed");
        CHECK(session.undo());
        CHECK(encode_tree_section(population_views, f, inferred) == forest);
        auto rejected = inferred;
        rejected.unknown_property_candidates = [](const CUnknownPropertySet&,
                                                  const CUnknownProperty&, const Format&) {
            return memory::Vector<TypePtr>{nullptr};
        };
        std::istringstream rejected_population(forest);
        THROWS(read_tree_section(rejected_population, forest.size(), f, rejected));
        // Known classes use their authoritative class identity as the population
        // key. Absence contributes to the denominator, not a default sample.
        const std::string known_forest = "\"Leaf\" {\n    \"Value\" = 1;\n    \"Extra\" = 12;\n}\n"
                                         "\"Leaf\" {\n    \"Value\" = 2;\n    \"Extra\" = 2.5;\n}\n"
                                         "\"Leaf\" {\n    \"Value\" = 3;\n}\n";
        auto known_recovery = inferred;
        known_recovery.unknown_fields = UnknownFieldPolicy::preserve;
        auto integer = integer_type<int>();
        auto floating = float_type<double>();
        known_recovery.unknown_property_candidates = [=](const CUnknownPropertySet&,
                                                         const CUnknownProperty&, const Format&) {
            return memory::Vector<TypePtr>{integer, floating};
        };
        std::istringstream known_input(known_forest);
        auto known_roots = read_tree_section(known_input, known_forest.size(), f, known_recovery);
        auto* known_first = known_roots[0]->generic_data();
        auto* known_second = known_roots[1]->generic_data();
        CHECK(known_first && known_second && !known_first->unknown_class);
        CHECK(known_first->unknown_definitions == known_second->unknown_definitions);
        CHECK(known_first->unknown_definitions->instance_count == 3);
        auto extra = known_first->unknown_definitions->find("Extra");
        CHECK(extra && extra->observed_instances == 2 && extra->suggested_type == floating);
        CHECK(known_first->properties.front().promoted->get<double>() == 12);
        CHECK(known_second->properties.front().promoted->get<double>() == 2.5);
        CHECK(!known_roots[2]->generic_data());
        const CObject* known_views[] = {known_roots[0].get(), known_roots[1].get(),
                                        known_roots[2].get()};
        CHECK(encode_tree_section(known_views, f, known_recovery) == known_forest);
        // Embedded values move through staged native assignments; population
        // evidence must be attached to their final locations, not scratch values.
        EmbeddedRoot embedded;
        embedded.single.value = 41;
        embedded.nested.resize(3);
        embedded.nested[0].emplace().value = 42;
        embedded.nested[2].emplace().value = 43;
        auto add_extra = [](std::string bytes) {
            for (auto [value, extra] : {std::pair{41, "12"}, std::pair{42, "2.5"}}) {
                const auto field = "\"Value\" = " + std::to_string(value) + ";";
                const auto at = bytes.find(field);
                CHECK(at != std::string::npos);
                bytes.insert(at + field.size(), " \"Extra\" = " + std::string(extra) + ";");
            }
            return bytes;
        };
        auto check_embedded = [&](EmbeddedRoot& result, std::size_t count = 4) {
            CHECK(result.single.generic_data());
            CHECK(result.nested[0]->generic_data());
            auto definitions = result.single.generic_data()->unknown_definitions;
            CHECK(definitions &&
                  definitions == result.nested[0]->generic_data()->unknown_definitions);
            CHECK(definitions->instance_count == count);
            auto inferred_extra = definitions->find("Extra");
            CHECK(inferred_extra && inferred_extra->observed_instances == 2 &&
                  inferred_extra->suggested_type == floating);
            CHECK(result.single.generic_properties()[0].promoted->get<double>() == 12);
            CHECK(result.nested[0]->generic_properties()[0].promoted->get<double>() == 2.5);
            CHECK(!result.nested[1] && !result.nested[2]->generic_data());
            CHECK(!result.omitted.generic_data());
        };
        std::ostringstream embedded_output;
        write_tree(embedded_output, embedded, f);
        auto embedded_bytes = add_extra(embedded_output.str());
        THROWS(read(embedded_bytes));
        auto embedded_result =
            std::dynamic_pointer_cast<EmbeddedRoot>(read(embedded_bytes, known_recovery));
        CHECK(embedded_result);
        check_embedded(*embedded_result);
        // Direct reflected reads must aggregate the same final locations, not
        // create unrelated definitions while decoding temporary nested values.
        std::ostringstream direct_output;
        write_object(direct_output, embedded, f);
        const auto direct_bytes = add_extra(direct_output.str());
        EmbeddedRoot direct;
        std::istringstream direct_input(direct_bytes);
        read_object(direct_input, direct, f, known_recovery);
        check_embedded(direct);
        auto direct_definitions = direct.single.generic_data()->unknown_definitions;
        std::ostringstream direct_before;
        write_object(direct_before, direct, f, known_recovery);
        auto callback_failure = known_recovery;
        callback_failure.unknown_property_candidates = [](const auto&, const auto&,
                                                          const auto&) -> memory::Vector<TypePtr> {
            throw std::runtime_error("candidate policy failure");
        };
        auto changed_bytes = direct_bytes;
        auto changed = changed_bytes.find("41;");
        CHECK(changed != std::string::npos);
        changed_bytes.replace(changed, 3, "91;");
        std::istringstream invalid_direct(changed_bytes);
        THROWS(read_object(invalid_direct, direct, f, callback_failure));
        CHECK(direct.single.value == 41);
        CHECK(direct.single.generic_data()->unknown_definitions == direct_definitions);
        check_embedded(direct);
        std::ostringstream direct_after;
        write_object(direct_after, direct, f, known_recovery);
        CHECK(direct_after.str() == direct_before.str());
        std::ostringstream graph_output;
        write_graph(graph_output, embedded, f);
        std::istringstream graph_input(add_extra(graph_output.str()));
        auto embedded_graph = read_graph(graph_input, f, known_recovery);
        check_embedded(dynamic_cast<EmbeddedRoot&>(embedded_graph.at(0)));
        std::ostringstream legacy_embedded_output;
        write_graph(legacy_embedded_output, embedded, legacy);
        std::istringstream legacy_embedded_input(add_extra(legacy_embedded_output.str()));
        auto legacy_embedded_graph = read_graph(legacy_embedded_input, legacy, known_recovery);
        check_embedded(dynamic_cast<EmbeddedRoot&>(legacy_embedded_graph.at(0)));
        auto partial = known_recovery;
        partial.select(EmbeddedRoot::static_class_info(), "partial");
        std::ostringstream partial_output;
        write_tree(partial_output, embedded, f, partial);
        auto partial_root =
            std::dynamic_pointer_cast<EmbeddedRoot>(read(add_extra(partial_output.str()), partial));
        CHECK(partial_root);
        check_embedded(*partial_root, 3);
        // Separate owning and inline occurrences of the same class belong to
        // one population. Their original lexical values survive typed undo.
        auto mixed_forest = known_forest + embedded_bytes;
        std::istringstream mixed_input(mixed_forest);
        auto mixed = read_tree_section(mixed_input, mixed_forest.size(), f, known_recovery);
        auto& inline_root = dynamic_cast<EmbeddedRoot&>(*mixed.back());
        auto shared_definitions = inline_root.single.generic_data()->unknown_definitions;
        CHECK(shared_definitions == mixed.front()->generic_data()->unknown_definitions);
        CHECK(shared_definitions->instance_count == 7);
        CHECK(shared_definitions->find("Extra")->observed_instances == 4);
        auto original_value = inline_root.single.generic_properties().front();
        editor::Session inline_editor;
        inline_editor.select(inline_root.single);
        inline_editor.edit_promoted("Extra", 3.5);
        CHECK(inline_root.single.generic_properties().front().promoted->get<double>() == 3.5);
        CHECK(inline_editor.undo());
        CHECK(inline_root.single.generic_properties().front() == original_value);
        EmbeddedRoot inline_copy = inline_root;
        CHECK(inline_copy.single.generic_data()->unknown_definitions == shared_definitions);
        inline_editor.select(inline_copy.single);
        inline_editor.edit_promoted("Extra", 4.5);
        CHECK(inline_root.single.generic_properties().front().promoted->get<double>() == 12);
        auto suggestion_only = known_recovery;
        suggestion_only.promote_unknown_properties = false;
        std::istringstream suggested_input(known_forest);
        auto suggested =
            read_tree_section(suggested_input, known_forest.size(), f, suggestion_only);
        CHECK(suggested[0]->generic_data()->unknown_definitions->find("Extra")->suggested_type ==
              floating);
        CHECK(!suggested[0]->generic_properties().front().promoted);
        auto single = read(missing, inferred);
        auto single_child = std::dynamic_pointer_cast<Root>(single)->children[1];
        CHECK(single_child->generic_data()->unknown_class->name() == "Missing");
        CHECK(single_child->generic_properties().front().promoted->get<std::string>() == "a");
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
        CHECK(std::dynamic_pointer_cast<Other>(read(unknown_root, root_hint)));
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
