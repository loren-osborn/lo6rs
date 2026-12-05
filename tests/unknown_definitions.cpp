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
struct CSample : CObject {
    int value = 0;
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "SampleID", "Sample")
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
        CContext c;
        c.m_unknownClasses = UnknownClassPolicy::PRESERVE;
        c.m_unknownFields = UnknownFieldPolicy::PRESERVE;
        const auto registry_size = class_registry().size();
        auto integer = integer_type<int>();
        auto floating = float_type<double>();
        auto boolean = boolean_type();
        auto string = string_type();
        auto collection = sequence_type<int>(integer);
        c.m_unknownPropertyCandidates = [&](const CUnknownPropertySet& population,
                                            const CUnknownProperty&, const CFormat& format) {
            CHECK(population.m_instanceCount > 0 && format.m_id == "legacy-text");
            return memory::Vector<TypePtr>{integer, floating, boolean, string, collection};
        };
        auto read_with = [](const std::string& text, const CContext& options) {
            std::istringstream stream(text);
            return read_graph(stream, format<CLegacyText>(), options);
        };
        auto read = [&](const std::string& text) { return read_with(text, c); };
        auto graph = read(input);
        CHECK(graph.unknownClasses().size() == 2);
        CHECK(graph.unknownPropertySets().size() == 3);
        auto first = graph.at(0).genericData();
        auto second = graph.at(1).genericData();
        auto empty = graph.at(2).genericData();
        auto different = graph.at(3).genericData();
        auto known = graph.at(4).genericData();
        CHECK(first && second && empty && different && known);
        CHECK(first->m_pUnknownClass && first->m_pUnknownDefinitions);
        CHECK(first->m_pUnknownClass == second->m_pUnknownClass &&
              first->m_pUnknownClass == empty->m_pUnknownClass);
        CHECK(first->m_pUnknownClass != different->m_pUnknownClass);
        CHECK(first->m_pUnknownClass->name() == "Missing A");
        CHECK(&first->m_pUnknownClass->nativeBase() == &CObject::staticClassInfo());
        auto definition = first->m_pUnknownDefinitions;
        CHECK(definition == second->m_pUnknownDefinitions &&
              definition == empty->m_pUnknownDefinitions);
        CHECK(definition == first->m_pUnknownClass->m_pDefinitions);
        CHECK(definition->m_instanceCount == 3 && definition->m_format == "legacy-text");
        CHECK(definition->m_properties.size() == 4);
        CHECK(definition->find("Extra")->m_pSuggestedType == floating);
        CHECK(definition->find("Nested")->m_pSuggestedType == collection);
        CHECK(!definition->find("Mixed")->m_pSuggestedType);
        CHECK(!definition->find("Prefix")->m_pSuggestedType);
        CHECK(different->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType == string);
        CHECK(known->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType == boolean);
        CHECK(definition->find("Extra")->m_observedInstances == 2);
        CHECK(definition->find("Nested")->m_observedInstances == 1);
        CHECK(!definition->find("Absent"));
        CHECK(definition->find("Extra") != different->m_pUnknownDefinitions->find("Extra"));
        CHECK(!known->m_pUnknownClass && known->m_pUnknownDefinitions);
        CHECK(known->m_pUnknownDefinitions == graph.at(5).genericData()->m_pUnknownDefinitions);
        CHECK(known->m_pUnknownDefinitions->m_pNativeClass == &CSample::staticClassInfo());
        // A serialized unknown human name can equal a known programmatic name.
        // The two logical key domains remain independently identifiable.
        CHECK(different->m_pUnknownDefinitions->m_className == known->m_pUnknownDefinitions->m_className);
        CHECK(different->m_pUnknownDefinitions->m_bUnresolvedClass);
        CHECK(!known->m_pUnknownDefinitions->m_bUnresolvedClass);
        CHECK(known->m_pUnknownDefinitions->m_instanceCount == 3);
        CHECK(known->m_pUnknownDefinitions->find("Extra")->m_observedInstances == 2);
        CHECK(!graph.at(6).genericData());
        CHECK(first->m_properties[0].m_value.render() == "0012 \t");
        CHECK(second->m_properties[0].m_value.render() == "2.5");
        CHECK(empty->m_properties.empty());
        std::ostringstream exported;
        write_graph(exported, graph, format<CLegacyText>(), c);
        CHECK(exported.str().find("\"Extra\"  =  0012 \t;") != std::string::npos);
        auto promoting = c;
        promoting.m_bPromoteUnknownProperties = true;
        auto typed = read_with(input, promoting);
        auto& field = typed.at(0).genericProperties().front();
        CHECK(field.m_pPromoted && field.m_pPromoted->get<double>() == 12.0);
        CHECK(typed.at(1).genericProperties().front().m_pPromoted->get<double>() == 2.5);
        CHECK(typed.at(2).genericProperties().empty());
        CHECK(!typed.at(0).genericProperties()[2].m_pPromoted);
        std::ostringstream typed_export;
        write_graph(typed_export, typed, format<CLegacyText>(), promoting);
        CHECK(typed_export.str() == exported.str());
        auto typed_copy = dynamic_cast<CUnknownObject&>(typed.at(0));
        auto assigned = dynamic_cast<CUnknownObject&>(typed.at(1));
        assigned = typed_copy;
        editor::CSession typed_session(nullptr, nullptr, &format<CLegacyText>());
        typed_session.select(typed_copy);
        auto fields = typed_session.fields();
        CHECK(fields.size() == 2);
        CHECK(fields[0].m_name.m_programmatic == "Extra" && fields[0].m_pType->equals(*floating));
        CHECK(fields[1].m_name.m_programmatic == "Nested" && fields[1].m_pType->equals(*collection));
        CHECK(fields[0].m_bInferred && fields[0].m_pTypeOwner == floating);
        CHECK(typed_session.editable("Extra"));
        auto inferred = reflected_property(CObjectView(typed_copy), "Extra");
        CHECK(inferred.inferred() && !inferred.nativeProperty());
        CHECK(inferred.inferredDefinition() ==
              typed_copy.genericData()->m_pUnknownDefinitions->find("Extra"));
        CHECK(memory::any_cast<double>(inferred.boxed()) == 12.0);
        CHECK(reflected_properties(CObjectView(typed.at(2))).empty());
        THROWS(reflected_property(CObjectView(typed_copy), "Mixed"));
        THROWS(typed_session.reset("Extra"));
        THROWS(typed_session.insertDefault("Nested", 0));
        auto native = reflected_property(CObjectView(typed.at(4)), "value");
        CHECK(!native.inferred() && native.nativeProperty() &&
              memory::any_cast<int>(native.boxed()) == 1);
        CHECK(reflected_properties(CObjectView(typed.at(4))).size() == 2);
        auto readonly = reflected_property(CObjectView(std::as_const(typed_copy)), "Extra");
        CHECK(readonly.readOnly());
        THROWS(readonly.assign(4.0));
        inferred.assign(14.5);
        CHECK(memory::any_cast<double>(inferred.boxed()) == 14.5);
        typed_copy = dynamic_cast<CUnknownObject&>(typed.at(0));
        CHECK(typed_session.text("Extra") == "12");
        std::istringstream prompt_input("17.5\n");
        std::ostringstream prompt_output;
        editor::CStreamBackend stream(prompt_input, prompt_output);
        CHECK(typed_session.editInteractively("Extra", stream));
        CHECK(memory::any_cast<double>(inferred.boxed()) == 17.5);
        CHECK(typed_session.undo());
        typed_session.editElement("Nested", 1, 7);
        CHECK(typed_copy.genericProperties()[1].m_pPromoted->get<std::vector<int>>()[1] == 7);
        CHECK(typed_session.undo());
        scripting::CSession script;
        auto token = script.bind(typed_copy);
        CHECK(script.describe(token).m_properties.size() == 2);
        CHECK(std::get<double>(script.get(token, "Extra")) == 12.0);
        auto readonly_token = script.bind(std::as_const(typed_copy));
        THROWS(script.set(readonly_token, "Extra", 5.0));
        THROWS(script.set(token, "Extra", std::string("wrong")));
        CHECK(std::get<double>(script.get(token, "Extra")) == 12.0);
        script.set(token, "Extra", 13.0);
        CHECK(typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 13.0);
        typed_session.editText("Extra", "12");
        CHECK(typed_session.undo());
        // Restore exact original spelling before the existing undo checks.
        typed_copy = dynamic_cast<CUnknownObject&>(typed.at(0));
        typed_session.edit("Extra", 42.25);
        CHECK(typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 42.25);
        CHECK(typed.at(0).genericProperties()[0].m_pPromoted->get<double>() == 12.0);
        CHECK(assigned.genericProperties()[0].m_value.render() == "0012 \t");
        bool invalid_edit = false;
        try {
            typed_session.editPromoted("Extra", std::string("wrong type"));
        } catch (const memory::bad_any_cast&) {
            invalid_edit = true;
        }
        CHECK(invalid_edit && typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 42.25);
        CHECK(typed_session.undo());
        CHECK(typed_copy.genericProperties()[0].m_value.render() == "0012 \t");
        CHECK(typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 12.0);
        CHECK(typed_session.redo());
        CHECK(typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 42.25);
        typed_session.editGenericText("Extra", "not_a_number");
        CHECK(!typed_copy.genericProperties()[0].m_pPromoted);
        THROWS(inferred.boxed());
        THROWS(inferred.assign(9.0));
        THROWS(script.get(token, "Extra"));
        CHECK(typed_session.fields().size() == 1);
        CHECK(typed_session.undo());
        CHECK(typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 42.25);
        CHECK(typed_session.redo());
        CHECK(!typed_copy.genericProperties()[0].m_pPromoted);
        CHECK(typed_session.undo());
        CHECK(memory::any_cast<double>(inferred.boxed()) == 42.25);
        typed_session.select(typed.at(0));
        typed_session.editPromoted("Extra", 51.5);
        std::ostringstream edited_export;
        write_graph(edited_export, typed, format<CLegacyText>(), promoting);
        auto reconstructed = read_with(edited_export.str(), promoting);
        CHECK(reconstructed.at(0).genericProperties()[0].m_pPromoted->get<double>() == 51.5);
        CHECK(reconstructed.at(1).genericProperties()[0].m_pPromoted->get<double>() == 2.5);
        CHECK(typed_session.undo());
        std::ostringstream undone_export;
        write_graph(undone_export, typed, format<CLegacyText>(), promoting);
        CHECK(undone_export.str() == exported.str());
        typed.at(0).editGenericProperty("Extra", parse_generic_value("99", format<CLegacyText>()));
        CHECK(!typed.at(0).genericProperties()[0].m_pPromoted);
        auto again = read(exported.str());
        CHECK(again.at(0).genericData()->m_pUnknownDefinitions != definition);
        CHECK(again.at(0).genericProperties() == graph.at(0).genericProperties());
        CHECK(class_registry().size() == registry_size);
        auto expired = [&] {
            auto local = dynamic_cast<CUnknownObject&>(typed_copy);
            return reflected_property(CObjectView(local), "Extra");
        }();
        THROWS(expired.boxed());
        THROWS(expired.assign(3.0));
        auto survivor = graph.sharedAt(0);
        auto copied = dynamic_cast<CUnknownObject&>(*survivor);
        CHECK(copied.genericData()->m_pUnknownDefinitions == definition);
        editor::CSession session(nullptr, nullptr, &format<CLegacyText>());
        session.select(copied);
        session.editGenericText("Extra", "42");
        CHECK(copied.genericProperties()[0].m_value.render() == "42");
        CHECK(survivor->genericProperties()[0].m_value.render() == "0012 \t");
        CHECK(session.undo());
        CHECK(copied.genericData()->m_pUnknownDefinitions == definition);
        graph = {};
        CHECK(survivor->genericData()->m_pUnknownClass->name() == "Missing A");
        CHECK(survivor->genericData()->m_pUnknownDefinitions->find("Extra")->m_observedInstances ==
              2);
        auto malformed = input;
        const std::string needle = "\"Extra\" = 2.5;";
        malformed.replace(malformed.find(needle), needle.size(), "\"Extra\" = 2.5;\"Extra\" = 3;");
        bool rejected = false;
        try {
            (void)read(malformed);
        } catch (const CError&) {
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
        CHECK(known_graph.unknownClasses().empty());
        CHECK(known_graph.unknownPropertySets().size() == 1);
        auto known_definition = known_graph.unknownPropertySets()[0];
        CHECK(known_definition->m_instanceCount == 2);
        CHECK(known_definition->find("Extra")->m_pSuggestedType == integer);
        CHECK(known_definition->find("Extra")->m_observedInstances == 1);
        auto no_candidates = c;
        no_candidates.m_unknownPropertyCandidates = {};
        CHECK(!read_with(input, no_candidates)
                   .unknownClasses()[0]
                   ->m_pDefinitions->find("Extra")
                   ->m_pSuggestedType);
        // The callback's ordering is a policy, and semantic bounds reject a
        // candidate even when its primitive decoder accepts the spelling.
        auto ranked = c;
        auto bounded = integer_type<int>(0, 4);
        ranked.m_unknownPropertyCandidates = [&](const CUnknownPropertySet&,
                                                 const CUnknownProperty&, const CFormat&) {
            return memory::Vector<TypePtr>{bounded, floating, integer};
        };
        CHECK(read_with(known_only, ranked)
                  .unknownPropertySets()[0]
                  ->find("Extra")
                  ->m_pSuggestedType == floating);
        // The second sample disqualifies float for the whole population.
        const std::string precision = R"({"Classes" = [2;"Sample";"Sample";];
            "Objects" = [2;{"Value" = 1;"Extra" = 1.25;};{"Value" = 2;"Extra" = 16777217;};];})";
        auto precise = promoting;
        auto single = float_type<float>();
        auto wide_integer = integer_type<std::int64_t>();
        precise.m_unknownPropertyCandidates = [&](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{single, floating, wide_integer};
        };
        auto precise_graph = read_with(precision, precise);
        CHECK(precise_graph.unknownPropertySets()[0]->find("Extra")->m_pSuggestedType == floating);
        CHECK(precise_graph.at(0).genericProperties()[0].m_pPromoted->get<double>() == 1.25);
        CHECK(precise_graph.at(1).genericProperties()[0].m_pPromoted->get<double>() == 16777217.0);
        // A shortest floating spelling can conceal rounding. Require exact value evidence.
        auto check_direct = [&](std::string_view sample, TypePtr expected) {
            CSample target;
            std::istringstream stream("{\"Value\" = 0;\"Extra\" = " + std::string(sample) + ";}");
            read_object(stream, target, format<CText>(), precise);
            auto data = target.genericData();
            CHECK(data && data->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType == expected);
            CHECK(static_cast<bool>(data->m_properties[0].m_pPromoted) == static_cast<bool>(expected));
            CHECK(data->m_properties[0].m_value.render() == sample);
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
        CLegacyText::scalarWrite(ordinary_float, 0.1);
        CHECK(ordinary_float.str() == "0.1");
        // Exact witnesses are bounded, independently of the source spelling.
        check_direct("1e20", floating);
        auto limited = precise;
        limited.m_maxString = 16;
        CSample limited_target;
        std::istringstream short_source(R"({"Value" = 0;"Extra" = 1e20;})");
        read_object(short_source, limited_target, format<CText>(), limited);
        CHECK(!limited_target.genericData()->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType);
        CHECK(!limited_target.genericProperties()[0].m_pPromoted);
        CHECK(limited_target.genericProperties()[0].m_value.render() == "1e20");
        // Equivalent escaped string spelling does not require byte equality.
        auto quoted = precise;
        quoted.m_unknownPropertyCandidates = [&](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{string};
        };
        CSample quoted_target;
        std::istringstream quoted_source(R"({"Value" = 0;"Extra" = "\x41\x09";})");
        read_object(quoted_source, quoted_target, format<CText>(), quoted);
        CHECK(quoted_target.genericProperties()[0].m_pPromoted->get<std::string>() == "A\t");
        CHECK(quoted_target.genericProperties()[0].m_value.render() == R"("\x41\x09")");
        auto narrow_list = sequence_type<float>(single);
        auto wide_list = sequence_type<double>(floating);
        precise.m_unknownPropertyCandidates = [&](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{narrow_list, wide_list};
        };
        std::istringstream nested(R"("Sample" {"Value" = 0;"Extra" = [ 1.25; 16777217; ];})");
        auto precise_tree = read_tree(nested, format<CText>(), precise);
        CHECK(precise_tree->genericData()->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType ==
              wide_list);
        CHECK(precise_tree->genericProperties()[0].m_pPromoted->get<std::vector<double>>()[1] ==
              16777217.0);
        precise.m_bPromoteUnknownProperties = false;
        std::istringstream lossy(R"("Sample" {"Value" = 0;"Extra" = [1.25; 0.1;];})");
        auto opaque_tree = read_tree(lossy, format<CText>(), precise);
        CHECK(!opaque_tree->genericData()->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType);
        CHECK(!opaque_tree->genericProperties()[0].m_pPromoted);
        auto invalid = c;
        invalid.m_unknownPropertyCandidates = [&](const CUnknownPropertySet&,
                                                  const CUnknownProperty&, const CFormat&) {
            return memory::Vector<TypePtr>{integer, shared_object_type<CObject>()};
        };
        rejected = false;
        try {
            (void)read_with(known_only, invalid);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        CHECK(rejected);
        invalid.m_unknownPropertyCandidates =
            [](const CUnknownPropertySet&, const CUnknownProperty&,
               const CFormat&) -> memory::Vector<TypePtr> { throw std::bad_alloc(); };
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
        CHECK(ordinary.unknownPropertySets().empty() && ordinary.unknownClasses().empty());
        std::cout << "unknown definition populations PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
