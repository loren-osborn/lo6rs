#include <lo6rs/reflection/scalar_types.hpp>
#include <lo6rs/runtime_value.hpp>
#include <lo6rs/reflection/array.hpp>
#include <lo6rs/geometry.hpp>
#include <lo6rs/image.hpp>
#include <lo6rs/cstring.hpp>
#include <lo6rs/static_enum.hpp>
#include <lo6rs/bitfield.hpp>
#include <iostream>

// This program deliberately does not supply application_metadata_schema.
// Constructing and using independent native values must not register a class.
namespace {
template <class T>
concept Complete = requires { sizeof(T); };
static_assert(!Complete<lo6rs::CObject>);
static_assert(!Complete<lo6rs::CClassInfo>);
using namespace lo6rs;
void check(bool value) {
    if (!value)
        throw std::runtime_error("independent native value contract failed");
}
} // namespace
int main() try {
    auto type = integer_type<int>(1, 5, 3);
    CRuntimeValue value(type);
    check(value.get<int>() == 3);
    value.assign(5);
    try {
        value.assign(6);
        throw std::runtime_error("out-of-range assignment accepted");
    } catch (const std::out_of_range&) {
        check(value.get<int>() == 5);
    }
    for (auto format : serialization::formats()) {
        serialization::CContext context;
        std::stringstream bytes;
        type->write(bytes, value.address(), *format, context);
        CRuntimeValue decoded(type, type->readDefault(bytes, *format, context));
        check(decoded.get<int>() == 5);
    }
    CRuntimeValue array(array_type<int, 2>(type));
    check(array.get<std::array<int, 2>>() == std::array<int, 2>{3, 3});
    CRuntimeValue point(point_type(type));
    check(point.get<CPoint2<int>>() == CPoint2<int>{3, 3});
    std::cout << "independent value storage passed\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
