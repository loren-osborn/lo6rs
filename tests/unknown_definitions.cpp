#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CSample : CObject {
    int m_value = 0;
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "SampleID", "Sample")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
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
        c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        c.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
        const auto registry_size = class_registry().size();
        auto integer_ptr = integer_type<int>();
        auto floating_ptr = float_type<double>();
        auto boolean_ptr = boolean_type();
        auto string_ptr = string_type();
        auto collection_ptr = sequence_type<int>(integer_ptr);
        c.policy().m_unknownPropertyCandidates = [&](const CUnknownPropertySet& population,
                                                     const CUnknownProperty&,
                                                     const CFormat& format) {
            LO6RS_TEST_CHECK(population.m_instanceCount > 0 && format.m_id == "legacy-text");
            return memory::Vector<TypePtr>{integer_ptr, floating_ptr, boolean_ptr, string_ptr,
                                           collection_ptr};
        };
        auto read_with = [](const std::string& text, const CContext& options) {
            std::istringstream stream(text);
            return read_graph(stream, format<CLegacyText>(), options);
        };
        auto read = [&](const std::string& text) { return read_with(text, c); };
        auto graph = read(input);
        LO6RS_TEST_CHECK(graph.unknownClasses().size() == 2);
        LO6RS_TEST_CHECK(graph.unknownPropertySets().size() == 3);
        auto first_ptr = graph.at(0).genericData();
        auto second_ptr = graph.at(1).genericData();
        auto empty_ptr = graph.at(2).genericData();
        auto different_ptr = graph.at(3).genericData();
        auto known_ptr = graph.at(4).genericData();
        LO6RS_TEST_CHECK(first_ptr && second_ptr && empty_ptr && different_ptr && known_ptr);
        LO6RS_TEST_CHECK(first_ptr->m_pUnknownClass && first_ptr->m_pUnknownDefinitions);
        LO6RS_TEST_CHECK(first_ptr->m_pUnknownClass == second_ptr->m_pUnknownClass &&
                         first_ptr->m_pUnknownClass == empty_ptr->m_pUnknownClass);
        LO6RS_TEST_CHECK(first_ptr->m_pUnknownClass != different_ptr->m_pUnknownClass);
        LO6RS_TEST_CHECK(first_ptr->m_pUnknownClass->name() == "Missing A");
        LO6RS_TEST_CHECK(&first_ptr->m_pUnknownClass->nativeBase() ==
                         &CObject::GetStaticClassInfo());
        auto definition_ptr = first_ptr->m_pUnknownDefinitions;
        LO6RS_TEST_CHECK(definition_ptr == second_ptr->m_pUnknownDefinitions &&
                         definition_ptr == empty_ptr->m_pUnknownDefinitions);
        LO6RS_TEST_CHECK(definition_ptr == first_ptr->m_pUnknownClass->m_pDefinitions);
        LO6RS_TEST_CHECK(definition_ptr->m_instanceCount == 3 &&
                         definition_ptr->m_format == "legacy-text");
        LO6RS_TEST_CHECK(definition_ptr->m_properties.size() == 4);
        LO6RS_TEST_CHECK(definition_ptr->find("Extra")->m_pSuggestedType == floating_ptr);
        LO6RS_TEST_CHECK(definition_ptr->find("Nested")->m_pSuggestedType == collection_ptr);
        LO6RS_TEST_CHECK(!definition_ptr->find("Mixed")->m_pSuggestedType);
        LO6RS_TEST_CHECK(!definition_ptr->find("Prefix")->m_pSuggestedType);
        LO6RS_TEST_CHECK(different_ptr->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType ==
                         string_ptr);
        LO6RS_TEST_CHECK(known_ptr->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType ==
                         boolean_ptr);
        LO6RS_TEST_CHECK(definition_ptr->find("Extra")->m_observedInstances == 2);
        LO6RS_TEST_CHECK(definition_ptr->find("Nested")->m_observedInstances == 1);
        LO6RS_TEST_CHECK(!definition_ptr->find("Absent"));
        LO6RS_TEST_CHECK(definition_ptr->find("Extra") !=
                         different_ptr->m_pUnknownDefinitions->find("Extra"));
        LO6RS_TEST_CHECK(!known_ptr->m_pUnknownClass && known_ptr->m_pUnknownDefinitions);
        LO6RS_TEST_CHECK(known_ptr->m_pUnknownDefinitions ==
                         graph.at(5).genericData()->m_pUnknownDefinitions);
        LO6RS_TEST_CHECK(known_ptr->m_pUnknownDefinitions->m_nativeClass.get() ==
                         &CSample::GetStaticClassInfo());
        LO6RS_TEST_CHECK(known_ptr->m_pUnknownDefinitions->m_nativeClass.accessor() ==
                         &CSample::GetStaticClassInfo);
        LO6RS_TEST_CHECK(definition_ptr->m_nativeClass.accessor() == &CObject::GetStaticClassInfo);
        // A serialized unknown human name can equal a known programmatic name.
        // The two logical key domains remain independently identifiable.
        LO6RS_TEST_CHECK(different_ptr->m_pUnknownDefinitions->m_className ==
                         known_ptr->m_pUnknownDefinitions->m_className);
        LO6RS_TEST_CHECK(different_ptr->m_pUnknownDefinitions->m_bUnresolvedClass);
        LO6RS_TEST_CHECK(!known_ptr->m_pUnknownDefinitions->m_bUnresolvedClass);
        LO6RS_TEST_CHECK(known_ptr->m_pUnknownDefinitions->m_instanceCount == 3);
        LO6RS_TEST_CHECK(known_ptr->m_pUnknownDefinitions->find("Extra")->m_observedInstances == 2);
        LO6RS_TEST_CHECK(!graph.at(6).genericData());
        LO6RS_TEST_CHECK(first_ptr->m_properties[0].m_value.render() == "0012 \t");
        LO6RS_TEST_CHECK(second_ptr->m_properties[0].m_value.render() == "2.5");
        LO6RS_TEST_CHECK(empty_ptr->m_properties.empty());
        std::ostringstream exported;
        write_graph(exported, graph, format<CLegacyText>(), c);
        LO6RS_TEST_CHECK(exported.str().find("\"Extra\"  =  0012 \t;") != std::string::npos);
        auto promoting = c;
        promoting.policy().m_bPromoteUnknownProperties = true;
        auto typed = read_with(input, promoting);
        auto& field = typed.at(0).genericProperties().front();
        LO6RS_TEST_CHECK(field.m_pPromoted && field.m_pPromoted->get<double>() == 12.0);
        LO6RS_TEST_CHECK(typed.at(1).genericProperties().front().m_pPromoted->get<double>() == 2.5);
        LO6RS_TEST_CHECK(typed.at(2).genericProperties().empty());
        LO6RS_TEST_CHECK(!typed.at(0).genericProperties()[2].m_pPromoted);
        std::ostringstream typed_export;
        write_graph(typed_export, typed, format<CLegacyText>(), promoting);
        LO6RS_TEST_CHECK(typed_export.str() == exported.str());
        auto typed_copy = dynamic_cast<CUnknownObject&>(typed.at(0));
        auto assigned = dynamic_cast<CUnknownObject&>(typed.at(1));
        assigned = typed_copy;
        editor::CSession typed_session(nullptr, nullptr, &format<CLegacyText>());
        typed_session.select(typed_copy);
        auto fields = typed_session.fields();
        LO6RS_TEST_CHECK(fields.size() == 2);
        LO6RS_TEST_CHECK(fields[0].m_name.m_programmatic == "Extra" &&
                         fields[0].m_pType->equals(*floating_ptr));
        LO6RS_TEST_CHECK(fields[1].m_name.m_programmatic == "Nested" &&
                         fields[1].m_pType->equals(*collection_ptr));
        LO6RS_TEST_CHECK(fields[0].m_bInferred && fields[0].m_pTypeOwner == floating_ptr);
        LO6RS_TEST_CHECK(typed_session.editable("Extra"));
        auto inferred = reflected_property(CObjectView(typed_copy), "Extra");
        LO6RS_TEST_CHECK(inferred.inferred() && !inferred.nativeProperty());
        LO6RS_TEST_CHECK(inferred.inferredDefinition() ==
                         typed_copy.genericData()->m_pUnknownDefinitions->find("Extra"));
        LO6RS_TEST_CHECK(memory::any_cast<double>(inferred.boxed()) == 12.0);
        LO6RS_TEST_CHECK(reflected_properties(CObjectView(typed.at(2))).empty());
        LO6RS_TEST_THROWS(reflected_property(CObjectView(typed_copy), "Mixed"));
        LO6RS_TEST_THROWS(typed_session.reset("Extra"));
        LO6RS_TEST_THROWS(typed_session.insertDefault("Nested", 0));
        auto native = reflected_property(CObjectView(typed.at(4)), "value");
        LO6RS_TEST_CHECK(!native.inferred() && native.nativeProperty() &&
                         memory::any_cast<int>(native.boxed()) == 1);
        LO6RS_TEST_CHECK(reflected_properties(CObjectView(typed.at(4))).size() == 2);
        auto readonly = reflected_property(CObjectView(std::as_const(typed_copy)), "Extra");
        LO6RS_TEST_CHECK(readonly.readOnly());
        LO6RS_TEST_THROWS(readonly.assign(4.0));
        inferred.assign(14.5);
        LO6RS_TEST_CHECK(memory::any_cast<double>(inferred.boxed()) == 14.5);
        typed_copy = dynamic_cast<CUnknownObject&>(typed.at(0));
        LO6RS_TEST_CHECK(typed_session.text("Extra") == "12");
        std::istringstream prompt_input("17.5\n");
        std::ostringstream prompt_output;
        editor::CStreamBackend stream(prompt_input, prompt_output);
        LO6RS_TEST_CHECK(typed_session.editInteractively("Extra", stream));
        LO6RS_TEST_CHECK(memory::any_cast<double>(inferred.boxed()) == 17.5);
        LO6RS_TEST_CHECK(typed_session.undo());
        typed_session.editElement("Nested", 1, 7);
        LO6RS_TEST_CHECK(
            typed_copy.genericProperties()[1].m_pPromoted->get<std::vector<int>>()[1] == 7);
        LO6RS_TEST_CHECK(typed_session.undo());
        scripting::CSession script;
        auto token = script.bind(typed_copy);
        LO6RS_TEST_CHECK(script.describe(token).m_properties.size() == 2);
        LO6RS_TEST_CHECK(std::get<double>(script.get(token, "Extra")) == 12.0);
        auto readonly_token = script.bind(std::as_const(typed_copy));
        LO6RS_TEST_THROWS(script.set(readonly_token, "Extra", 5.0));
        LO6RS_TEST_THROWS(script.set(token, "Extra", std::string("wrong")));
        LO6RS_TEST_CHECK(std::get<double>(script.get(token, "Extra")) == 12.0);
        script.set(token, "Extra", 13.0);
        LO6RS_TEST_CHECK(typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 13.0);
        typed_session.editText("Extra", "12");
        LO6RS_TEST_CHECK(typed_session.undo());
        // Restore exact original spelling before the existing undo checks.
        typed_copy = dynamic_cast<CUnknownObject&>(typed.at(0));
        typed_session.edit("Extra", 42.25);
        LO6RS_TEST_CHECK(typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 42.25);
        LO6RS_TEST_CHECK(typed.at(0).genericProperties()[0].m_pPromoted->get<double>() == 12.0);
        LO6RS_TEST_CHECK(assigned.genericProperties()[0].m_value.render() == "0012 \t");
        bool invalid_edit_bool = false;
        try {
            typed_session.editPromoted("Extra", std::string("wrong type"));
        } catch (const memory::bad_any_cast&) {
            invalid_edit_bool = true;
        }
        LO6RS_TEST_CHECK(invalid_edit_bool &&
                         typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 42.25);
        LO6RS_TEST_CHECK(typed_session.undo());
        LO6RS_TEST_CHECK(typed_copy.genericProperties()[0].m_value.render() == "0012 \t");
        LO6RS_TEST_CHECK(typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 12.0);
        LO6RS_TEST_CHECK(typed_session.redo());
        LO6RS_TEST_CHECK(typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 42.25);
        typed_session.editGenericText("Extra", "not_a_number");
        LO6RS_TEST_CHECK(!typed_copy.genericProperties()[0].m_pPromoted);
        LO6RS_TEST_THROWS(inferred.boxed());
        LO6RS_TEST_THROWS(inferred.assign(9.0));
        LO6RS_TEST_THROWS(script.get(token, "Extra"));
        LO6RS_TEST_CHECK(typed_session.fields().size() == 1);
        LO6RS_TEST_CHECK(typed_session.undo());
        LO6RS_TEST_CHECK(typed_copy.genericProperties()[0].m_pPromoted->get<double>() == 42.25);
        LO6RS_TEST_CHECK(typed_session.redo());
        LO6RS_TEST_CHECK(!typed_copy.genericProperties()[0].m_pPromoted);
        LO6RS_TEST_CHECK(typed_session.undo());
        LO6RS_TEST_CHECK(memory::any_cast<double>(inferred.boxed()) == 42.25);
        typed_session.select(typed.at(0));
        typed_session.editPromoted("Extra", 51.5);
        std::ostringstream edited_export;
        write_graph(edited_export, typed, format<CLegacyText>(), promoting);
        auto reconstructed = read_with(edited_export.str(), promoting);
        LO6RS_TEST_CHECK(reconstructed.at(0).genericProperties()[0].m_pPromoted->get<double>() ==
                         51.5);
        LO6RS_TEST_CHECK(reconstructed.at(1).genericProperties()[0].m_pPromoted->get<double>() ==
                         2.5);
        LO6RS_TEST_CHECK(typed_session.undo());
        std::ostringstream undone_export;
        write_graph(undone_export, typed, format<CLegacyText>(), promoting);
        LO6RS_TEST_CHECK(undone_export.str() == exported.str());
        auto& edited_object = typed.at(0);
        const auto snapshot = edited_object.genericProperties()[0];
        auto missing = edited_object.tryEditGenericProperty(
            "Missing", parse_generic_value("99", format<CLegacyText>()));
        LO6RS_TEST_CHECK(missing.encounteredError() &&
                         missing.getError()->code() == ErrorCode::UNKNOWN_PROPERTY &&
                         missing.context()->m_fieldName == "Missing" &&
                         edited_object.genericProperties()[0].m_pPromoted == snapshot.m_pPromoted);
        auto missing_snapshot = snapshot;
        missing_snapshot.m_key = "Missing";
        auto missing_replace = edited_object.tryReplaceGenericProperty(std::move(missing_snapshot));
        LO6RS_TEST_CHECK(missing_replace.encounteredError() &&
                         missing_replace.getError()->code() == ErrorCode::UNKNOWN_PROPERTY &&
                         edited_object.genericProperties()[0].m_pPromoted == snapshot.m_pPromoted);
        auto edited = edited_object.tryEditGenericProperty(
            "Extra", parse_generic_value("99", format<CLegacyText>()));
        LO6RS_TEST_CHECK(!edited.encounteredError() &&
                         !edited_object.genericProperties()[0].m_pPromoted &&
                         edited_object.genericProperties()[0].m_value.render() == "99");
        auto restored = edited_object.tryReplaceGenericProperty(snapshot);
        LO6RS_TEST_CHECK(!restored.encounteredError() &&
                         edited_object.genericProperties()[0].m_pPromoted == snapshot.m_pPromoted);
        lo6rs::detail::legacy_edit_generic_property(
            edited_object, "Extra", parse_generic_value("99", format<CLegacyText>()));
        LO6RS_TEST_CHECK(!edited_object.genericProperties()[0].m_pPromoted);
        // Exercise a native override without corrupting the original read's evidence.
        CSample sample;
        auto data_ptr = std::make_unique<CGenericData>();
        data_ptr->m_properties.emplace_back("Value",
                                            parse_generic_value("42", format<CLegacyText>()));
        data_ptr->m_properties[0].m_pOverrideNative =
            CSample::GetStaticClassInfo().properties().front();
        sample.replaceGenericData(std::move(data_ptr));
        auto denied = sample.tryEditGenericProperty(
            "Value", parse_generic_value("43", format<CLegacyText>()));
        LO6RS_TEST_CHECK(denied.encounteredError() &&
                         denied.getError()->code() ==
                             ErrorCode::NATIVE_OVERRIDE_REQUIRES_TYPED_EDIT &&
                         sample.genericProperties()[0].m_value.render() == "42");
        bool typed_rejection_bool = false;
        try {
            lo6rs::detail::legacy_edit_generic_property(
                sample, "Value", parse_generic_value("43", format<CLegacyText>()));
        } catch (const std::invalid_argument&) {
            typed_rejection_bool = true;
        }
        LO6RS_TEST_CHECK(typed_rejection_bool);
        CSample empty;
        auto absent = empty.tryEditGenericProperty("Value", {});
        LO6RS_TEST_CHECK(absent.encounteredError() &&
                         absent.getError()->code() == ErrorCode::UNKNOWN_PROPERTY &&
                         !empty.genericData());
        bool absent_rejection_bool = false;
        try {
            lo6rs::detail::legacy_replace_generic_property(empty, snapshot);
        } catch (const std::out_of_range&) {
            absent_rejection_bool = true;
        }
        LO6RS_TEST_CHECK(absent_rejection_bool);
        auto again = read(exported.str());
        LO6RS_TEST_CHECK(again.at(0).genericData()->m_pUnknownDefinitions != definition_ptr);
        LO6RS_TEST_CHECK(again.at(0).genericProperties() == graph.at(0).genericProperties());
        LO6RS_TEST_CHECK(class_registry().size() == registry_size);
        auto expired = [&] {
            auto local = dynamic_cast<CUnknownObject&>(typed_copy);
            return reflected_property(CObjectView(local), "Extra");
        }();
        LO6RS_TEST_THROWS(expired.boxed());
        LO6RS_TEST_THROWS(expired.assign(3.0));
        auto survivor_ptr = graph.sharedAt(0);
        auto copied = dynamic_cast<CUnknownObject&>(*survivor_ptr);
        LO6RS_TEST_CHECK(copied.genericData()->m_pUnknownDefinitions == definition_ptr);
        editor::CSession session(nullptr, nullptr, &format<CLegacyText>());
        session.select(copied);
        session.editGenericText("Extra", "42");
        LO6RS_TEST_CHECK(copied.genericProperties()[0].m_value.render() == "42");
        LO6RS_TEST_CHECK(survivor_ptr->genericProperties()[0].m_value.render() == "0012 \t");
        LO6RS_TEST_CHECK(session.undo());
        LO6RS_TEST_CHECK(copied.genericData()->m_pUnknownDefinitions == definition_ptr);
        graph = {};
        LO6RS_TEST_CHECK(survivor_ptr->genericData()->m_pUnknownClass->name() == "Missing A");
        LO6RS_TEST_CHECK(survivor_ptr->genericData()
                             ->m_pUnknownDefinitions->find("Extra")
                             ->m_observedInstances == 2);
        auto malformed = input;
        const std::string needle = "\"Extra\" = 2.5;";
        malformed.replace(malformed.find(needle), needle.size(), "\"Extra\" = 2.5;\"Extra\" = 3;");
        bool rejected_bool = false;
        try {
            (void)read(malformed);
        } catch (const CLegacyException&) {
            rejected_bool = true;
        }
        LO6RS_TEST_CHECK(rejected_bool && class_registry().size() == registry_size);
        // Known-only graph path still builds shared definitions for unknown
        // properties, with absence counted but never invented as a value.
        const std::string known_only = R"({
            "Classes" = [2;"Sample";"Sample";];
            "Objects" = [2;{"Value" = 3;"Extra" = 8;};{"Value" = 4;};];
        })";
        auto known_graph = read(known_only);
        LO6RS_TEST_CHECK(known_graph.unknownClasses().empty());
        LO6RS_TEST_CHECK(known_graph.unknownPropertySets().size() == 1);
        auto known_definition_ptr = known_graph.unknownPropertySets()[0];
        LO6RS_TEST_CHECK(known_definition_ptr->m_instanceCount == 2);
        LO6RS_TEST_CHECK(known_definition_ptr->find("Extra")->m_pSuggestedType == integer_ptr);
        LO6RS_TEST_CHECK(known_definition_ptr->find("Extra")->m_observedInstances == 1);
        auto no_candidates = c;
        no_candidates.policy().m_unknownPropertyCandidates = {};
        LO6RS_TEST_CHECK(!read_with(input, no_candidates)
                              .unknownClasses()[0]
                              ->m_pDefinitions->find("Extra")
                              ->m_pSuggestedType);
        // The callback's ordering is a policy, and semantic bounds reject a
        // candidate even when its primitive decoder accepts the spelling.
        auto ranked = c;
        auto bounded_ptr = integer_type<int>(0, 4);
        ranked.policy().m_unknownPropertyCandidates = [&](const CUnknownPropertySet&,
                                                          const CUnknownProperty&, const CFormat&) {
            return memory::Vector<TypePtr>{bounded_ptr, floating_ptr, integer_ptr};
        };
        LO6RS_TEST_CHECK(read_with(known_only, ranked)
                             .unknownPropertySets()[0]
                             ->find("Extra")
                             ->m_pSuggestedType == floating_ptr);
        // The second sample disqualifies float for the whole population.
        const std::string precision = R"({"Classes" = [2;"Sample";"Sample";];
            "Objects" = [2;{"Value" = 1;"Extra" = 1.25;};{"Value" = 2;"Extra" = 16777217;};];})";
        auto precise = promoting;
        auto single_ptr = float_type<float>();
        auto wide_integer_ptr = integer_type<std::int64_t>();
        precise.policy().m_unknownPropertyCandidates = [&](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{single_ptr, floating_ptr, wide_integer_ptr};
        };
        auto precise_graph = read_with(precision, precise);
        LO6RS_TEST_CHECK(precise_graph.unknownPropertySets()[0]->find("Extra")->m_pSuggestedType ==
                         floating_ptr);
        LO6RS_TEST_CHECK(precise_graph.at(0).genericProperties()[0].m_pPromoted->get<double>() ==
                         1.25);
        LO6RS_TEST_CHECK(precise_graph.at(1).genericProperties()[0].m_pPromoted->get<double>() ==
                         16777217.0);
        // A shortest floating spelling can conceal rounding. Require exact value evidence.
        auto check_direct = [&](std::string_view sample, TypePtr expected_ptr) {
            CSample target;
            std::istringstream stream("{\"Value\" = 0;\"Extra\" = " + std::string(sample) + ";}");
            read_object(stream, target, format<CText>(), precise);
            auto data_ptr = target.genericData();
            LO6RS_TEST_CHECK(data_ptr &&
                             data_ptr->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType ==
                                 expected_ptr);
            LO6RS_TEST_CHECK(static_cast<bool>(data_ptr->m_properties[0].m_pPromoted) ==
                             static_cast<bool>(expected_ptr));
            LO6RS_TEST_CHECK(data_ptr->m_properties[0].m_value.render() == sample);
        };
        check_direct("9007199254740993", wide_integer_ptr);
        check_direct("1000000000000000100", wide_integer_ptr);
        check_direct("0.10000000000000001", {});
        check_direct("0.1", {});
        check_direct("00125e-2", single_ptr);
        check_direct("-0.00e+12", single_ptr);
        check_direct("1.000000000000000000000000000001", {});
        // Exact subnormal binary32, expressed as a decimal scientific token.
        check_direct("1."
                     "40129846432481707092372958328991613128026194187651577175706828388979108268586"
                     "060148663818836212158203125e-45",
                     single_ptr);
        // Ordinary formatting is unchanged, even for a value that cannot be inferred exactly.
        std::ostringstream ordinary_float;
        CLegacyText::scalarWrite(ordinary_float, 0.1);
        LO6RS_TEST_CHECK(ordinary_float.str() == "0.1");
        // Exact witnesses are bounded, independently of the source spelling.
        check_direct("1e20", floating_ptr);
        auto limited = precise;
        limited.limits().m_maxString = 16;
        CSample limited_target;
        std::istringstream short_source(R"({"Value" = 0;"Extra" = 1e20;})");
        read_object(short_source, limited_target, format<CText>(), limited);
        LO6RS_TEST_CHECK(
            !limited_target.genericData()->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType);
        LO6RS_TEST_CHECK(!limited_target.genericProperties()[0].m_pPromoted);
        LO6RS_TEST_CHECK(limited_target.genericProperties()[0].m_value.render() == "1e20");
        // Equivalent escaped string spelling does not require byte equality.
        auto quoted = precise;
        quoted.policy().m_unknownPropertyCandidates = [&](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{string_ptr};
        };
        CSample quoted_target;
        std::istringstream quoted_source(R"({"Value" = 0;"Extra" = "\x41\x09";})");
        read_object(quoted_source, quoted_target, format<CText>(), quoted);
        LO6RS_TEST_CHECK(quoted_target.genericProperties()[0].m_pPromoted->get<std::string>() ==
                         "A\t");
        LO6RS_TEST_CHECK(quoted_target.genericProperties()[0].m_value.render() == R"("\x41\x09")");
        auto narrow_list_ptr = sequence_type<float>(single_ptr);
        auto wide_list_ptr = sequence_type<double>(floating_ptr);
        precise.policy().m_unknownPropertyCandidates = [&](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{narrow_list_ptr, wide_list_ptr};
        };
        std::istringstream nested(R"("Sample" {"Value" = 0;"Extra" = [ 1.25; 16777217; ];})");
        auto precise_tree_ptr = read_tree(nested, format<CText>(), precise);
        LO6RS_TEST_CHECK(precise_tree_ptr->genericData()
                             ->m_pUnknownDefinitions->find("Extra")
                             ->m_pSuggestedType == wide_list_ptr);
        LO6RS_TEST_CHECK(
            precise_tree_ptr->genericProperties()[0].m_pPromoted->get<std::vector<double>>()[1] ==
            16777217.0);
        precise.policy().m_bPromoteUnknownProperties = false;
        std::istringstream lossy(R"("Sample" {"Value" = 0;"Extra" = [1.25; 0.1;];})");
        auto opaque_tree_ptr = read_tree(lossy, format<CText>(), precise);
        LO6RS_TEST_CHECK(!opaque_tree_ptr->genericData()
                              ->m_pUnknownDefinitions->find("Extra")
                              ->m_pSuggestedType);
        LO6RS_TEST_CHECK(!opaque_tree_ptr->genericProperties()[0].m_pPromoted);
        auto invalid = c;
        invalid.policy().m_unknownPropertyCandidates =
            [&](const CUnknownPropertySet&, const CUnknownProperty&, const CFormat&) {
                return memory::Vector<TypePtr>{integer_ptr, shared_object_type<CObject>()};
            };
        rejected_bool = false;
        try {
            (void)read_with(known_only, invalid);
        } catch (const std::invalid_argument&) {
            rejected_bool = true;
        }
        LO6RS_TEST_CHECK(rejected_bool);
        invalid.policy().m_unknownPropertyCandidates =
            [](const CUnknownPropertySet&, const CUnknownProperty&,
               const CFormat&) -> memory::Vector<TypePtr> { throw std::bad_alloc(); };
        rejected_bool = false;
        try {
            (void)read_with(known_only, invalid);
        } catch (const std::bad_alloc&) {
            rejected_bool = true;
        }
        LO6RS_TEST_CHECK(rejected_bool && class_registry().size() == registry_size);
        const std::string fully_known = R"({"Classes" = [1;"Sample";];
            "Objects" = [1;{"Value" = 5;};];})";
        auto ordinary = read_with(fully_known, invalid);
        LO6RS_TEST_CHECK(ordinary.unknownPropertySets().empty() &&
                         ordinary.unknownClasses().empty());
        std::cout << "unknown definition populations PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
