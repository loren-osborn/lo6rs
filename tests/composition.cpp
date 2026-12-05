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
enum class State { IDLE, ACTIVE };
struct CValues : CObject {
    std::vector<std::optional<int>> data{1, 2};
    std::array<int, 2> fixed{1, 2};
    State state = State::IDLE;
    LO6RS_DECLARE_CLASS(CValues, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CValues, "Values", "Values")
LO6RS_PROPERTY(data, "Data",
               sequence_type<std::optional<int>>(optional_type<int>(integer_type<int>(0, 10))));
LO6RS_PROPERTY(fixed, "Fixed", array_type<int, 2>(integer_type<int>(0, 10)));
LO6RS_PROPERTY(state, "State",
               enum_type<State>({{State::IDLE, {"idle", "Idle"}},
                                 {State::ACTIVE, {"active", "Active"}}}));
LO6RS_END_CLASS()
int main() {
    try {
        CValues v;
        editor::CSession e;
        e.select(v);
        e.insertElement("data", 1, std::optional<int>{3});
        CHECK(v.data == std::vector<std::optional<int>>({1, 3, 2}));
        e.eraseElement("data", 0);
        CHECK(v.data == std::vector<std::optional<int>>({3, 2}));
        CHECK(e.undo());
        CHECK(v.data.size() == 3);
        CHECK(e.redo());
        CHECK(v.data.size() == 2);
        THROWS(e.insertElement("data", 9, std::optional<int>{1}));
        THROWS(e.insertElement("data", 0, std::optional<int>{11}));
        THROWS(e.eraseElement("fixed", 0));
        CHECK(v.data.size() == 2);
        e.editPath("data", {1, 0}, memory::any(5));
        CHECK(v.data[1] == 5);
        CHECK(e.undo());
        CHECK(v.data[1] == 2);
        THROWS(e.editPath("data", {0, 0}, memory::any(12)));
        CHECK(v.data[0] == 3);
        scripting::CSession s;
        auto id = s.bind(v);
        using scripting::Array;
        using scripting::CValue;
        s.set(id, "data", Array{CValue(4.0), CValue(std::monostate{}), CValue(7.0)});
        CHECK(v.data == std::vector<std::optional<int>>({4, std::nullopt, 7}));
        auto a = std::get<Array>(s.get(id, "data"));
        CHECK(std::get<double>(a[0]) == 4 && std::holds_alternative<std::monostate>(a[1]) &&
              std::get<double>(a[2]) == 7);
        THROWS(s.set(id, "data", Array{CValue(11.0)}));
        CHECK(v.data.size() == 3);
        THROWS(s.set(id, "fixed", Array{CValue(1.0)}));
        s.set(id, "state", std::string("active"));
        CHECK(v.state == State::ACTIVE);
        CHECK(std::get<std::string>(s.get(id, "state")) == "active");
        THROWS(s.set(id, "state", std::string("Active")));
        std::cout << "composition: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
