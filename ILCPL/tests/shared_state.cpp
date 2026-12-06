#include <ilcpl/ilcpl.hpp>
#include <array>
#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
#define ILCPL_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "shared state check failed at %d: %s\n", __LINE__, #__VA_ARGS__); \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct CTracked {
    int* m_pDestroyed;
    int m_value;
    CTracked(int& d, int v) : m_pDestroyed(&d), m_value(v) {}
    ~CTracked() {
        ++*m_pDestroyed;
    }
};
int main() {
    int destroyed = 0;
    CObjectRegistry objects;
    std::pmr::monotonic_buffer_resource storage;
    CSharedState state(&storage);
    ILCPL_TEST_CHECK(!state.get("missing") && !state.erase("missing"));
    ILCPL_TEST_CHECK(!state.set("", CNull{}));
    ILCPL_TEST_CHECK(!state.set("invalid", CObjectHandle{}));
    ILCPL_TEST_CHECK(!state.set("invalid", CCallableHandle{}));
    ILCPL_TEST_CHECK(state.set("nil", CNull{}) && state.get("nil") &&
                     std::holds_alternative<CNull>(*state.get("nil")));
    ILCPL_TEST_CHECK(state.set("text", std::pmr::string("hello world with a long string")));
    auto text = state.get("text", &storage);
    ILCPL_TEST_CHECK(text && std::get<std::pmr::string>(*text) == "hello world with a long string");
    ILCPL_TEST_CHECK(std::get<std::pmr::string>(*text).get_allocator().resource() == &storage);
    ILCPL_TEST_CHECK(state.set("number", CNumber{std::uint64_t{18446744073709551615ull},
                                                 {NumericCategory::UNSIGNED_INTEGER, 64, {}}}));
    auto n = state.get("number");
    ILCPL_TEST_CHECK(n && convert<std::uint64_t>(*n).m_value ==
                              std::numeric_limits<std::uint64_t>::max());
    ILCPL_TEST_CHECK(std::get<CNumber>(*n).m_preference.m_widthBits == 64);
    auto handle = objects.make<CTracked>(destroyed, 12);
    const auto id = handle.id();
    ILCPL_TEST_CHECK(state.set("object", handle));
    handle = {};
    {
        auto outer = objects.execution();
        auto language_a = state.get("object");
        auto language_b = state.get("object");
        ILCPL_TEST_CHECK(language_a && language_b);
        ILCPL_TEST_CHECK(std::get<CObjectHandle>(*language_a).id() == id);
        ILCPL_TEST_CHECK(std::get<CObjectHandle>(*language_b).id() == id);
        std::get<CObjectHandle>(*language_a).get<CTracked>()->m_value = 19;
        ILCPL_TEST_CHECK(std::get<CObjectHandle>(*language_b).get<CTracked>()->m_value == 19);
        ILCPL_TEST_CHECK(state.erase("object"));
        language_a.reset();
        language_b.reset();
        ILCPL_TEST_CHECK(destroyed == 0);
    }
    ILCPL_TEST_CHECK(destroyed == 1);
    auto callable = make_callable([](std::span<const BoundaryValue>, std::pmr::memory_resource*) {
        return CInvocationResult{
            BoundaryValue{true}, InvocationError::NONE, {}, ConversionError::NONE};
    });
    const auto callable_id = callable.id();
    ILCPL_TEST_CHECK(state.set("call", callable));
    callable = {};
    auto moved = state.take("call");
    ILCPL_TEST_CHECK(moved && !state.get("call"));
    ILCPL_TEST_CHECK(std::get<CCallableHandle>(*moved).id() == callable_id);
    ILCPL_TEST_CHECK(
        std::get<bool>(*invoke_callable(std::get<CCallableHandle>(*moved), {}).m_value));
    ILCPL_TEST_CHECK(!state.take("call"));
    ILCPL_TEST_CHECK(state.set("text", CNull{}));
    ILCPL_TEST_CHECK(std::holds_alternative<CNull>(*state.get("text")));
    ILCPL_TEST_CHECK(state.size() == 3);
    return 0;
}
