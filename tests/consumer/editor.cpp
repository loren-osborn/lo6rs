#include <lo6rs/editor/session.hpp>

namespace {
using namespace lo6rs;
struct CEditedActor : CObject {
    int m_value = 3;
    std::vector<int> m_items{1, 2};
    LO6RS_DECLARE_CLASS(CEditedActor, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CEditedActor, "EditedActor", "Edited Actor")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>(0, 10));
LO6RS_PROPERTY_NAMED(m_items, "items", "Items", sequence_type<int>(integer_type<int>(0, 10)));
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
    if (actor.m_value != 4 || actor.m_items != std::vector<int>({1, 7, 2}) || !edit.undo() ||
        actor.m_value != 3 || actor.m_items != std::vector<int>({1, 2}) || !edit.redo())
        return false;
    if (actor.m_value != 4 || actor.m_items != std::vector<int>({1, 7, 2}))
        return false;
    try {
        edit.edit("value", 11);
        return false;
    } catch (const std::out_of_range&) {
        if (actor.m_value != 4)
            return false;
    }
    auto& copy = edit.duplicate("copy");
    return &edit.inspect() == &copy && static_cast<CEditedActor&>(copy).m_items == actor.m_items &&
           edit.back() && &edit.inspect() == &actor;
}
