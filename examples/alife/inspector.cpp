/** @file
 * @brief Reflected object inspector with world-wide validation and editor history.
 */
#include "presentation.hpp"
#include "simulation.hpp"
#include <lo6rs/editor.hpp>
#include <sstream>

namespace alife {
// A deliberately small reflected object inspector. Session owns undo/redo;
// application validation rejects edits that violate world-wide invariants.
void inspect_object(CGame& game, CObject& object, std::istream& in, std::ostream& out) {
    editor::CEditorRegistry registry;
    registry.composite(CTerrain::GetStaticClassInfo(), {"position", "Position"}, {"x", "y"});
    registry.composite(CCreature::GetStaticClassInfo(), {"position", "Position"}, {"x", "y"});
    editor::CSession session(nullptr, &registry);
    // Convenient session labels, distinct from saved address32 tokens.
    for (auto& c : game.m_creatures)
        session.bind("creature-" + std::to_string(c->m_id), *c);
    for (std::size_t i = 0; i < game.m_pLevel->m_terrain.size(); ++i) {
        auto& t = game.m_pLevel->m_terrain[i];
        if (dynamic_cast<CFertilityZone*>(t.get()))
            session.bind("zone-" + std::to_string(i), *t);
        else
            session.bind("terrain-" + std::to_string(t->m_x) + "-" + std::to_string(t->m_y), *t);
    }
    session.select(object);
    auto prototype = [&](const CObject& value) {
        editor::CSession readonly;
        readonly.select(value);
        for (const auto& field : readonly.fields())
            out << "  " << field.m_name.m_programmatic << " = "
                << readonly.text(field.m_name.m_programmatic) << '\n';
    };
    auto show = [&] {
        out << "Editing " << object.GetClassInfo().name().m_human << '\n';
        for (const auto& field : session.fields())
            out << field.m_name.m_programmatic << " = " << session.text(field.m_name.m_programmatic)
                << (field.m_presentation == PropertyPresentation::NON_EDITABLE ? " [non-editable]"
                                                                               : "")
                << '\n';
        for (auto& c : session.composites()) {
            out << c.m_name.m_programmatic << " =";
            for (auto& value : session.compositeText(c.m_name.m_programmatic))
                out << ' ' << value;
            out << '\n';
        }
        if (auto wall_ptr = dynamic_cast<CWall*>(&object)) {
            out << "Prototype " << wall_ptr->m_wallType.name().m_programmatic
                << " (shared, read-only)\n";
            prototype(*wall_ptr->m_wallType);
            out << "Wall type choices:";
            for (auto index : wall_types().ids())
                out << ' ' << wall_types().itemName(index).m_human;
            out << '\n';
        }
        if (auto c_ptr = dynamic_cast<CCreature*>(&object)) {
            out << "Prototype " << c_ptr->m_livingType.name().m_programmatic
                << " (shared, read-only)\n";
            prototype(*c_ptr->m_livingType);
            out << "Living type choices:";
            for (auto index : living_types().ids())
                out << ' ' << living_types().itemName(index).m_human;
            out << '\n';
        }
        out << "set-composite position X Y | set PROPERTY VALUE | set-field PROPERTY FIELD VALUE | "
               "reset PROPERTY | undo | redo | list | back\n"
            << std::flush;
    };
    show();
    for (std::string line; std::getline(in, line);) {
        std::istringstream cmd(line);
        std::string op, name, value;
        cmd >> op;
        if (op == "back" || op == "quit")
            return;
        try {
            if (op == "set-composite") {
                require(bool(cmd >> name), "missing composite name");
                session.editCompositeText(name, cmd, [&] { validate(game); });
            } else if (op == "set" || op == "set-field" || op == "reset") {
                require(bool(cmd >> name), "missing property");
                if (op == "set-field") {
                    std::string field;
                    require(bool(cmd >> field), "missing field");
                    std::getline(cmd >> std::ws, value);
                    session.editBitfieldText(name, field, value);
                } else if (op == "reset") {
                    require(!(cmd >> value), "unexpected reset argument");
                    session.reset(name);
                } else {
                    std::getline(cmd >> std::ws, value);
                    session.editText(name, value);
                }
                try {
                    validate(game);
                } catch (...) {
                    session.undo();
                    throw;
                }
            } else if (op == "undo")
                session.undo();
            else if (op == "redo") {
                if (session.redo()) {
                    try {
                        validate(game);
                    } catch (...) {
                        session.undo();
                        throw;
                    }
                }
            } else if (op != "list")
                throw std::runtime_error("unknown editor command");
        } catch (const std::exception& e) {
            out << "Error: " << e.what() << '\n';
        }
        show();
    }
}
} // namespace alife
