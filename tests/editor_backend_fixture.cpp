#include "editor_backend_fixture.hpp"
#include <iostream>

int main() try {
    CSample sample;
    lo6rs::editor::CSession session;
    session.select(sample);
    const auto& property = sample.GetClassInfo().property("value");
    if (property.get<int>(sample) != 10 || session.text("value") != "10")
        throw std::runtime_error("editor fixture initial value changed");
    session.editText("value", "42");
    if (property.get<int>(sample) != 42 || session.text("value") != "42")
        throw std::runtime_error("editor fixture write failed");
    bool rejected_bool = false;
    try {
        session.editText("value", "101");
    } catch (const std::exception&) {
        rejected_bool = true;
    }
    if (!rejected_bool || property.get<int>(sample) != 42)
        throw std::runtime_error("editor fixture range constraint failed");
    if (!session.undo() || property.get<int>(sample) != 10 || !session.redo() ||
        property.get<int>(sample) != 42)
        throw std::runtime_error("editor fixture history failed");
    std::cout << "shared editor fixture contract PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
