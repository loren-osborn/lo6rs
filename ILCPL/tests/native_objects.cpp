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
struct Point {
    int x;
    int y;
    Point(int a, int b) : x(a), y(b) {}
    int sum() const noexcept {
        return x + y;
    }
    void move(int n) {
        x += n;
    }
    void copy_from(const Point& other) {
        *this = other;
    }
    void output(int& result) const {
        result = sum();
    }
    Point shifted(int n) const {
        return Point(x + n, y);
    }
    int pointer_sum(const Point* other) const {
        return other ? other->sum() : -1;
    }
    int copy_sum(Point other) const {
        other.x++;
        return other.sum();
    }
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    void fail() {
        throw 7;
    }
#endif
};
static int result_int(const InvocationResult& result) {
    if (!result || !result.value)
        return -999;
    return static_cast<int>(std::get<std::int64_t>(std::get<Number>(*result.value).storage));
}
int main() {
    ObjectRegistry objects;
    CTypeCatalog types;
    const auto ctor = CConstructor::bind<Point, int, int>(types);
    const auto sum = CMethod::bind<&Point::sum>(types);
    const auto move = CMethod::bind<&Point::move>(types);
    const auto copy = CMethod::bind<&Point::copy_from>(types);
    const auto output = CMethod::bind<&Point::output>(types);
    const auto shifted = CMethod::bind<&Point::shifted>(types);
    CHECK(ctor.signature().return_type->id() == type_id<Point>());
    CHECK(sum.signature().is_noexcept && sum.receiver_type().id() == type_id<const Point>());
    CHECK(move.receiver_type().id() == type_id<Point>());
    CHECK(types.find(type_id<Point>()) && types.find(type_id<const Point&>()));
    std::array<BoundaryValue, 2> values{Number{std::int64_t{2}, {}}, Number{3.0L, {}}};
    CHECK(ctor.invoke(objects, std::span<const BoundaryValue>{values}.first(1)).error ==
          InvocationError::wrong_arity);
    auto invalid = values;
    invalid[1] = Null{};
    CHECK(ctor.invoke(objects, invalid).argument_index == 1);
    auto constructed = ctor.invoke(objects, values);
    CHECK(constructed && constructed.value);
    auto point = std::get<ObjectHandle>(*constructed.value);
    CHECK(point && point.get<Point>()->x == 2);
    CHECK(result_int(sum.invoke(objects, point, {})) == 5);
    auto read = point.as_const();
    CHECK(result_int(sum.invoke(objects, read, {})) == 5);
    CHECK(move.invoke(objects, read, {}).error == InvocationError::invalid_receiver);
    CHECK(sum.invoke(objects, objects.make<int>(7), {}).error == InvocationError::invalid_receiver);
    CHECK(sum.invoke(objects, {}, {}).error == InvocationError::invalid_receiver);
    CHECK(move.invoke(objects, point, std::array<BoundaryValue, 1>{Null{}}).argument_index == 0);
    CHECK(result_int(sum.invoke(objects, point, {})) == 5);
    const std::array<BoundaryValue, 1> increment{Number{std::int64_t{4}, {}}};
    CHECK(move.invoke(objects, point, increment));
    CHECK(result_int(sum.invoke(objects, point, {})) == 9);
    auto new_point = shifted.invoke(objects, point, increment);
    CHECK(new_point && std::get<ObjectHandle>(*new_point.value).id() != point.id());
    CHECK(std::get<ObjectHandle>(*new_point.value).get<Point>()->x == 10);
    auto other = objects.make<Point>(7, 8);
    CHECK(copy.invoke(objects, point, std::array<BoundaryValue, 1>{other.as_const()}));
    CHECK(result_int(sum.invoke(objects, point, {})) == 15);
    CHECK(copy.invoke(objects, point, increment).error == InvocationError::argument_conversion);
    auto cell = objects.make<int>(0);
    CHECK(output.invoke(objects, point, std::array<BoundaryValue, 1>{cell}));
    CHECK(*cell.get<int>() == 15);
    CHECK(!output.invoke(objects, point, std::array<BoundaryValue, 1>{cell.as_const()}));
    CHECK(!output.invoke(objects, point, increment));
    auto ptr = CMethod::bind<&Point::pointer_sum>(types);
    CHECK(result_int(ptr.invoke(objects, point, std::array<BoundaryValue, 1>{Null{}})) == -1);
    CHECK(result_int(ptr.invoke(objects, point, std::array<BoundaryValue, 1>{other.as_const()})) ==
          15);
    auto byvalue = CMethod::bind<&Point::copy_sum>(types);
    CHECK(result_int(byvalue.invoke(objects, point, std::array<BoundaryValue, 1>{other})) == 16);
    CHECK(other.get<Point>()->sum() == 15);
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    CHECK(CMethod::bind<&Point::fail>(types).invoke(objects, point, {}).error ==
          InvocationError::native_exception);
#endif
    return 0;
}
