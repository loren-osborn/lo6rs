#include "../src/script/javascript_bridge.hpp"
#include <iostream>
#include <limits>

using namespace lo6rs;
using namespace lo6rs::scripting;
using namespace lo6rs::scripting::detail;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

template <class F> void rejects(F operation) {
    try {
        operation();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("invalid operation accepted");
}

int main() try {
    LO6RS_TEST_CHECK(checked_token(0) == 0 && checked_token(123) == 123);
    for (double n : {-1., 0.5, 9007199254740992., std::numeric_limits<double>::infinity(),
                     std::numeric_limits<double>::quiet_NaN()})
        rejects([&] { (void)checked_token(n); });
    if constexpr (sizeof(std::size_t) < 8)
        rejects([] { (void)checked_token(4294967296.); });
    validate_name("callable");
    for (auto name_ptr : {"", "__lo6rs_private"})
        rejects([&] { validate_name(name_ptr); });
    rejects([] { validate_name(std::string_view("a\0b", 3)); });
    for (auto name_ptr : {"lo6rsProperties", "lo6rsGeneric", "lo6rsBitfield", "lo6rsHost"})
        rejects([&] { validate_binding_name(name_ptr); });

    CSession session;
    CJavaScriptBridge bridge(&session), other(&session);
    LO6RS_TEST_CHECK(&bridge.m_session == &session && &other.m_session == &session);
    CListToken a{nullptr, 1}, b{nullptr, 2};
    LO6RS_TEST_CHECK(bridge.listId(a) == 0 && bridge.listId(b) == 1 && bridge.listId(a) == 0);
    LO6RS_TEST_CHECK(bridge.listToken(0) == a && bridge.listToken(1) == b);
    LO6RS_TEST_CHECK(other.listId(b) == 0 && other.listToken(0) == b);
    bool out_of_range_bool = false;
    try {
        (void)bridge.listToken(2);
    } catch (const std::out_of_range&) {
        out_of_range_bool = true;
    }
    LO6RS_TEST_CHECK(out_of_range_bool);

    auto token = [](std::size_t) -> CObjectToken { throw std::logic_error("unexpected token"); };
    auto text = [](std::size_t) { return std::string("counter"); };
    auto empty_args = [](std::size_t) -> CValue { return Array{}; };
    bridge.bindHostCallable("counter", [count = 0](const Array&) mutable -> CValue {
        return static_cast<double>(++count);
    });
    auto call = [&](auto read) {
        return std::get<double>(
            std::get<CValue>(bridge.operation(Operation::HOST_CALL, 3, token, text, read)));
    };
    LO6RS_TEST_CHECK(call(empty_args) == 1);
    // Decoding can enter trusted script and insert operations, rehashing the
    // registry. The selected callable must remain valid and retain its state.
    LO6RS_TEST_CHECK(call([&](std::size_t) -> CValue {
                         for (int i = 0; i < 256; ++i)
                             bridge.bindHostCallable("extra" + std::to_string(i),
                                                     [](const Array&) -> CValue { return {}; });
                         return Array{};
                     }) == 2);
    rejects([&] { (void)call([](std::size_t) -> CValue { return 0.; }); });
    LO6RS_TEST_CHECK(call(empty_args) == 3);
    rejects([&] { bridge.bindHostCallable("counter", [](const Array&) -> CValue { return {}; }); });
    rejects([&] { bridge.bindHostCallable("empty", {}); });
    rejects([&] { (void)other.operation(Operation::HOST_CALL, 3, token, text, empty_args); });
    // Invalid arities must not attempt to decode any arguments.
    auto unexpected = [](std::size_t) -> CValue { throw std::logic_error("unexpected value"); };
    auto unexpected_text = [](std::size_t) -> std::string {
        throw std::logic_error("unexpected text");
    };
    for (auto op : {Operation::DESCRIBE, Operation::GET, Operation::SET, Operation::INVOKE,
                    Operation::GENERIC, Operation::BITFIELD, Operation::HOST_CALL})
        rejects([&] { (void)bridge.operation(op, 0, token, unexpected_text, unexpected); });
    LO6RS_TEST_CHECK(call(empty_args) == 4);
    std::cout << "JavaScript bridge contract PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
