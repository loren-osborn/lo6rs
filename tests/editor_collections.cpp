#include <lo6rs/lo6rs.hpp>
#include <iostream>

namespace lo6rs_test_editor_collections {
using namespace lo6rs;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
using Row = std::vector<int>;
using Matrix = std::vector<Row>;
struct CGrid : CObject {
    Matrix m_rows{{1, 2}, {3, 4}};
    std::array<Row, 1> m_fixed{{{5, 6}}};
    LO6RS_DECLARE_CLASS(CGrid, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CGrid, "Grid", "Grid")
LO6RS_PROPERTY_NAMED(m_rows, "rows", "Rows",
                     sequence_type<Row>(sequence_type<int>(integer_type<int>(0, 10))));
LO6RS_PROPERTY_NAMED(m_fixed, "fixed", "Fixed",
                     array_type<Row, 1>(sequence_type<int>(integer_type<int>(0, 10))));
LO6RS_END_CLASS()
int run() {
    try {
        CGrid g;
        editor::CSession s;
        s.select(g);
        editor::CCommandModel commands(s);
        s.insertPath("rows", {1}, 1, 8);
        LO6RS_TEST_CHECK(g.m_rows == Matrix({{1, 2}, {3, 8, 4}}));
        s.erasePath("rows", {0}, 0);
        LO6RS_TEST_CHECK(g.m_rows == Matrix({{2}, {3, 8, 4}}));
        LO6RS_TEST_CHECK(s.undo() && g.m_rows[0] == Row({1, 2}));
        LO6RS_TEST_CHECK(s.undo() && g.m_rows[1] == Row({3, 4}));
        LO6RS_TEST_CHECK(s.redo() && g.m_rows[1] == Row({3, 8, 4}));
        LO6RS_TEST_THROWS(s.insertPath("rows", {1}, 1, 11));
        LO6RS_TEST_THROWS(s.erasePath("rows", {9}, 0));
        LO6RS_TEST_THROWS(s.erasePath("fixed", {}, 0));
        LO6RS_TEST_CHECK(g.m_rows == Matrix({{1, 2}, {3, 8, 4}}));
        s.insertPath("fixed", {0}, 2, 9);
        LO6RS_TEST_CHECK(g.m_fixed[0] == Row({5, 6, 9}));
        LO6RS_TEST_CHECK(commands.execute("set-at rows 0/1 7").m_message.empty() &&
                         g.m_rows[0] == Row({1, 7}));
        LO6RS_TEST_CHECK(commands.execute("insert-at rows 1 0 5").m_message.empty() &&
                         g.m_rows[1] == Row({5, 3, 8, 4}));
        LO6RS_TEST_CHECK(commands.execute("erase-at rows 1 2").m_message.empty() &&
                         g.m_rows[1] == Row({5, 3, 4}));
        LO6RS_TEST_CHECK(commands.execute("insert-at rows . 2 [9;10;]").m_message.empty() &&
                         g.m_rows[2] == Row({9, 10}));
        auto before = g.m_rows;
        for (auto bad_ptr :
             {"set-at rows 0//1 5", "set-at rows 0/ 5", "set-at rows /0 5",
              "set-at rows 999999999999999999999999999999 5", "set-at rows",
              "insert-at rows 0", "erase-at rows", "set-at", "set \"",
              "set-at rows 0/1 6 trailing", "insert-at rows 1 -1 4",
              "erase-at rows 0 9", "erase-at rows 0 0 trailing", "insert-at rows 0 0 12",
              "set-at rows 0/0/0 4"}) {
            LO6RS_TEST_CHECK(commands.execute(bad_ptr).m_message.starts_with("Error:"));
            LO6RS_TEST_CHECK(g.m_rows == before);
        }
        LO6RS_TEST_CHECK(s.undo() && g.m_rows.size() == 2);
        LO6RS_TEST_CHECK(s.redo() && g.m_rows == before);
        s.select(std::as_const(g));
        LO6RS_TEST_CHECK(commands.execute("erase-at rows . 0").m_message.starts_with("Error:") &&
                         g.m_rows == before);
        std::cout << "editor collections PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_editor_collections

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_editor_collections::run();
}
#endif
