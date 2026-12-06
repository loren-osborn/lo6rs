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
            std::fprintf(stderr, "enum invocation check failed at %d: %s\n", __LINE__,             \
                         #__VA_ARGS__);                                                            \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
enum class Behavior : unsigned { IDLE = 0, HUNTING = 8, FEEDING = 16 };
enum class Other : unsigned { FEEDING = 16 };
enum class Direction : int { REVERSE = -1, FORWARD = 1 };
enum class Conflicting : int { FIRST = 0, SECOND = 1 };
template <> struct ilcpl::CEnumTraits<Behavior> {
    static constexpr std::array MEMBERS{CEnumMember{Behavior::IDLE, "IDLE", "Idle"},
                                        CEnumMember{Behavior::HUNTING, "HUNTING", "Hunting"},
                                        CEnumMember{Behavior::FEEDING, "FEEDING", "Feeding"}};
};
template <> struct ilcpl::CEnumTraits<Direction> {
    static constexpr std::array MEMBERS{CEnumMember{Direction::REVERSE, "REVERSE", ""},
                                        CEnumMember{Direction::FORWARD, "FORWARD", "Forward"}};
};
template <> struct ilcpl::CEnumTraits<Conflicting> {
    static constexpr std::array MEMBERS{CEnumMember{Conflicting::FIRST, "FIRST", "Same"},
                                        CEnumMember{Conflicting::SECOND, "SECOND", "Same"}};
};
static_assert(!RegisteredEnum<Other>);
static Direction direction() {
    return Direction::REVERSE;
}
static Conflicting conflict() {
    return Conflicting::FIRST;
}
static unsigned g_calls = 0;
static Behavior echo(Behavior b) {
    ++g_calls;
    return b;
}
static Behavior invalid() {
    return static_cast<Behavior>(2);
}
static int integer(int) {
    return 7;
}
struct CCreature {
    Behavior m_behavior;
    explicit CCreature(Behavior b) : m_behavior(b) {}
    Behavior read() const {
        return m_behavior;
    }
    void write(Behavior b) {
        m_behavior = b;
    }
};
int main() {
    CTypeCatalog types;
    CObjectRegistry objects;
    const auto function = CFunction::bind<&echo>(types);
    ILCPL_TEST_CHECK(function.signature().m_pReturnType->id() == type_id<Behavior>());
    ILCPL_TEST_CHECK(types.find(type_id<Behavior>()));
    const std::array<BoundaryValue, 1> text{std::pmr::string("Feeding")};
    const auto result = function.invoke(text);
    ILCPL_TEST_CHECK(result && result.m_value && g_calls == 1);
    const auto* e_ptr = std::get_if<CEnumerationValue>(&*result.m_value);
    ILCPL_TEST_CHECK(e_ptr && e_ptr->m_type == type_id<Behavior>() &&
                     std::get<std::uint64_t>(e_ptr->m_value) == 16);
    ILCPL_TEST_CHECK(e_ptr->m_name == "Feeding");
    ILCPL_TEST_CHECK(function.invoke(std::array<BoundaryValue, 1>{std::pmr::string("FEEDING")}));
    ILCPL_TEST_CHECK(function.invoke(std::array<BoundaryValue, 1>{CNumber{std::int64_t{16}, {}}}));
    ILCPL_TEST_CHECK(!function.invoke(std::array<BoundaryValue, 1>{CNumber{std::int64_t{2}, {}}}));
    ILCPL_TEST_CHECK(!function.invoke(std::array<BoundaryValue, 1>{CNumber{16.001L, {}}}));
    ILCPL_TEST_CHECK(!function.invoke(
        std::array<BoundaryValue, 1>{CEnumerationValue{type_id<Other>(), std::uint64_t{16}}}));
    ILCPL_TEST_CHECK(g_calls == 3);
    const auto signed_result = CFunction::bind<&direction>(types).invoke({});
    ILCPL_TEST_CHECK(signed_result && signed_result.m_value);
    const auto& signed_enum = std::get<CEnumerationValue>(*signed_result.m_value);
    ILCPL_TEST_CHECK(std::get<std::int64_t>(signed_enum.m_value) == -1 &&
                     signed_enum.m_name == "REVERSE");
    ILCPL_TEST_CHECK(convert<Direction>(*signed_result.m_value).m_value == Direction::REVERSE);
    ILCPL_TEST_CHECK(!convert<Conflicting>(std::pmr::string("Same")));
    ILCPL_TEST_CHECK(CFunction::bind<&conflict>(types).invoke({}).m_error ==
                     InvocationError::RETURN_CONVERSION);
    ILCPL_TEST_CHECK(CFunction::bind<&invalid>(types).invoke({}).m_error ==
                     InvocationError::RETURN_CONVERSION);
    const std::array<COverloadCandidate, 2> candidates{
        {{function}, {CFunction::bind<&integer>(types)}}};
    ILCPL_TEST_CHECK(
        invoke_overload(candidates, std::array<BoundaryValue, 1>{*result.m_value}).m_invocation);
    ILCPL_TEST_CHECK(g_calls == 4);
    ILCPL_TEST_CHECK(
        invoke_overload(candidates, std::array<BoundaryValue, 1>{CNumber{std::int64_t{16}, {}}})
            .m_invocation);
    ILCPL_TEST_CHECK(g_calls == 4);
    const auto constructed = CConstructor::bind<CCreature, Behavior>(types).invoke(objects, text);
    ILCPL_TEST_CHECK(constructed && constructed.m_value);
    const auto handle = std::get<CObjectHandle>(*constructed.m_value);
    ILCPL_TEST_CHECK(handle.get<CCreature>()->m_behavior == Behavior::FEEDING);
    ILCPL_TEST_CHECK(CMethod::bind<&CCreature::write>(types).invoke(
        objects, handle, std::array<BoundaryValue, 1>{std::pmr::string("Idle")}));
    auto read = CMethod::bind<&CCreature::read>(types).invoke(objects, handle, {});
    ILCPL_TEST_CHECK(read && std::get<CEnumerationValue>(*read.m_value).m_name == "Idle");
    ILCPL_TEST_CHECK(!CMethod::bind<&CCreature::write>(types).invoke(
        objects, handle, std::array<BoundaryValue, 1>{CNumber{std::int64_t{2}, {}}}));
    ILCPL_TEST_CHECK(handle.get<CCreature>()->m_behavior == Behavior::IDLE);
    handle.get<CCreature>()->m_behavior = static_cast<Behavior>(2);
    ILCPL_TEST_CHECK(CMethod::bind<&CCreature::read>(types).invoke(objects, handle, {}).m_error ==
                     InvocationError::RETURN_CONVERSION);
    auto callable =
        make_callable([](std::span<const BoundaryValue> args, std::pmr::memory_resource*) {
            if (args.size() != 1 || !std::holds_alternative<CEnumerationValue>(args[0]))
                return CInvocationResult{
                    {}, InvocationError::SCRIPT_EXCEPTION, {}, ConversionError::NONE};
            return CInvocationResult{BoundaryValue{std::pmr::string("Hunting")},
                                     InvocationError::NONE,
                                     {},
                                     ConversionError::NONE};
        });
    auto reverse =
        CScriptFunction<Behavior(Behavior)>::bind(types, callable).invoke(Behavior::IDLE);
    ILCPL_TEST_CHECK(reverse && reverse.m_value == Behavior::HUNTING);
    ILCPL_TEST_CHECK(CScriptFunction<Behavior(Behavior)>::bind(types, callable)
                         .invoke(static_cast<Behavior>(2))
                         .m_error == InvocationError::ARGUMENT_CONVERSION);
    auto bad = make_callable([](std::span<const BoundaryValue>, std::pmr::memory_resource*) {
        return CInvocationResult{BoundaryValue{std::pmr::string("Unknown")},
                                 InvocationError::NONE,
                                 {},
                                 ConversionError::NONE};
    });
    ILCPL_TEST_CHECK(CScriptFunction<Behavior()>::bind(types, bad).invoke().m_error ==
                     InvocationError::RETURN_CONVERSION);
    return 0;
}
