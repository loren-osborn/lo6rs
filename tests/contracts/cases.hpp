#pragma once
#include <lo6rs/formats.hpp>
#include <functional>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <sstream>
#include <set>
namespace contracts {
using Test = std::function<void()>;
inline auto& cases() {
    static std::map<std::string, Test> result;
    return result;
}
struct CRegister {
    CRegister(std::string name, Test test) {
        if (!cases().emplace(std::move(name), std::move(test)).second)
            throw std::logic_error("duplicate test name");
    }
};
template <template <class> class T> struct CRegisterFormats {
    explicit CRegisterFormats(std::string name) {
        using namespace lo6rs::serialization;
        CRegister(name + ".text", &T<CText>::run);
        CRegister(name + ".binary", &T<CBinary>::run);
        CRegister(name + ".wire", &T<CWire>::run);
    }
};
inline int run(int argc, char** argv_ptr) {
    if (argc < 2) {
        std::cerr << "Expected at least one contract test name\n";
        return 2;
    }
    // Every registered scenario must execute in a batch; individual invocations
    // remain available for debugging. Reject an incomplete or duplicate batch.
    if (argc > 2 && static_cast<std::size_t>(argc - 1) != cases().size()) {
        std::cerr << "Incomplete contract batch\n";
        return 2;
    }
    std::set<std::string> seen;
    for (int i = 1; i < argc; ++i) {
        auto it = cases().find(argv_ptr[i]);
        if (it == cases().end() || !seen.insert(argv_ptr[i]).second) {
            std::cerr << "Unknown or duplicate test: " << argv_ptr[i] << '\n';
            return 2;
        }
        try {
            it->second();
        } catch (const std::exception& e) {
            std::cerr << it->first << ": " << e.what() << '\n';
            return 1;
        }
    }
    std::cout << "Passed " << argc - 1 << " contract scenario(s)\n";
    return 0;
}
template <class E, class Fn> void rejects(Fn&& fn) {
    try {
        fn();
    } catch (const E&) {
        return;
    }
    throw std::runtime_error("expected exception was not thrown");
}
} // namespace contracts
#define LO6RS_TEST_CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(std::string(__FILE__) + ":" + std::to_string(__LINE__) +      \
                                     ": " #__VA_ARGS__);                                           \
    } while (false)
#define LO6RS_TEST_REJECTS_AS(E, ...) ::contracts::rejects<E>([&] { (void)(__VA_ARGS__); })
#define LO6RS_TEST_REJECTS(...) LO6RS_TEST_REJECTS_AS(std::exception, __VA_ARGS__)
#define LO6RS_TEST_CASE(name, registration)                                                                                 \
    static void name();                                                                            \
    static const ::contracts::CRegister registration(#name, &name);                                   \
    static void name()
#define LO6RS_TEST_FORMAT_CASE(name, CaseType, registration)                                                                          \
    template <class F> struct CaseType {                                                               \
        static void run();                                                                         \
    };                                                                                             \
    static const ::contracts::CRegisterFormats<CaseType> registration(#name);                             \
    template <class F> void CaseType<F>::run()
