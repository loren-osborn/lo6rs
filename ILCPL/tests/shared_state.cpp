#include <ilcpl/ilcpl.hpp>
#include <array>
#include <cstdio>

#if defined(ILCPL_TEST_NO_RUNTIME)
#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__cpp_exceptions) || defined(_CPPUNWIND)
#error The no-runtime test must be compiled without RTTI or C++ exceptions.
#endif
#endif
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::fprintf(stderr, "shared state check failed at %d: %s\n", __LINE__, #__VA_ARGS__); \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct Tracked {
    int* destroyed;
    int value;
    Tracked(int& d, int v) : destroyed(&d), value(v) {}
    ~Tracked() {
        ++*destroyed;
    }
};
int main() {
    int destroyed = 0;
    ObjectRegistry objects;
    std::pmr::monotonic_buffer_resource storage;
    SharedState state(&storage);
    CHECK(!state.get("missing") && !state.erase("missing"));
    CHECK(!state.set("", Null{}));
    CHECK(!state.set("invalid", ObjectHandle{}));
    CHECK(!state.set("invalid", CallableHandle{}));
    CHECK(state.set("nil", Null{}) && state.get("nil") &&
          std::holds_alternative<Null>(*state.get("nil")));
    CHECK(state.set("text", std::pmr::string("hello world with a long string")));
    auto text = state.get("text", &storage);
    CHECK(text && std::get<std::pmr::string>(*text) == "hello world with a long string");
    CHECK(std::get<std::pmr::string>(*text).get_allocator().resource() == &storage);
    CHECK(state.set("number", Number{std::uint64_t{18446744073709551615ull},
                                     {NumericCategory::unsigned_integer, 64, {}}}));
    auto n = state.get("number");
    CHECK(n && convert<std::uint64_t>(*n).value == std::numeric_limits<std::uint64_t>::max());
    CHECK(std::get<Number>(*n).preference.width_bits == 64);
    auto handle = objects.make<Tracked>(destroyed, 12);
    const auto id = handle.id();
    CHECK(state.set("object", handle));
    handle = {};
    {
        auto outer = objects.execution();
        auto language_a = state.get("object");
        auto language_b = state.get("object");
        CHECK(language_a && language_b);
        CHECK(std::get<ObjectHandle>(*language_a).id() == id);
        CHECK(std::get<ObjectHandle>(*language_b).id() == id);
        std::get<ObjectHandle>(*language_a).get<Tracked>()->value = 19;
        CHECK(std::get<ObjectHandle>(*language_b).get<Tracked>()->value == 19);
        CHECK(state.erase("object"));
        language_a.reset();
        language_b.reset();
        CHECK(destroyed == 0);
    }
    CHECK(destroyed == 1);
    auto callable = make_callable([](std::span<const BoundaryValue>, std::pmr::memory_resource*) {
        return InvocationResult{
            BoundaryValue{true}, InvocationError::none, {}, ConversionError::none};
    });
    const auto callable_id = callable.id();
    CHECK(state.set("call", callable));
    callable = {};
    auto moved = state.take("call");
    CHECK(moved && !state.get("call"));
    CHECK(std::get<CallableHandle>(*moved).id() == callable_id);
    CHECK(std::get<bool>(*invoke_callable(std::get<CallableHandle>(*moved), {}).value));
    CHECK(!state.take("call"));
    CHECK(state.set("text", Null{}));
    CHECK(std::holds_alternative<Null>(*state.get("text")));
    CHECK(state.size() == 3);
    return 0;
}
