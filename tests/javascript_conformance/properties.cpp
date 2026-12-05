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
    recovery.m_unknownFields = serialization::UnknownFieldPolicy::PRESERVE;
    recovery.m_bPromoteUnknownProperties = true;
    recovery.m_unknownPropertyCandidates = [](const auto&, const auto&, const auto&) {
        return memory::Vector<TypePtr>{integer_type<int>()};
    };
    std::istringstream recovered_input(text);
    auto recovered = serialization::read_tree(
        recovered_input, serialization::format<serialization::CText>(), recovery);
    CTestEngine recovery_js;
    recovery_js.bind("recovered", *recovered);
    recovery_js.bind("observer", std::as_const(*recovered));
    CHECK(std::get<double>(recovery_js.evaluate("recovered['Future rating']")) == 12);
    CHECK(std::get<double>(recovery_js.evaluate(
              "recovered['Future rating']=17; lo6rsProperties.get(observer,'Future rating')")) ==
          17);
    THROWS(recovery_js.evaluate("observer['Future rating']=19"));
    CHECK(std::get<std::string>(
              recovery_js.evaluate("lo6rsGeneric.get(recovered,'Future rating')")) == "17");
    THROWS(recovery_js.evaluate("lo6rsProperties.set(observer,'Future rating',19)"));
    THROWS(recovery_js.bind("lo6rsProperties", *recovered));
    // The method name is legal as an unknown serialized field, but must
    // not prevent the native method from being called in JavaScript.
    CActor actor_source;
    std::ostringstream actor_encoded;
    serialization::write_tree(actor_encoded, actor_source,
                              serialization::format<serialization::CText>());
    auto actor_text = actor_encoded.str();
    actor_text.insert(actor_text.rfind('}'), "\"damage\" = 12;\n");
    std::istringstream actor_input(actor_text);
    auto actor_recovered = serialization::read_tree(
        actor_input, serialization::format<serialization::CText>(), recovery);
    recovery_js.bind("futureActor", *actor_recovered);
    CHECK(std::get<double>(recovery_js.evaluate("futureActor.damage(5)")) == 70);
    CHECK(std::get<double>(recovery_js.evaluate("lo6rsProperties.get(futureActor,'damage')")) ==
          12);
    CHECK(std::get<double>(recovery_js.evaluate("lo6rsProperties.set(futureActor,'damage',13); "
                                                "lo6rsProperties.get(futureActor,'damage')")) ==
          13);
    CHECK(std::get<double>(recovery_js.evaluate("futureActor.damage(1)")) == 69);
    recovery_js.evaluate("lo6rsGeneric.set(futureActor,'damage','opaque')");
    THROWS(recovery_js.evaluate("lo6rsProperties.get(futureActor,'damage')"));
}

void native_properties() {
    CTestEngine js;
    CActor a;
    CHero b;
    COther o;
    js.bind("actor", a);
    js.bind("hero", b);
    js.bind("other", o);
    CHECK(std::get<double>(js.evaluate("actor.health")) == 75);
    CHECK(std::get<double>(js.evaluate("actor.health=90; actor.damage(7)")) == 83);
    CHECK(a.health == 83);
    CHECK(std::get<bool>(js.evaluate("actor.target=hero; actor.get_target()===hero")));
    CHECK(a.target == &b);
    CHECK(std::get<std::string>(js.evaluate("actor.name='Captain'; actor.name")) == "Captain");
    CHECK(a.name == "Captain");
    THROWS(js.evaluate("actor.health=200"));
    THROWS(js.evaluate("actor.damage(0.5)"));
    THROWS(js.evaluate("actor.target=other"));
    THROWS(js.evaluate("actor.damage()"));
    CHECK(a.health == 83);
    CHECK(a.target == &b);
    CHECK(std::get<bool>(js.evaluate("actor.values=[3,null,7]; actor.values[0]===3 && "
                                     "actor.values[1]===null && actor.values[2]===7")));
    CHECK(a.values[1] == std::nullopt);
    CHECK(std::get<bool>(js.evaluate("actor.targets=[hero,actor,null]; actor.targets[0]===hero "
                                     "&& actor.targets[1]===actor && actor.targets[2]===null")));
    CHECK(a.targets[0] == &b);
    THROWS(js.evaluate("actor.values=[11]"));
    THROWS(js.evaluate("actor.targets=[other]"));
    THROWS(js.evaluate("var cycle=[]; cycle.push(cycle); actor.values=cycle"));
    CHECK(a.values.size() == 3 && a.targets.size() == 3);
    auto dying = std::make_unique<CActor>();
    js.bind("dying", *dying);
    dying.reset();
    THROWS(js.evaluate("dying.health"));
    CHECK(std::get<double>(js.evaluate("actor.health")) == 83);
    CHECK(std::get<bool>(js.evaluate("actor.status[0]===true && actor.status[1]===0")));
    CHECK(std::get<double>(js.evaluate("lo6rsBitfield.set(actor,'status','bias',-4); "
                                       "lo6rsBitfield.get(actor,'status','bias')")) == -4);
    CHECK(a.status == 9);
    THROWS(js.evaluate("lo6rsBitfield.set(actor,'status','bias',4)"));
    CHECK(a.status == 9);
    CHECK(std::get<bool>(js.evaluate(
        "actor.status=[false,3]; lo6rsBitfield.get(actor,'status','enabled')===false")));
    CHECK(a.status == 6);
    CHECK(std::get<double>(js.evaluate("actor.heal()")) == 86);
    THROWS(js.evaluate("actor.heal(11)"));
    js.bind("readonlyActor", std::as_const(a));
    THROWS(js.evaluate("lo6rsBitfield.set(readonlyActor,'status','bias',1)"));
    THROWS(js.bind("lo6rsBitfield", a));
    custom_values(js);
}
