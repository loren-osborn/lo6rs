#include <lo6rs/editor/session.hpp>

namespace {
using namespace lo6rs;
struct CEditedActor : CObject {
    int value = 3;
    std::vector<int> items{1, 2};
    LO6RS_DECLARE_CLASS(CEditedActor, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CEditedActor, "EditedActor", "Edited Actor")
LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_PROPERTY(items, "Items", sequence_type<int>(integer_type<int>(0, 10)));
LO6RS_END_CLASS()
} // namespace

bool narrow_editor_contract() {
    CEditedActor actor;
    editor::CSession edit;
    edit.bind("actor", actor);
    edit.select(actor);
    edit.transaction([](editor::CSession& session) {
        session.edit("value", 4);
        session.insertElement("items", 1, 7);
    });
    if (actor.value != 4 || actor.items != std::vector<int>({1, 7, 2}) || !edit.undo() ||
        actor.value != 3 || actor.items != std::vector<int>({1, 2}) || !edit.redo())
        return false;
    if (actor.value != 4 || actor.items != std::vector<int>({1, 7, 2}))
        return false;
    try {
        edit.edit("value", 11);
        return false;
    } catch (const std::out_of_range&) {
        if (actor.value != 4)
            return false;
    }
    auto& copy = edit.duplicate("copy");
    return &edit.inspect() == &copy && static_cast<CEditedActor&>(copy).items == actor.items &&
           edit.back() && &edit.inspect() == &actor;
}
