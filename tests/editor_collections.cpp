#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
using Row = std::vector<int>;
using Matrix = std::vector<Row>;
struct CGrid : CObject {
    Matrix rows{{1, 2}, {3, 4}};
    std::array<Row, 1> fixed{{{5, 6}}};
    LO6RS_DECLARE_CLASS(CGrid, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CGrid, "Grid", "Grid")
LO6RS_PROPERTY(rows, "Rows", sequence_type<Row>(sequence_type<int>(integer_type<int>(0, 10))));
LO6RS_PROPERTY(fixed, "Fixed", array_type<Row, 1>(sequence_type<int>(integer_type<int>(0, 10))));
LO6RS_END_CLASS()
int main() {
    try {
        CGrid g;
        editor::CSession s;
        s.select(g);
        editor::CCommandModel commands(s);
        s.insertPath("rows", {1}, 1, 8);
        CHECK(g.rows == Matrix({{1, 2}, {3, 8, 4}}));
        s.erasePath("rows", {0}, 0);
        CHECK(g.rows == Matrix({{2}, {3, 8, 4}}));
        CHECK(s.undo() && g.rows[0] == Row({1, 2}));
        CHECK(s.undo() && g.rows[1] == Row({3, 4}));
        CHECK(s.redo() && g.rows[1] == Row({3, 8, 4}));
        THROWS(s.insertPath("rows", {1}, 1, 11));
        THROWS(s.erasePath("rows", {9}, 0));
        THROWS(s.erasePath("fixed", {}, 0));
        CHECK(g.rows == Matrix({{1, 2}, {3, 8, 4}}));
        s.insertPath("fixed", {0}, 2, 9);
        CHECK(g.fixed[0] == Row({5, 6, 9}));
        CHECK(commands.execute("set-at rows 0/1 7").m_message.empty() && g.rows[0] == Row({1, 7}));
        CHECK(commands.execute("insert-at rows 1 0 5").m_message.empty() &&
              g.rows[1] == Row({5, 3, 8, 4}));
        CHECK(commands.execute("erase-at rows 1 2").m_message.empty() && g.rows[1] == Row({5, 3, 4}));
        CHECK(commands.execute("insert-at rows . 2 [9;10;]").m_message.empty() &&
              g.rows[2] == Row({9, 10}));
        auto before = g.rows;
        for (auto bad : {"set-at rows 0//1 5", "set-at rows 0/1 6 trailing",
                         "insert-at rows 1 -1 4", "erase-at rows 0 9", "erase-at rows 0 0 trailing",
                         "insert-at rows 0 0 12", "set-at rows 0/0/0 4"}) {
            CHECK(commands.execute(bad).m_message.starts_with("Error:"));
            CHECK(g.rows == before);
        }
        CHECK(s.undo() && g.rows.size() == 2);
        CHECK(s.redo() && g.rows == before);
        s.select(std::as_const(g));
        CHECK(commands.execute("erase-at rows . 0").m_message.starts_with("Error:") &&
              g.rows == before);
        std::cout << "editor collections PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
