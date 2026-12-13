#include <lo6rs/lo6rs.hpp>
#include <iostream>

namespace lo6rs_test_composition {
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
enum class State { IDLE, ACTIVE };
struct CValues : CObject {
    std::vector<std::optional<int>> m_data{1, 2};
    std::array<int, 2> m_fixed{1, 2};
    State m_state = State::IDLE;
    LO6RS_DECLARE_CLASS(CValues, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CValues, "Values", "Values")
LO6RS_PROPERTY_NAMED(m_data, "data", "Data",
                     sequence_type<std::optional<int>>(optional_type<int>(integer_type<int>(0,
                                                                                            10))));
LO6RS_PROPERTY_NAMED(m_fixed, "fixed", "Fixed", array_type<int, 2>(integer_type<int>(0, 10)));
LO6RS_PROPERTY_NAMED(m_state, "state", "State",
                     enum_type<State>({{State::IDLE, {"idle", "Idle"}},
                                       {State::ACTIVE, {"active", "Active"}}}));
LO6RS_END_CLASS()
int run() {
    try {
        CValues v;
        editor::CSession e;
        e.select(v);
        e.insertElement("data", 1, std::optional<int>{3});
        LO6RS_TEST_CHECK(v.m_data == std::vector<std::optional<int>>({1, 3, 2}));
        e.eraseElement("data", 0);
        LO6RS_TEST_CHECK(v.m_data == std::vector<std::optional<int>>({3, 2}));
        LO6RS_TEST_CHECK(e.undo());
        LO6RS_TEST_CHECK(v.m_data.size() == 3);
        LO6RS_TEST_CHECK(e.redo());
        LO6RS_TEST_CHECK(v.m_data.size() == 2);
        LO6RS_TEST_THROWS(e.insertElement("data", 9, std::optional<int>{1}));
        LO6RS_TEST_THROWS(e.insertElement("data", 0, std::optional<int>{11}));
        LO6RS_TEST_THROWS(e.eraseElement("fixed", 0));
        LO6RS_TEST_CHECK(v.m_data.size() == 2);
        e.editPath("data", {1, 0}, memory::any(5));
        LO6RS_TEST_CHECK(v.m_data[1] == 5);
        LO6RS_TEST_CHECK(e.undo());
        LO6RS_TEST_CHECK(v.m_data[1] == 2);
        LO6RS_TEST_THROWS(e.editPath("data", {0, 0}, memory::any(12)));
        LO6RS_TEST_CHECK(v.m_data[0] == 3);
        scripting::CSession s;
        auto id = s.bind(v);
        using scripting::Array;
        using scripting::CValue;
        s.set(id, "data", Array{CValue(4.0), CValue(std::monostate{}), CValue(7.0)});
        LO6RS_TEST_CHECK(v.m_data == std::vector<std::optional<int>>({4, std::nullopt, 7}));
        auto a = std::get<Array>(s.get(id, "data"));
        LO6RS_TEST_CHECK(std::get<double>(a[0]) == 4 &&
                         std::holds_alternative<std::monostate>(a[1]) &&
                         std::get<double>(a[2]) == 7);
        LO6RS_TEST_THROWS(s.set(id, "data", Array{CValue(11.0)}));
        LO6RS_TEST_CHECK(v.m_data.size() == 3);
        LO6RS_TEST_THROWS(s.set(id, "fixed", Array{CValue(1.0)}));
        s.set(id, "state", std::string("active"));
        LO6RS_TEST_CHECK(v.m_state == State::ACTIVE);
        LO6RS_TEST_CHECK(std::get<std::string>(s.get(id, "state")) == "active");
        LO6RS_TEST_THROWS(s.set(id, "state", std::string("Active")));
        std::cout << "composition: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_composition

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_composition::run();
}
#endif
