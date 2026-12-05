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
            std::fprintf(stderr, "enum invocation check failed at %d: %s\n", __LINE__,             \
                         #__VA_ARGS__);                                                            \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
enum class Behavior : unsigned { idle = 0, hunting = 8, feeding = 16 };
enum class Other : unsigned { feeding = 16 };
enum class Direction : int { reverse = -1, forward = 1 };
enum class Conflicting : int { first = 0, second = 1 };
template <> struct ilcpl::EnumTraits<Behavior> {
    static constexpr std::array members{EnumMember{Behavior::idle, "IDLE", "Idle"},
                                        EnumMember{Behavior::hunting, "HUNTING", "Hunting"},
                                        EnumMember{Behavior::feeding, "FEEDING", "Feeding"}};
};
template <> struct ilcpl::EnumTraits<Direction> {
    static constexpr std::array members{EnumMember{Direction::reverse, "REVERSE", ""},
                                        EnumMember{Direction::forward, "FORWARD", "Forward"}};
};
template <> struct ilcpl::EnumTraits<Conflicting> {
    static constexpr std::array members{EnumMember{Conflicting::first, "FIRST", "Same"},
                                        EnumMember{Conflicting::second, "SECOND", "Same"}};
};
static_assert(!RegisteredEnum<Other>);
static Direction direction() {
    return Direction::reverse;
}
static Conflicting conflict() {
    return Conflicting::first;
}
static unsigned calls = 0;
static Behavior echo(Behavior b) {
    ++calls;
    return b;
}
static Behavior invalid() {
    return static_cast<Behavior>(2);
}
static int integer(int) {
    return 7;
}
struct Creature {
    Behavior behavior;
    explicit Creature(Behavior b) : behavior(b) {}
    Behavior read() const {
        return behavior;
    }
    void write(Behavior b) {
        behavior = b;
    }
};
int main() {
    CTypeCatalog types;
    ObjectRegistry objects;
    const auto function = CFunction::bind<&echo>(types);
    CHECK(function.signature().return_type->id() == type_id<Behavior>());
    CHECK(types.find(type_id<Behavior>()));
    const std::array<BoundaryValue, 1> text{std::pmr::string("Feeding")};
    const auto result = function.invoke(text);
    CHECK(result && result.value && calls == 1);
    const auto* e = std::get_if<EnumerationValue>(&*result.value);
    CHECK(e && e->type == type_id<Behavior>() && std::get<std::uint64_t>(e->value) == 16);
    CHECK(e->name == "Feeding");
    CHECK(function.invoke(std::array<BoundaryValue, 1>{std::pmr::string("FEEDING")}));
    CHECK(function.invoke(std::array<BoundaryValue, 1>{Number{std::int64_t{16}, {}}}));
    CHECK(!function.invoke(std::array<BoundaryValue, 1>{Number{std::int64_t{2}, {}}}));
    CHECK(!function.invoke(std::array<BoundaryValue, 1>{Number{16.001L, {}}}));
    CHECK(!function.invoke(
        std::array<BoundaryValue, 1>{EnumerationValue{type_id<Other>(), std::uint64_t{16}}}));
    CHECK(calls == 3);
    const auto signed_result = CFunction::bind<&direction>(types).invoke({});
    CHECK(signed_result && signed_result.value);
    const auto& signed_enum = std::get<EnumerationValue>(*signed_result.value);
    CHECK(std::get<std::int64_t>(signed_enum.value) == -1 && signed_enum.name == "REVERSE");
    CHECK(convert<Direction>(*signed_result.value).value == Direction::reverse);
    CHECK(!convert<Conflicting>(std::pmr::string("Same")));
    CHECK(CFunction::bind<&conflict>(types).invoke({}).error == InvocationError::return_conversion);
    CHECK(CFunction::bind<&invalid>(types).invoke({}).error == InvocationError::return_conversion);
    const std::array<OverloadCandidate, 2> candidates{
        {{function}, {CFunction::bind<&integer>(types)}}};
    CHECK(invoke_overload(candidates, std::array<BoundaryValue, 1>{*result.value}).invocation);
    CHECK(calls == 4);
    CHECK(invoke_overload(candidates, std::array<BoundaryValue, 1>{Number{std::int64_t{16}, {}}})
              .invocation);
    CHECK(calls == 4);
    const auto constructed = CConstructor::bind<Creature, Behavior>(types).invoke(objects, text);
    CHECK(constructed && constructed.value);
    const auto handle = std::get<ObjectHandle>(*constructed.value);
    CHECK(handle.get<Creature>()->behavior == Behavior::feeding);
    CHECK(CMethod::bind<&Creature::write>(types).invoke(
        objects, handle, std::array<BoundaryValue, 1>{std::pmr::string("Idle")}));
    auto read = CMethod::bind<&Creature::read>(types).invoke(objects, handle, {});
    CHECK(read && std::get<EnumerationValue>(*read.value).name == "Idle");
    CHECK(!CMethod::bind<&Creature::write>(types).invoke(
        objects, handle, std::array<BoundaryValue, 1>{Number{std::int64_t{2}, {}}}));
    CHECK(handle.get<Creature>()->behavior == Behavior::idle);
    handle.get<Creature>()->behavior = static_cast<Behavior>(2);
    CHECK(CMethod::bind<&Creature::read>(types).invoke(objects, handle, {}).error ==
          InvocationError::return_conversion);
    auto callable =
        make_callable([](std::span<const BoundaryValue> args, std::pmr::memory_resource*) {
            if (args.size() != 1 || !std::holds_alternative<EnumerationValue>(args[0]))
                return InvocationResult{
                    {}, InvocationError::script_exception, {}, ConversionError::none};
            return InvocationResult{BoundaryValue{std::pmr::string("Hunting")},
                                    InvocationError::none,
                                    {},
                                    ConversionError::none};
        });
    auto reverse = ScriptFunction<Behavior(Behavior)>::bind(types, callable).invoke(Behavior::idle);
    CHECK(reverse && reverse.value == Behavior::hunting);
    CHECK(ScriptFunction<Behavior(Behavior)>::bind(types, callable)
              .invoke(static_cast<Behavior>(2))
              .error == InvocationError::argument_conversion);
    auto bad = make_callable([](std::span<const BoundaryValue>, std::pmr::memory_resource*) {
        return InvocationResult{BoundaryValue{std::pmr::string("Unknown")},
                                InvocationError::none,
                                {},
                                ConversionError::none};
    });
    CHECK(ScriptFunction<Behavior()>::bind(types, bad).invoke().error ==
          InvocationError::return_conversion);
    return 0;
}
