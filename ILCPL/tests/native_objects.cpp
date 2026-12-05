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
            std::fprintf(stderr, "native object check failed at %d: %s\n", __LINE__,               \
                         #__VA_ARGS__);                                                            \
            return 1;                                                                              \
        }                                                                                          \
    } while (false)
using namespace ilcpl;
struct CPoint {
    int x;
    int y;
    CPoint(int a, int b) : x(a), y(b) {}
    int sum() const noexcept {
        return x + y;
    }
    void move(int n) {
        x += n;
    }
    void copy_from(const CPoint& other) {
        *this = other;
    }
    void output(int& result) const {
        result = sum();
    }
    CPoint shifted(int n) const {
        return CPoint(x + n, y);
    }
    int pointer_sum(const CPoint* pOther) const {
        return pOther ? pOther->sum() : -1;
    }
    int copy_sum(CPoint other) const {
        other.x++;
        return other.sum();
    }
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    void fail() {
        throw 7;
    }
#endif
};
static int result_int(const CInvocationResult& result) {
    if (!result || !result.m_value)
        return -999;
    return static_cast<int>(std::get<std::int64_t>(std::get<CNumber>(*result.m_value).m_storage));
}
int main() {
    CObjectRegistry objects;
    CTypeCatalog types;
    const auto ctor = CConstructor::bind<CPoint, int, int>(types);
    const auto sum = CMethod::bind<&CPoint::sum>(types);
    const auto move = CMethod::bind<&CPoint::move>(types);
    const auto copy = CMethod::bind<&CPoint::copy_from>(types);
    const auto output = CMethod::bind<&CPoint::output>(types);
    const auto shifted = CMethod::bind<&CPoint::shifted>(types);
    CHECK(ctor.signature().m_pReturnType->id() == type_id<CPoint>());
    CHECK(sum.signature().m_isNoexcept && sum.receiverType().id() == type_id<const CPoint>());
    CHECK(move.receiverType().id() == type_id<CPoint>());
    CHECK(types.find(type_id<CPoint>()) && types.find(type_id<const CPoint&>()));
    std::array<BoundaryValue, 2> values{CNumber{std::int64_t{2}, {}}, CNumber{3.0L, {}}};
    CHECK(ctor.invoke(objects, std::span<const BoundaryValue>{values}.first(1)).m_error ==
          InvocationError::WRONG_ARITY);
    auto invalid = values;
    invalid[1] = CNull{};
    CHECK(ctor.invoke(objects, invalid).m_argumentIndex == 1);
    auto constructed = ctor.invoke(objects, values);
    CHECK(constructed && constructed.m_value);
    auto point = std::get<CObjectHandle>(*constructed.m_value);
    CHECK(point && point.get<CPoint>()->x == 2);
    CHECK(result_int(sum.invoke(objects, point, {})) == 5);
    auto read = point.asConst();
    CHECK(result_int(sum.invoke(objects, read, {})) == 5);
    CHECK(move.invoke(objects, read, {}).m_error == InvocationError::INVALID_RECEIVER);
    CHECK(sum.invoke(objects, objects.make<int>(7), {}).m_error == InvocationError::INVALID_RECEIVER);
    CHECK(sum.invoke(objects, {}, {}).m_error == InvocationError::INVALID_RECEIVER);
    CHECK(move.invoke(objects, point, std::array<BoundaryValue, 1>{CNull{}}).m_argumentIndex == 0);
    CHECK(result_int(sum.invoke(objects, point, {})) == 5);
    const std::array<BoundaryValue, 1> increment{CNumber{std::int64_t{4}, {}}};
    CHECK(move.invoke(objects, point, increment));
    CHECK(result_int(sum.invoke(objects, point, {})) == 9);
    auto new_point = shifted.invoke(objects, point, increment);
    CHECK(new_point && std::get<CObjectHandle>(*new_point.m_value).id() != point.id());
    CHECK(std::get<CObjectHandle>(*new_point.m_value).get<CPoint>()->x == 10);
    auto other = objects.make<CPoint>(7, 8);
    CHECK(copy.invoke(objects, point, std::array<BoundaryValue, 1>{other.asConst()}));
    CHECK(result_int(sum.invoke(objects, point, {})) == 15);
    CHECK(copy.invoke(objects, point, increment).m_error == InvocationError::ARGUMENT_CONVERSION);
    auto cell = objects.make<int>(0);
    CHECK(output.invoke(objects, point, std::array<BoundaryValue, 1>{cell}));
    CHECK(*cell.get<int>() == 15);
    CHECK(!output.invoke(objects, point, std::array<BoundaryValue, 1>{cell.asConst()}));
    CHECK(!output.invoke(objects, point, increment));
    auto ptr = CMethod::bind<&CPoint::pointer_sum>(types);
    CHECK(result_int(ptr.invoke(objects, point, std::array<BoundaryValue, 1>{CNull{}})) == -1);
    CHECK(result_int(ptr.invoke(objects, point, std::array<BoundaryValue, 1>{other.asConst()})) ==
          15);
    auto byvalue = CMethod::bind<&CPoint::copy_sum>(types);
    CHECK(result_int(byvalue.invoke(objects, point, std::array<BoundaryValue, 1>{other})) == 16);
    CHECK(other.get<CPoint>()->sum() == 15);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    CHECK(CMethod::bind<&CPoint::fail>(types).invoke(objects, point, {}).m_error ==
          InvocationError::NATIVE_EXCEPTION);
#endif
    return 0;
}
