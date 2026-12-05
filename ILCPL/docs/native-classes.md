# Native class interfaces

`CClass::bind<T>` associates a supplied name and explicit member metadata with
one exact native class. The class is not a serialization type; there is no
CObject or CType dependency. The descriptor borrows the supplied names, arrays
of methods/properties/constructors, overload arrays and trailing default values.
Keep them alive and immutable for the descriptor and all uses of it.

`CNamedMethod` groups one or more `CMethodCandidate` descriptors under a single
name. A binding enumerates `methods()` once per group and may inspect the
candidate signatures separately. `CNamedProperty` describes a getter and an
optional setter. The getter takes no arguments and returns a value; the setter
is a mutable member taking one argument and returning void. Property names
cannot conflict with method names. The class interface rejects empty names,
empty overload sets, mismatched receiver types or invalid property signatures.

`class` is a reserved read-only metadata name for bindings without a native
class query. `read(objects, handle, "class")` yields the supplied class name;
`type()` provides the actual native type identity and `name()` the descriptor
name. Bindings with class reflection can expose that descriptor instead.
`write` rejects reserved/read-only members; unknown member names and invalid
receivers return structured errors. Bindings should enumerate the fallback
`class` metadata alongside exposed properties where appropriate.

`resolve_method` and `resolve_constructor` reuse the Phase B resolver.
Receiver conversion participates in the per-argument comparison: mutable
receivers prefer an otherwise equal mutable overload, and const receivers
cannot call nonconst methods. Defaults are checked but never break ties.
Only the unique winning method or constructor executes. The low-level
`invoke_method` and `invoke_constructor` APIs return both the resolution report
and invocation result, whereas `CClass` convenience operations return the
invocation result alone. All names are matched exactly.

Inherited members may now be exposed explicitly. For a derived class `T`,
use `CClass::bind<T, Base1, Base2>(...)` and include the desired inherited
method/property descriptors in the supplied member arrays. Also register each
base relationship on the object registry with `registerBase<T, Base1>()`,
etc. A class descriptor still matches the exact exposed native type; it may
invoke the registered base members on that type's handles. No implicit merge
of inherited overload sets or C++ name lookup/hiding is attempted. This lets
the application choose the visible interface without changing proxy identity
or losing constness. Native virtual member calls retain normal C++ virtual
dispatch; explicitly qualified nonvirtual base invocation is not supplied.
Native constructors are exposed explicitly, not inferred from the type.
