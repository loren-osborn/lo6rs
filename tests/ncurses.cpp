#include <lo6rs/backends/ncurses.hpp>
#include <iostream>
#include "editor_backend_fixture.hpp"

int main() {
    try {
        CSample s;
        lo6rs::editor::CNcursesBackend backend;
        lo6rs::editor::CSession session(&backend);
        session.select(s);
        session.present();
        std::cout << "NCURSES_VALUE=" << s.m_value << '\n';
        return s.m_value == 42 ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
