#include <lo6rs/backends/ncurses.hpp>
#include <iostream>
struct CSample : lo6rs::CObject {
    int m_value = 10;
    LO6RS_DECLARE_CLASS(CSample, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", lo6rs::integer_type<int>(0, 100));
LO6RS_END_CLASS()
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
