#include "../noninteractive_errors.hpp"
#include <lo6rs/editor.hpp>
#include <iostream>

namespace probe {
std::size_t outstanding();
void fail_after(std::size_t n);
void cancel_failure();
} // namespace probe
using namespace lo6rs;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
struct CTestNode : CObject {
    int value = 1;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Publication Node")
LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_END_CLASS()

// Allocation failure must not publish an object that the operation reports as
// failed. Sweep every provider allocation rather than depending on order.
static void publication_sweep(bool duplicate) {
    bool succeeded = false;
    std::size_t failures = 0;
    for (std::size_t n = 0; n < 64 && !succeeded; ++n) {
        auto before = probe::outstanding();
        {
            CTestNode original;
            editor::CSession session;
            session.select(original);
            session.bind("original", original);
            session.edit("value", 4);
            auto operation = [&]() -> CObject& {
                return duplicate ? session.duplicate("new") : session.create("Node", "new");
            };
            auto check_success = [&](CObject& object) {
                CHECK(&session.inspect() == &object);
                CHECK(&object != &original);
                CHECK(static_cast<CTestNode&>(object).value == (duplicate ? 4 : 1));
                CHECK(session.objectNames() == std::vector<std::string>({"new", "original"}));
                CHECK(session.back() && &session.inspect() == &original);
                CHECK(!session.back());
            };
            probe::fail_after(n);
            try {
                auto& object = operation();
                probe::cancel_failure();
                check_success(object);
                succeeded = true;
            } catch (const std::bad_alloc&) {
                probe::cancel_failure();
                ++failures;
                CHECK(&session.inspect() == &original);
                CHECK(session.objectNames() == std::vector<std::string>({"original"}));
                CHECK(!session.back());
                check_success(operation());
            }
            CHECK(session.undo() && original.value == 1);
            CHECK(session.redo() && original.value == 4);
        }
        CHECK(probe::outstanding() == before);
    }
    CHECK(succeeded && failures > 0);
}
static void publication_validation() {
    CTestNode original;
    editor::CSession session;
    session.select(original);
    session.bind("original", original);
    for (const std::string& id : {std::string{}, std::string{"original"}}) {
        for (bool duplicate : {false, true}) {
            bool rejected = false;
            try {
                if (duplicate)
                    session.duplicate(id);
                else
                    session.create("Node", id);
            } catch (const std::invalid_argument&) {
                rejected = true;
            }
            CHECK(rejected && &session.inspect() == &original && !session.back());
            CHECK(session.objectNames() == std::vector<std::string>({"original"}));
        }
    }
    // An expired identity may be reused, including when no object is selected.
    editor::CSession fresh;
    {
        CTestNode dying;
        fresh.bind("reused", dying);
    }
    auto& created = fresh.create("Node", "reused");
    CHECK(&fresh.inspect() == &created && !fresh.back());
    CHECK(fresh.objectNames() == std::vector<std::string>({"reused"}));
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
