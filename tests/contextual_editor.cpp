#include <lo6rs/editor.hpp>
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
using namespace lo6rs::editor;

namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected contextual rejection");
}
struct CLocation : CObject {
    int m_x = 3, m_y = 4;
    LO6RS_DECLARE_CLASS(CLocation, CObject);
};
LO6RS_BEGIN_CLASS(CLocation, "Location")
LO6RS_PROPERTY(m_x, "X", integer_type<int>(0, 100));
LO6RS_PROPERTY(m_y, "Y", integer_type<int>());
LO6RS_PROFILE("game_a", "Game A", {{"m_x", "Horizontal"}});
LO6RS_PROFILE("game_b", "Game B", {{"m_y", "Vertical"}});
LO6RS_END_CLASS()
struct CActor : CObject {
    CLocation m_location;
    int m_health = 20, m_armor = 15;
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
LO6RS_BEGIN_CLASS(CActor, "Actor")
LO6RS_PROPERTY(m_health, "Health", integer_type<int>(0, 100));
LO6RS_PROPERTY(m_armor, "Armor", integer_type<int>());
LO6RS_PROPERTY(m_location, "Location", object_type<CLocation>());
LO6RS_END_CLASS()
CCompatibilityProfile game_a() {
    return {CName{"game_a", "Game A"},
            {{"m_location", "Position"},
             {"m_health", "Hit points"},
             CSerializedField::adapt<CActor, int>(
                 "Total", integer_type<int>(),
                 [](const CActor& actor) { return actor.m_health + actor.m_armor; },
                 [](CActor& actor, int total) { actor.m_health = total - actor.m_armor; })},
            CName{"GameAActor", "Game A Actor"}};
}
CCompatibilityProfile game_b() {
    return {CName{"game_b", "Game B"},
            {{"m_armor", "Shield"}, {"m_location", "Location"}},
            CName{"GameBActor", "Game B Actor"}};
}
CContext context_a() {
    CContext context;
    context.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    context.knowledge().m_pAssetContext->select(CActor::GetStaticClassInfo(), game_a());
    context.select(CLocation::GetStaticClassInfo(), "game_a");
    return context;
}
CContext context_b() {
    CContext context;
    context.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    context.knowledge().m_pAssetContext->select(CActor::GetStaticClassInfo(), game_b());
    context.select(CLocation::GetStaticClassInfo(), "game_b");
    return context;
}
void editors() {
    CActor actor;
    const auto a = context_a();
    const auto b = context_b();
    CSession first(a), second(b), native;
    first.select(actor);
    second.select(actor);
    native.select(actor);
    const auto fields = first.fields();
    check(fields.size() == 3 && fields[0].m_name.m_programmatic == "Position" &&
              fields[1].m_name.m_programmatic == "Hit points" &&
              fields[2].m_name.m_programmatic == "Total",
          "wrong contextual field order");
    check(first.className().m_programmatic == "GameAActor" &&
              second.className().m_programmatic == "GameBActor" &&
              native.className().m_programmatic == "CActor",
          "wrong contextual class name");
    check(second.fields().size() == 2 && native.fields().size() == 3 &&
              actor.GetClassInfo().property("m_health").name().m_human == "Health",
          "context changed native definition");
    check(first.text("Total") == "35" && !first.editable("Total"), "adapter projection");
    rejects([&] { first.editText("Total", "40"); });
    rejects([&] { first.edit("m_health", 22); });
    rejects([&] { first.editText("m_armor", "9"); });
    rejects([&] { second.editText("Hit points", "9"); });
    rejects([&] { first.addGenericText("Extra", "9"); });
    first.editText("Hit points", "30");
    check(actor.m_health == 30 && actor.m_armor == 15 && first.text("Total") == "45",
          "mapped edit or refreshed projection failed");
    second.editText("Shield", "25");
    check(first.undo() && actor.m_health == 20 && actor.m_armor == 25,
          "undo changed unrelated native field");
    check(first.redo() && actor.m_health == 30 && actor.m_armor == 25, "mapped redo failed");
    rejects([&] { first.editText("Hit points", "101"); });
    rejects([&] {
        first.transaction([&](CSession& session) {
            session.editText("Hit points", "40");
            session.editText("Hit points", "101");
        });
    });
    check(actor.m_health == 30 && actor.m_armor == 25, "mapped transaction rollback failed");
    first.follow("Position");
    check(first.fields().size() == 1 && first.fields()[0].m_name.m_programmatic == "Horizontal",
          "nested context lost");
    first.editText("Horizontal", "13");
    rejects([&] { first.edit("m_y", 8); });
    check(actor.m_location.m_x == 13 && actor.m_location.m_y == 4 && first.back(),
          "nested mapped edit or navigation failed");
    second.follow("Location");
    check(second.fields().size() == 1 && second.text("Vertical") == "4", "second context leaked");
    second.editText("Vertical", "9");
    check(actor.m_location.m_x == 13 && actor.m_location.m_y == 9, "second nested edit failed");
    check(second.back(), "second navigation failed");
    check(!first.editable("Position"), "shimmed compound replacement advertised");
    rejects([&] { first.editText("Position", "{\"Horizontal\"=19;}"); });
    rejects([&] { first.edit("Position", CLocation{}); });
    rejects([&] { first.reset("Position"); });
    auto position = reflected_property(CObjectView(actor), "Position", a);
    rejects([&] { position.assign(CLocation{}); });
    rejects([&] { position.assignInteraction(CLocation{}); });
    CContext nested_only;
    nested_only.select(CLocation::GetStaticClassInfo(), "game_a");
    CSession nested(nested_only);
    nested.select(actor);
    check(!nested.editable("m_location"), "unshimmed parent bypassed nested shim");
    rejects([&] { nested.reset("m_location"); });
    check(actor.m_location.m_x == 13 && actor.m_location.m_y == 9,
          "compound replacement damaged omitted state");
    check(native.editable("m_location"), "native editor restricted by unrelated context");
    first.select(std::as_const(actor));
    check(!first.editable("Hit points"), "const selection editable");
    rejects([&] { first.editText("Hit points", "21"); });
    CSession creator(a);
    rejects([&] { creator.create("CActor", "native"); });
    auto& created = creator.create("GameAActor", "game_a");
    check(&created.GetClassInfo() == &actor.GetClassInfo(),
          "contextual factory changed native identity");
    // A separately constructed editor freezes selections, not native global metadata.
    CContext evolving;
    evolving.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    CSession prior(evolving);
    evolving.knowledge().m_pAssetContext->select(CActor::GetStaticClassInfo(), game_b());
    prior.select(actor);
    check(prior.fields().size() == 3, "existing session changed its selected description");
}
void documents() {
    CActor actor;
    const auto a = context_a();
    const auto b = context_b();
    const auto& text = format<CText>();
    std::ostringstream native;
    write_tree(native, actor, text);
    std::ostringstream historical;
    write_tree(historical, actor, text, a);
    std::istringstream bad(native.str());
    rejects([&] { read_tree(bad, text, a); });
    std::istringstream other(historical.str());
    rejects([&] { read_tree(other, text, b); });
    std::istringstream matched(historical.str());
    check(read_tree(matched, text, a)->GetClassInfo().name().m_programmatic == "CActor",
          "matched shim did not retain native identity");
    const auto& binary = default_binary_format();
    auto bytes = binary.encodeObject(actor, a);
    auto native_bytes = binary.encodeObject(actor);
    CActor destination;
    destination.m_health = 77;
    std::istringstream wrong(native_bytes);
    rejects([&] { binary.readObject(wrong, native_bytes.size(), destination, a); });
    check(destination.m_health == 77, "wrong context modified native object");
    std::istringstream valid(bytes);
    binary.readObject(valid, bytes.size(), destination, a);
    check(destination.m_health == actor.m_health, "matching contextual dictionary read failed");
}
} // namespace
int main() try {
    editors();
    documents();
    std::cout << "contextual editor PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
