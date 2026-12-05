# Native member functions and construction

Native objects do not have to derive from a library base class. The application
explicitly registers the native constructor and member function signatures:

```cpp
struct Point {
    int x, y;
    Point(int a, int b) : x(a), y(b) {}
    int sum() const noexcept { return x + y; }
};

ilcpl::TypeCatalog types;
ilcpl::ObjectRegistry objects;
const auto construct = ilcpl::CConstructor::bind<Point, int, int>(types);
const auto sum = ilcpl::CMethod::bind<&Point::sum>(types);
const std::array<ilcpl::BoundaryValue, 2> args{
    ilcpl::Number{std::int64_t{2}, {}}, ilcpl::Number{3.0L, {}}};
const auto instance = construct.invoke(objects, args);
if (instance) {
    const auto& handle = std::get<ilcpl::ObjectHandle>(*instance.value);
    const auto result = sum.invoke(objects, handle, {});
    // result contains the native integer 5.
}
```

Member descriptors record the declared receiver type (including constness),
parameter/result types and `noexcept` information. An invalid, expired or
wrong-type receiver, or a mutable call on a const view, is rejected before
invocation. Arguments are validated before executing user code; errors retain
the argument index. Direct values use primitive and registered enum conversions; references and
pointers use exact native handle types or explicitly registered public base
conversions (see [object handles](object-handles.md)). Null is accepted for pointer arguments,
not reference arguments. Copyable by-value object arguments are copied only
when the selected call executes. Mutable primitive references can bind a
native cell, e.g. `objects.make<int>(0)`, without modifying the C++ signature.

Construction and by-value class returns produce independent owned handles.
Class returns must be move-constructible (a copy constructor accepting an
rvalue is sufficient). Void and direct primitive or registered enum results retain their B6
meaning. The invocation holds prepared handle arguments and the receiver
while user code executes and defers registry collection during that call.

Initial scope: ordinary unqualified and const member functions, including
`noexcept`; exact receiver and argument types plus registered base conversions.
Exact and qualification-only matches rank ahead of base conversions. Base
conversions prefer an otherwise equivalent non-const match for mutable handles;
more-specific base ranking remains later work. Qualified (nonvirtual) base
calls, rvalue references, explicit ownership transfer and
reference/pointer returns requiring lifetime annotations remain unsupported.
The free-function API supports direct primitives and registered enums, but not typed object arguments yet.
Constructor and member overload sets are covered by the subsequent member
lookup milestone. Native exceptions, when enabled, use the same structured
error contract as ordinary function calls.
