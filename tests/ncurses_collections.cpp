#include <lo6rs/backends/ncurses.hpp>
#include <iostream>
using namespace lo6rs;
using Row = std::vector<int>;
using Matrix = std::vector<Row>;
struct CSample : CObject {
    Matrix m_rows{{1, 2}, {3, 4}};
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY_NAMED(m_rows, "rows", "Rows",
                     sequence_type<Row>(sequence_type<int>(integer_type<int>(0, 10))));
LO6RS_END_CLASS()
int main() {
    try {
        CSample s;
        editor::CNcursesBackend backend;
        editor::CSession session(&backend);
        session.select(s);
        session.present();
        if (s.m_rows != Matrix({{1, 7}, {5, 3, 4}, {9, 10}}))
            return 1;
        std::cout << "NCURSES_COLLECTIONS=PASS\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
