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
void inspect_object(Game& game, CObject& object, std::istream& in, std::ostream& out) {
    editor::CEditorRegistry registry;
    registry.composite(Terrain::static_class_info(), {"position", "Position"}, {"x", "y"});
    registry.composite(Creature::static_class_info(), {"position", "Position"}, {"x", "y"});
    editor::Session session(nullptr, &registry);
    // Convenient session labels, distinct from saved address32 tokens.
    for (auto& c : game.creatures)
        session.bind("creature-" + std::to_string(c->id), *c);
    for (std::size_t i = 0; i < game.level->terrain.size(); ++i) {
        auto& t = game.level->terrain[i];
        if (dynamic_cast<FertilityZone*>(t.get()))
            session.bind("zone-" + std::to_string(i), *t);
        else
            session.bind("terrain-" + std::to_string(t->x) + "-" + std::to_string(t->y), *t);
    }
    session.select(object);
    auto prototype = [&](const CObject& value) {
        editor::Session readonly;
        readonly.select(value);
        for (const auto& field : readonly.fields())
            out << "  " << field.name.programmatic << " = "
                << readonly.text(field.name.programmatic) << '\n';
    };
    auto show = [&] {
        out << "Editing " << object.class_info().name().human << '\n';
        for (const auto& field : session.fields())
            out << field.name.programmatic << " = " << session.text(field.name.programmatic)
                << (field.presentation == PropertyPresentation::NON_EDITABLE ? " [non-editable]"
                                                                             : "")
                << '\n';
        for (auto& c : session.composites()) {
            out << c.name.programmatic << " =";
            for (auto& value : session.composite_text(c.name.programmatic))
                out << ' ' << value;
            out << '\n';
        }
        if (auto wall = dynamic_cast<Wall*>(&object)) {
            out << "Prototype " << wall->wall_type.name().programmatic << " (shared, read-only)\n";
            prototype(*wall->wall_type);
            out << "Wall type choices:";
            for (auto index : wall_types().ids())
                out << ' ' << wall_types().item_name(index).human;
            out << '\n';
        }
        if (auto c = dynamic_cast<Creature*>(&object)) {
            out << "Prototype " << c->living_type.name().programmatic << " (shared, read-only)\n";
            prototype(*c->living_type);
            out << "Living type choices:";
            for (auto index : living_types().ids())
                out << ' ' << living_types().item_name(index).human;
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
                session.edit_composite_text(name, cmd, [&] { validate(game); });
            } else if (op == "set" || op == "set-field" || op == "reset") {
                require(bool(cmd >> name), "missing property");
                if (op == "set-field") {
                    std::string field;
                    require(bool(cmd >> field), "missing field");
                    std::getline(cmd >> std::ws, value);
                    session.edit_bitfield_text(name, field, value);
                } else if (op == "reset") {
                    require(!(cmd >> value), "unexpected reset argument");
                    session.reset(name);
                } else {
                    std::getline(cmd >> std::ws, value);
                    session.edit_text(name, value);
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
