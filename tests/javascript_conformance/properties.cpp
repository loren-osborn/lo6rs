#include "fixture.hpp"

void promoted_fields() {
    // Test ordinary and explicit typed access to a genuinely promoted
    // field, including read-only views and native method-name collisions.
    CMarker source;
    std::ostringstream encoded;
    serialization::write_tree(encoded, source, serialization::format<serialization::CText>());
    auto text = encoded.str();
    auto close = text.rfind('}');
    text.insert(close, "\"Future rating\" = 12;\n");
    serialization::CContext recovery;
    recovery.policy().m_unknownFields = serialization::UnknownFieldPolicy::PRESERVE;
    recovery.policy().m_bPromoteUnknownProperties = true;
    recovery.policy().m_unknownPropertyCandidates = [](const auto&, const auto&, const auto&) {
        return memory::Vector<TypePtr>{integer_type<int>()};
    };
    std::istringstream recovered_input(text);
    auto recovered_ptr = serialization::read_tree(
        recovered_input, serialization::format<serialization::CText>(), recovery);
    CTestEngine recovery_js;
    recovery_js.bind("recovered", *recovered_ptr);
    recovery_js.bind("observer", std::as_const(*recovered_ptr));
    LO6RS_TEST_CHECK(std::get<double>(recovery_js.evaluate("recovered['Future rating']")) == 12);
    LO6RS_TEST_CHECK(
        std::get<double>(recovery_js.evaluate(
            "recovered['Future rating']=17; lo6rsProperties.get(observer,'Future rating')")) == 17);
    LO6RS_TEST_THROWS(recovery_js.evaluate("observer['Future rating']=19"));
    LO6RS_TEST_CHECK(std::get<std::string>(recovery_js.evaluate(
                         "lo6rsGeneric.get(recovered,'Future rating')")) == "17");
    LO6RS_TEST_THROWS(recovery_js.evaluate("lo6rsProperties.set(observer,'Future rating',19)"));
    LO6RS_TEST_THROWS(recovery_js.bind("lo6rsProperties", *recovered_ptr));
    // The method name is legal as an unknown serialized field, but must
    // not prevent the native method from being called in JavaScript.
    CActor actor_source;
    std::ostringstream actor_encoded;
    serialization::write_tree(actor_encoded, actor_source,
                              serialization::format<serialization::CText>());
    auto actor_text = actor_encoded.str();
    actor_text.insert(actor_text.rfind('}'), "\"damage\" = 12;\n");
    std::istringstream actor_input(actor_text);
    auto actor_recovered_ptr = serialization::read_tree(
        actor_input, serialization::format<serialization::CText>(), recovery);
    recovery_js.bind("futureActor", *actor_recovered_ptr);
    LO6RS_TEST_CHECK(std::get<double>(recovery_js.evaluate("futureActor.damage(5)")) == 70);
    LO6RS_TEST_CHECK(
        std::get<double>(recovery_js.evaluate("lo6rsProperties.get(futureActor,'damage')")) == 12);
    LO6RS_TEST_CHECK(
        std::get<double>(recovery_js.evaluate("lo6rsProperties.set(futureActor,'damage',13); "
                                              "lo6rsProperties.get(futureActor,'damage')")) == 13);
    LO6RS_TEST_CHECK(std::get<double>(recovery_js.evaluate("futureActor.damage(1)")) == 69);
    recovery_js.evaluate("lo6rsGeneric.set(futureActor,'damage','opaque')");
    LO6RS_TEST_THROWS(recovery_js.evaluate("lo6rsProperties.get(futureActor,'damage')"));
}

