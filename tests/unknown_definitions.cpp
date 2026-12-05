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
struct Sample : CObject {
    int value = 0;
    LO6RS_DECLARE_CLASS(Sample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(Sample, "SampleID", "Sample")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_END_CLASS()

int main() {
    try {
        const std::string bytes = R"({
  "Classes" = [7;"Missing A";"Missing A";"Missing A";"SampleID";"Sample";"Sample";"Sample";];
  "Objects" = [7;
    {"Extra"  =  0012 \t;"Nested" = [2; 1; 2;];"Mixed" = 1;"Prefix" = 1 2;};
    {"Extra" = 2.5;"Mixed" = "not a number";};
    {};
    {"Extra" = "different";};
    {"Value" = 1;"Extra" = true;};
    {"Value" = 2;"Extra" = false;};
    {"Value" = 3;};];
})";
        auto input = bytes;
        input.replace(input.find("\\t"), 2, "\t");
        Context c;
        c.unknown_classes = UnknownClassPolicy::PRESERVE;
        c.unknown_fields = UnknownFieldPolicy::PRESERVE;
        const auto registry_size = class_registry().size();
        auto integer = integer_type<int>();
        auto floating = float_type<double>();
        auto boolean = boolean_type();
        auto string = string_type();
        auto collection = sequence_type<int>(integer);
        c.unknown_property_candidates = [&](const CUnknownPropertySet& population,
                                            const CUnknownProperty&, const Format& format) {
            CHECK(population.instance_count > 0 && format.id == "legacy-text");
            return memory::Vector<TypePtr>{integer, floating, boolean, string, collection};
        };
        auto read_with = [](const std::string& text, const Context& options) {
            std::istringstream stream(text);
            return read_graph(stream, format<CLegacyText>(), options);
        };
        auto read = [&](const std::string& text) { return read_with(text, c); };
        auto graph = read(input);
        CHECK(graph.unknown_classes().size() == 2);
        CHECK(graph.unknown_property_sets().size() == 3);
        auto first = graph.at(0).generic_data();
        auto second = graph.at(1).generic_data();
        auto empty = graph.at(2).generic_data();
        auto different = graph.at(3).generic_data();
        auto known = graph.at(4).generic_data();
        CHECK(first && second && empty && different && known);
        CHECK(first->unknown_class && first->unknown_definitions);
        CHECK(first->unknown_class == second->unknown_class &&
              first->unknown_class == empty->unknown_class);
        CHECK(first->unknown_class != different->unknown_class);
        CHECK(first->unknown_class->name() == "Missing A");
        CHECK(&first->unknown_class->native_base() == &CObject::static_class_info());
        auto definition = first->unknown_definitions;
        CHECK(definition == second->unknown_definitions &&
              definition == empty->unknown_definitions);
        CHECK(definition == first->unknown_class->definitions);
        CHECK(definition->instance_count == 3 && definition->format == "legacy-text");
        CHECK(definition->properties.size() == 4);
        CHECK(definition->find("Extra")->suggested_type == floating);
        CHECK(definition->find("Nested")->suggested_type == collection);
        CHECK(!definition->find("Mixed")->suggested_type);
        CHECK(!definition->find("Prefix")->suggested_type);
        CHECK(different->unknown_definitions->find("Extra")->suggested_type == string);
        CHECK(known->unknown_definitions->find("Extra")->suggested_type == boolean);
        CHECK(definition->find("Extra")->observed_instances == 2);
        CHECK(definition->find("Nested")->observed_instances == 1);
        CHECK(!definition->find("Absent"));
        CHECK(definition->find("Extra") != different->unknown_definitions->find("Extra"));
        CHECK(!known->unknown_class && known->unknown_definitions);
        CHECK(known->unknown_definitions == graph.at(5).generic_data()->unknown_definitions);
        CHECK(known->unknown_definitions->native_class == &Sample::static_class_info());
        // A serialized unknown human name can equal a known programmatic name.
        // The two logical key domains remain independently identifiable.
        CHECK(different->unknown_definitions->class_name == known->unknown_definitions->class_name);
        CHECK(different->unknown_definitions->unresolved_class);
        CHECK(!known->unknown_definitions->unresolved_class);
        CHECK(known->unknown_definitions->instance_count == 3);
        CHECK(known->unknown_definitions->find("Extra")->observed_instances == 2);
        CHECK(!graph.at(6).generic_data());
        CHECK(first->properties[0].value.render() == "0012 \t");
        CHECK(second->properties[0].value.render() == "2.5");
        CHECK(empty->properties.empty());
        std::ostringstream exported;
        write_graph(exported, graph, format<CLegacyText>(), c);
        CHECK(exported.str().find("\"Extra\"  =  0012 \t;") != std::string::npos);
        auto promoting = c;
        promoting.promote_unknown_properties = true;
        auto typed = read_with(input, promoting);
        auto& field = typed.at(0).generic_properties().front();
        CHECK(field.promoted && field.promoted->get<double>() == 12.0);
        CHECK(typed.at(1).generic_properties().front().promoted->get<double>() == 2.5);
        CHECK(typed.at(2).generic_properties().empty());
        CHECK(!typed.at(0).generic_properties()[2].promoted);
        std::ostringstream typed_export;
        write_graph(typed_export, typed, format<CLegacyText>(), promoting);
        CHECK(typed_export.str() == exported.str());
        auto typed_copy = dynamic_cast<CUnknownObject&>(typed.at(0));
        auto assigned = dynamic_cast<CUnknownObject&>(typed.at(1));
        assigned = typed_copy;
        editor::Session typed_session(nullptr, nullptr, &format<CLegacyText>());
        typed_session.select(typed_copy);
        auto fields = typed_session.fields();
        CHECK(fields.size() == 2);
        CHECK(fields[0].name.programmatic == "Extra" && fields[0].type->equals(*floating));
        CHECK(fields[1].name.programmatic == "Nested" && fields[1].type->equals(*collection));
        CHECK(fields[0].inferred && fields[0].type_owner == floating);
        CHECK(typed_session.editable("Extra"));
        auto inferred = reflected_property(CObjectView(typed_copy), "Extra");
        CHECK(inferred.inferred() && !inferred.native_property());
        CHECK(inferred.inferred_definition() ==
              typed_copy.generic_data()->unknown_definitions->find("Extra"));
        CHECK(memory::any_cast<double>(inferred.boxed()) == 12.0);
        CHECK(reflected_properties(CObjectView(typed.at(2))).empty());
        THROWS(reflected_property(CObjectView(typed_copy), "Mixed"));
        THROWS(typed_session.reset("Extra"));
        THROWS(typed_session.insert_default("Nested", 0));
        auto native = reflected_property(CObjectView(typed.at(4)), "value");
        CHECK(!native.inferred() && native.native_property() &&
              memory::any_cast<int>(native.boxed()) == 1);
        CHECK(reflected_properties(CObjectView(typed.at(4))).size() == 2);
        auto readonly = reflected_property(CObjectView(std::as_const(typed_copy)), "Extra");
        CHECK(readonly.read_only());
        THROWS(readonly.assign(4.0));
        inferred.assign(14.5);
        CHECK(memory::any_cast<double>(inferred.boxed()) == 14.5);
        typed_copy = dynamic_cast<CUnknownObject&>(typed.at(0));
        CHECK(typed_session.text("Extra") == "12");
        std::istringstream prompt_input("17.5\n");
        std::ostringstream prompt_output;
        editor::CStreamBackend stream(prompt_input, prompt_output);
        CHECK(typed_session.edit_interactively("Extra", stream));
        CHECK(memory::any_cast<double>(inferred.boxed()) == 17.5);
        CHECK(typed_session.undo());
        typed_session.edit_element("Nested", 1, 7);
        CHECK(typed_copy.generic_properties()[1].promoted->get<std::vector<int>>()[1] == 7);
        CHECK(typed_session.undo());
        scripting::Session script;
        auto token = script.bind(typed_copy);
        CHECK(script.describe(token).properties.size() == 2);
        CHECK(std::get<double>(script.get(token, "Extra")) == 12.0);
        auto readonly_token = script.bind(std::as_const(typed_copy));
        THROWS(script.set(readonly_token, "Extra", 5.0));
        THROWS(script.set(token, "Extra", std::string("wrong")));
        CHECK(std::get<double>(script.get(token, "Extra")) == 12.0);
        script.set(token, "Extra", 13.0);
        CHECK(typed_copy.generic_properties()[0].promoted->get<double>() == 13.0);
        typed_session.edit_text("Extra", "12");
        CHECK(typed_session.undo());
        // Restore exact original spelling before the existing undo checks.
        typed_copy = dynamic_cast<CUnknownObject&>(typed.at(0));
        typed_session.edit("Extra", 42.25);
        CHECK(typed_copy.generic_properties()[0].promoted->get<double>() == 42.25);
        CHECK(typed.at(0).generic_properties()[0].promoted->get<double>() == 12.0);
        CHECK(assigned.generic_properties()[0].value.render() == "0012 \t");
        bool invalid_edit = false;
        try {
            typed_session.edit_promoted("Extra", std::string("wrong type"));
        } catch (const memory::bad_any_cast&) {
            invalid_edit = true;
        }
        CHECK(invalid_edit && typed_copy.generic_properties()[0].promoted->get<double>() == 42.25);
        CHECK(typed_session.undo());
        CHECK(typed_copy.generic_properties()[0].value.render() == "0012 \t");
        CHECK(typed_copy.generic_properties()[0].promoted->get<double>() == 12.0);
        CHECK(typed_session.redo());
        CHECK(typed_copy.generic_properties()[0].promoted->get<double>() == 42.25);
        typed_session.edit_generic_text("Extra", "not_a_number");
        CHECK(!typed_copy.generic_properties()[0].promoted);
        THROWS(inferred.boxed());
        THROWS(inferred.assign(9.0));
        THROWS(script.get(token, "Extra"));
        CHECK(typed_session.fields().size() == 1);
        CHECK(typed_session.undo());
        CHECK(typed_copy.generic_properties()[0].promoted->get<double>() == 42.25);
        CHECK(typed_session.redo());
        CHECK(!typed_copy.generic_properties()[0].promoted);
        CHECK(typed_session.undo());
        CHECK(memory::any_cast<double>(inferred.boxed()) == 42.25);
        typed_session.select(typed.at(0));
        typed_session.edit_promoted("Extra", 51.5);
        std::ostringstream edited_export;
        write_graph(edited_export, typed, format<CLegacyText>(), promoting);
        auto reconstructed = read_with(edited_export.str(), promoting);
        CHECK(reconstructed.at(0).generic_properties()[0].promoted->get<double>() == 51.5);
        CHECK(reconstructed.at(1).generic_properties()[0].promoted->get<double>() == 2.5);
        CHECK(typed_session.undo());
        std::ostringstream undone_export;
        write_graph(undone_export, typed, format<CLegacyText>(), promoting);
        CHECK(undone_export.str() == exported.str());
        typed.at(0).edit_generic_property("Extra", parse_generic_value("99", format<CLegacyText>()));
        CHECK(!typed.at(0).generic_properties()[0].promoted);
        auto again = read(exported.str());
        CHECK(again.at(0).generic_data()->unknown_definitions != definition);
        CHECK(again.at(0).generic_properties() == graph.at(0).generic_properties());
        CHECK(class_registry().size() == registry_size);
        auto expired = [&] {
            auto local = dynamic_cast<CUnknownObject&>(typed_copy);
            return reflected_property(CObjectView(local), "Extra");
        }();
        THROWS(expired.boxed());
        THROWS(expired.assign(3.0));
        auto survivor = graph.shared_at(0);
        auto copied = dynamic_cast<CUnknownObject&>(*survivor);
        CHECK(copied.generic_data()->unknown_definitions == definition);
        editor::Session session(nullptr, nullptr, &format<CLegacyText>());
        session.select(copied);
        session.edit_generic_text("Extra", "42");
        CHECK(copied.generic_properties()[0].value.render() == "42");
        CHECK(survivor->generic_properties()[0].value.render() == "0012 \t");
        CHECK(session.undo());
        CHECK(copied.generic_data()->unknown_definitions == definition);
        graph = {};
        CHECK(survivor->generic_data()->unknown_class->name() == "Missing A");
        CHECK(survivor->generic_data()->unknown_definitions->find("Extra")->observed_instances ==
              2);
        auto malformed = input;
        const std::string needle = "\"Extra\" = 2.5;";
        malformed.replace(malformed.find(needle), needle.size(), "\"Extra\" = 2.5;\"Extra\" = 3;");
        bool rejected = false;
        try {
            (void)read(malformed);
        } catch (const Error&) {
            rejected = true;
        }
        CHECK(rejected && class_registry().size() == registry_size);
        // Known-only graph path still builds shared definitions for unknown
        // properties, with absence counted but never invented as a value.
        const std::string known_only = R"({
            "Classes" = [2;"Sample";"Sample";];
            "Objects" = [2;{"Value" = 3;"Extra" = 8;};{"Value" = 4;};];
        })";
        auto known_graph = read(known_only);
        CHECK(known_graph.unknown_classes().empty());
        CHECK(known_graph.unknown_property_sets().size() == 1);
        auto known_definition = known_graph.unknown_property_sets()[0];
        CHECK(known_definition->instance_count == 2);
        CHECK(known_definition->find("Extra")->suggested_type == integer);
        CHECK(known_definition->find("Extra")->observed_instances == 1);
        auto no_candidates = c;
        no_candidates.unknown_property_candidates = {};
        CHECK(!read_with(input, no_candidates)
                   .unknown_classes()[0]
                   ->definitions->find("Extra")
                   ->suggested_type);
        // The callback's ordering is a policy, and semantic bounds reject a
        // candidate even when its primitive decoder accepts the spelling.
        auto ranked = c;
        auto bounded = integer_type<int>(0, 4);
        ranked.unknown_property_candidates = [&](const CUnknownPropertySet&,
                                                 const CUnknownProperty&, const Format&) {
            return memory::Vector<TypePtr>{bounded, floating, integer};
        };
        CHECK(read_with(known_only, ranked)
                  .unknown_property_sets()[0]
                  ->find("Extra")
                  ->suggested_type == floating);
        // The second sample disqualifies float for the whole population.
        const std::string precision = R"({"Classes" = [2;"Sample";"Sample";];
            "Objects" = [2;{"Value" = 1;"Extra" = 1.25;};{"Value" = 2;"Extra" = 16777217;};];})";
        auto precise = promoting;
        auto single = float_type<float>();
        auto wide_integer = integer_type<std::int64_t>();
        precise.unknown_property_candidates = [&](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{single, floating, wide_integer};
        };
        auto precise_graph = read_with(precision, precise);
        CHECK(precise_graph.unknown_property_sets()[0]->find("Extra")->suggested_type == floating);
        CHECK(precise_graph.at(0).generic_properties()[0].promoted->get<double>() == 1.25);
        CHECK(precise_graph.at(1).generic_properties()[0].promoted->get<double>() == 16777217.0);
        // A shortest floating spelling can conceal rounding. Require exact value evidence.
        auto check_direct = [&](std::string_view sample, TypePtr expected) {
            Sample target;
            std::istringstream stream("{\"Value\" = 0;\"Extra\" = " + std::string(sample) + ";}");
            read_object(stream, target, format<Text>(), precise);
            auto data = target.generic_data();
            CHECK(data && data->unknown_definitions->find("Extra")->suggested_type == expected);
            CHECK(static_cast<bool>(data->properties[0].promoted) == static_cast<bool>(expected));
            CHECK(data->properties[0].value.render() == sample);
        };
        check_direct("9007199254740993", wide_integer);
        check_direct("1000000000000000100", wide_integer);
        check_direct("0.10000000000000001", {});
        check_direct("0.1", {});
        check_direct("00125e-2", single);
        check_direct("-0.00e+12", single);
        check_direct("1.000000000000000000000000000001", {});
        // Exact subnormal binary32, expressed as a decimal scientific token.
        check_direct("1."
                     "40129846432481707092372958328991613128026194187651577175706828388979108268586"
                     "060148663818836212158203125e-45",
                     single);
        // Ordinary formatting is unchanged, even for a value that cannot be inferred exactly.
        std::ostringstream ordinary_float;
        CLegacyText::scalar_write(ordinary_float, 0.1);
        CHECK(ordinary_float.str() == "0.1");
        // Exact witnesses are bounded, independently of the source spelling.
        check_direct("1e20", floating);
        auto limited = precise;
        limited.max_string = 16;
        Sample limited_target;
        std::istringstream short_source(R"({"Value" = 0;"Extra" = 1e20;})");
        read_object(short_source, limited_target, format<Text>(), limited);
        CHECK(!limited_target.generic_data()->unknown_definitions->find("Extra")->suggested_type);
        CHECK(!limited_target.generic_properties()[0].promoted);
        CHECK(limited_target.generic_properties()[0].value.render() == "1e20");
        // Equivalent escaped string spelling does not require byte equality.
        auto quoted = precise;
        quoted.unknown_property_candidates = [&](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{string};
        };
        Sample quoted_target;
        std::istringstream quoted_source(R"({"Value" = 0;"Extra" = "\x41\x09";})");
        read_object(quoted_source, quoted_target, format<Text>(), quoted);
        CHECK(quoted_target.generic_properties()[0].promoted->get<std::string>() == "A\t");
        CHECK(quoted_target.generic_properties()[0].value.render() == R"("\x41\x09")");
        auto narrow_list = sequence_type<float>(single);
        auto wide_list = sequence_type<double>(floating);
        precise.unknown_property_candidates = [&](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{narrow_list, wide_list};
        };
        std::istringstream nested(R"("Sample" {"Value" = 0;"Extra" = [ 1.25; 16777217; ];})");
        auto precise_tree = read_tree(nested, format<Text>(), precise);
        CHECK(precise_tree->generic_data()->unknown_definitions->find("Extra")->suggested_type ==
              wide_list);
        CHECK(precise_tree->generic_properties()[0].promoted->get<std::vector<double>>()[1] ==
              16777217.0);
        precise.promote_unknown_properties = false;
        std::istringstream lossy(R"("Sample" {"Value" = 0;"Extra" = [1.25; 0.1;];})");
        auto opaque_tree = read_tree(lossy, format<Text>(), precise);
        CHECK(!opaque_tree->generic_data()->unknown_definitions->find("Extra")->suggested_type);
        CHECK(!opaque_tree->generic_properties()[0].promoted);
        auto invalid = c;
        invalid.unknown_property_candidates = [&](const CUnknownPropertySet&,
                                                  const CUnknownProperty&, const Format&) {
            return memory::Vector<TypePtr>{integer, shared_object_type<CObject>()};
        };
        rejected = false;
        try {
            (void)read_with(known_only, invalid);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        CHECK(rejected);
        invalid.unknown_property_candidates =
            [](const CUnknownPropertySet&, const CUnknownProperty&,
               const Format&) -> memory::Vector<TypePtr> { throw std::bad_alloc(); };
        rejected = false;
        try {
            (void)read_with(known_only, invalid);
        } catch (const std::bad_alloc&) {
            rejected = true;
        }
        CHECK(rejected && class_registry().size() == registry_size);
        const std::string fully_known = R"({"Classes" = [1;"Sample";];
            "Objects" = [1;{"Value" = 5;};];})";
        auto ordinary = read_with(fully_known, invalid);
        CHECK(ordinary.unknown_property_sets().empty() && ordinary.unknown_classes().empty());
        std::cout << "unknown definition populations PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
