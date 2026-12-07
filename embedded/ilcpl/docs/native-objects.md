# Native member functions and construction

Native objects do not have to derive from a library base class. The application
explicitly registers the native constructor and member function signatures:

```cpp
struct CPoint {
    int m_x, m_y;
    CPoint(int a, int b) : m_x(a), m_y(b) {}
    int sum() const noexcept { return m_x + m_y; }
};

ilcpl::CTypeCatalog types;
ilcpl::CObjectRegistry objects;
const auto construct = ilcpl::CConstructor::bind<CPoint, int, int>(types);
const auto sum = ilcpl::CMethod::bind<&CPoint::sum>(types);
const std::array<ilcpl::BoundaryValue, 2> args{
    ilcpl::CNumber{std::int64_t{2}, {}}, ilcpl::CNumber{3.0L, {}}};
const auto instance = construct.invoke(objects, args);
if (instance) {
    const auto& handle = std::get<ilcpl::CObjectHandle>(*instance.m_value);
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
calls and rvalue references remain unsupported. Ordinary free and member
functions may return `std::unique_ptr<T>` with a default deleter. The result
adopts the pointee into an exclusive handle (a null pointer becomes `CNull`),
not a handle to the smart-pointer wrapper itself. This supports noncopyable,
nonmovable pointees. See the [ownership transfer contract](object-handles.md#exclusive-ownership-transfer).
Free and member functions can also return `std::shared_ptr<T>` (including
`std::shared_ptr<const T>`). These expose the pointee with shared ownership,
not the smart-pointer wrapper. A null result becomes `CNull`. A repeated
return of the same exact pointee and control block preserves its handle
identity. A const result grants only read-only access. A non-null pointer
without an owning control block, or a conflicting registry ownership
contract, produces `invalid_return_lifetime`. The native callable may have
already run. The originating application must ensure any aliased pointee
remains valid for the lifetime of its control block. Array, volatile and
void shared-pointer returns are unsupported.

## Shared ownership arguments

By-value `std::shared_ptr<T>` and `std::shared_ptr<const T>` parameters are
supported for free functions, methods and constructors. They accept live
shared handles (including registered public base conversions) or null. The
native pointer aliases the original control block, so it may safely outlive
the invocation and registry. Const views cannot grant mutable access. Exact
types outrank registered base conversions; mutable access outranks an otherwise
equivalent const conversion. Owned, exclusive, borrowed and dependent handles
are not silently promoted to shared ownership. Overloads with equal conversion
ranks (such as raw and shared pointer parameters of the same pointee type)
remain ambiguous. Smart-pointer reference parameters and implicit consumption
of native unique-pointer arguments remain deferred.

## Non-owning native results

Register a reference or pointer result with a compile-time lifetime policy:

```cpp
const auto child = ilcpl::CMethod::bind<&CParent::child,
    ilcpl::ReturnLifetime::RECEIVER>(types);
const auto lookup = ilcpl::CFunction::bind<&lookup_object,
    ilcpl::ReturnLifetime::REGISTERED_OBJECT>(types);
```

`registered_object` works for free or member functions and requires an already
registered exact native type/address in the supplied registry. It preserves
that object's identity and ownership. A mutable result requires an entry
previously exposed with mutable access. A non-null result without a matching
live entry produces `invalid_return_lifetime`; native code may already have
executed. Null pointers return the neutral null value.

`receiver` is available for member functions only. It requires the receiver to
belong to the supplied registry before the call. It creates a dependent view
retaining its receiver, or reuses the receiver's identity for an exact self
reference. The application promises that the returned subobject remains valid
for as long as the receiver is alive; use a different contract for unstable
storage (such as elements of reallocatable containers). The library cannot
infer arbitrary C++ subobject lifetimes. Const receivers and const results
produce read-only views. Borrowed receiver invalidation also invalidates its
dependent handles. Separately registered ownership and different anchors
cannot silently merge. Neither policy transfers ownership.
The [free-function API](native-functions.md) uses the same typed argument and ranking machinery.
Constructor and member overload sets are covered by the subsequent member
lookup milestone. Native exceptions, when enabled, use the same structured
error contract as ordinary function calls.
