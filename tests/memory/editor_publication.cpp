#include "../noninteractive_errors.hpp"
#include <lo6rs/editor.hpp>
#include <iostream>

namespace probe {
std::size_t outstanding();
void fail_after(std::size_t n);
void cancel_failure();
} // namespace probe
using namespace lo6rs;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
struct CTestNode : CObject {
    int m_value = 1;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Publication Node")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>(0, 10));
LO6RS_END_CLASS()

// Allocation failure must not publish an object that the operation reports as
// failed. Sweep every provider allocation rather than depending on order.
static void publication_sweep(bool duplicate_bool) {
    bool succeeded_bool = false;
    std::size_t failures = 0;
    for (std::size_t n = 0; n < 64 && !succeeded_bool; ++n) {
        auto before = probe::outstanding();
        {
            CTestNode original;
            editor::CSession session;
            session.select(original);
            session.bind("original", original);
            session.edit("value", 4);
            auto operation = [&]() -> CObject& {
                return duplicate_bool ? session.duplicate("new") : session.create("Node", "new");
            };
            auto check_success = [&](CObject& object) {
                LO6RS_TEST_CHECK(&session.inspect() == &object);
                LO6RS_TEST_CHECK(&object != &original);
                LO6RS_TEST_CHECK(static_cast<CTestNode&>(object).m_value ==
                                 (duplicate_bool ? 4 : 1));
                LO6RS_TEST_CHECK(session.objectNames() ==
                                 std::vector<std::string>({"new", "original"}));
                LO6RS_TEST_CHECK(session.back() && &session.inspect() == &original);
                LO6RS_TEST_CHECK(!session.back());
            };
            probe::fail_after(n);
            try {
                auto& object = operation();
                probe::cancel_failure();
                check_success(object);
                succeeded_bool = true;
            } catch (const std::bad_alloc&) {
                probe::cancel_failure();
                ++failures;
                LO6RS_TEST_CHECK(&session.inspect() == &original);
                LO6RS_TEST_CHECK(session.objectNames() == std::vector<std::string>({"original"}));
                LO6RS_TEST_CHECK(!session.back());
                check_success(operation());
            }
            LO6RS_TEST_CHECK(session.undo() && original.m_value == 1);
            LO6RS_TEST_CHECK(session.redo() && original.m_value == 4);
        }
        LO6RS_TEST_CHECK(probe::outstanding() == before);
    }
    LO6RS_TEST_CHECK(succeeded_bool && failures > 0);
}
static void publication_validation() {
    CTestNode original;
    editor::CSession session;
    session.select(original);
    session.bind("original", original);
    for (const std::string& id : {std::string{}, std::string{"original"}}) {
        for (bool duplicate_bool : {false, true}) {
            bool rejected_bool = false;
            try {
                if (duplicate_bool)
                    session.duplicate(id);
                else
                    session.create("Node", id);
            } catch (const std::invalid_argument&) {
                rejected_bool = true;
            }
            LO6RS_TEST_CHECK(rejected_bool && &session.inspect() == &original && !session.back());
            LO6RS_TEST_CHECK(session.objectNames() == std::vector<std::string>({"original"}));
        }
    }
    // An expired identity may be reused, including when no object is selected.
    editor::CSession fresh;
    {
        CTestNode dying;
        fresh.bind("reused", dying);
    }
    auto& created = fresh.create("Node", "reused");
    LO6RS_TEST_CHECK(&fresh.inspect() == &created && !fresh.back());
    LO6RS_TEST_CHECK(fresh.objectNames() == std::vector<std::string>({"reused"}));
}

int main() {
    configure_noninteractive_test_errors();
    try {
        std::cerr << "editor publication: create contract\n";
        publication_sweep(false);
        std::cerr << "editor publication: duplicate contract\n";
        publication_sweep(true);
        std::cerr << "editor publication: validation contract\n";
        publication_validation();
        std::cout << "editor publication failure sweeps passed\n";
    } catch (const std::exception& e) {
        probe::cancel_failure();
        std::cerr << e.what() << '\n';
        return 1;
    }
}