void native_properties() {
    CTestEngine js;
    CActor a;
    CHero b;
    COther o;
    js.bind("actor", a);
    js.bind("hero", b);
    js.bind("other", o);
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("actor.health")) == 75);
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("actor.health=90; actor.damage(7)")) == 83);
    LO6RS_TEST_CHECK(a.m_health == 83);
    LO6RS_TEST_CHECK(std::get<bool>(js.evaluate("actor.target=hero; actor.get_target()===hero")));
    LO6RS_TEST_CHECK(a.m_pTarget == &b);
    LO6RS_TEST_CHECK(std::get<std::string>(js.evaluate("actor.name='Captain'; actor.name")) ==
                     "Captain");
    LO6RS_TEST_CHECK(a.m_name == "Captain");
    LO6RS_TEST_THROWS(js.evaluate("actor.health=200"));
    LO6RS_TEST_THROWS(js.evaluate("actor.damage(0.5)"));
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("actor.pick('56.')")) == 1);
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("actor.pick('56.0')")) == 2);
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("actor.pick(56.25)")) == 2);
    LO6RS_TEST_THROWS(js.evaluate("actor.pick(56)"));
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("actor.native_add()")) == 5);
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("actor.native_add('4.')")) == 6);
    LO6RS_TEST_THROWS(js.evaluate("actor.native_add('4.0')"));
    // Calls use ILCPL coercions; edits still use exact semantic conversion.
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("actor.damage('0.')")) == 83);
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("actor.damage(0.00390625)")) == 83);
    LO6RS_TEST_THROWS(js.evaluate("actor.damage('0.0')"));
    LO6RS_TEST_THROWS(js.evaluate("actor.health='83'"));
    LO6RS_TEST_THROWS(js.evaluate("actor.target=other"));
    LO6RS_TEST_THROWS(js.evaluate("actor.damage()"));
    LO6RS_TEST_CHECK(a.m_health == 83);
    LO6RS_TEST_CHECK(a.m_pTarget == &b);
    LO6RS_TEST_CHECK(std::get<bool>(js.evaluate("actor.values=[3,null,7]; actor.values[0]===3 && "
                                                "actor.values[1]===null && actor.values[2]===7")));
    LO6RS_TEST_CHECK(a.m_values[1] == std::nullopt);
    LO6RS_TEST_CHECK(
        std::get<bool>(js.evaluate("actor.targets=[hero,actor,null]; actor.targets[0]===hero "
                                   "&& actor.targets[1]===actor && actor.targets[2]===null")));
    LO6RS_TEST_CHECK(a.m_targets[0] == &b);
    LO6RS_TEST_THROWS(js.evaluate("actor.values=[11]"));
    LO6RS_TEST_THROWS(js.evaluate("actor.targets=[other]"));
    LO6RS_TEST_THROWS(js.evaluate("var cycle=[]; cycle.push(cycle); actor.values=cycle"));
    LO6RS_TEST_CHECK(a.m_values.size() == 3 && a.m_targets.size() == 3);
    auto dying_ptr = std::make_unique<CActor>();
    js.bind("dying", *dying_ptr);
    dying_ptr.reset();
    LO6RS_TEST_THROWS(js.evaluate("dying.health"));
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("actor.health")) == 83);
    LO6RS_TEST_CHECK(std::get<bool>(js.evaluate("actor.status[0]===true && actor.status[1]===0")));
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("lo6rsBitfield.set(actor,'status','bias',-4); "
                                                  "lo6rsBitfield.get(actor,'status','bias')")) ==
                     -4);
    LO6RS_TEST_CHECK(a.m_status == 9);
    LO6RS_TEST_THROWS(js.evaluate("lo6rsBitfield.set(actor,'status','bias',4)"));
    LO6RS_TEST_CHECK(a.m_status == 9);
    LO6RS_TEST_CHECK(std::get<bool>(js.evaluate(
        "actor.status=[false,3]; lo6rsBitfield.get(actor,'status','enabled')===false")));
    LO6RS_TEST_CHECK(a.m_status == 6);
    LO6RS_TEST_CHECK(std::get<double>(js.evaluate("actor.heal()")) == 86);
    LO6RS_TEST_THROWS(js.evaluate("actor.heal(11)"));
    js.bind("readonlyActor", std::as_const(a));
    LO6RS_TEST_THROWS(js.evaluate("lo6rsBitfield.set(readonlyActor,'status','bias',1)"));
    LO6RS_TEST_THROWS(js.bind("lo6rsBitfield", a));
    custom_values(js);
}
