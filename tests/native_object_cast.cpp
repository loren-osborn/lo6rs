#include <lo6rs/reflection/object_base.hpp>
#include <cstdlib>
#include <type_traits>

LO6RS_DEFINE_DEFAULT_ALLOCATOR()

using namespace lo6rs;
detail::CNativeClassId peer_object_identity() noexcept;
const CObject* peer_object_cast(const CObject*) noexcept;

namespace {
void check(bool ok) {
    if (!ok)
        std::abort();
}
// No descriptor registry or format configuration is required by a native cast.
struct CBase : CObject {
    const CClassInfo& GetClassInfo() const override {
        std::abort();
    }
    LO6RS_DECLARE_NATIVE_CAST(CBase, CObject);
};
struct CLeading {
    virtual ~CLeading() = default;
    int m_marker = 7;
};
struct CDerived : CLeading, CBase {
    int m_value = 42;
    LO6RS_DECLARE_NATIVE_CAST(CDerived, CBase);
};
struct COther : CBase {
    LO6RS_DECLARE_NATIVE_CAST(COther, CBase);
};
struct CUndeclared : CDerived {};
struct CVirtual : virtual CObject {
    const CClassInfo& GetClassInfo() const override {
        std::abort();
    }
    LO6RS_DECLARE_NATIVE_CAST(CVirtual, CObject);
};
static_assert(std::same_as<decltype(object_cast<CDerived>(static_cast<const CObject*>(nullptr))),
                           const CDerived*>);
static_assert(std::same_as<decltype(object_cast<const CDerived>(static_cast<CObject*>(nullptr))),
                           const CDerived*>);
static_assert(noexcept(object_cast<CDerived>(nullptr)));
template <class T>
concept HasExactIdentity =
    requires(const CObject& object) { detail::has_exact_native_class<T>(object); };
static_assert(!HasExactIdentity<CUndeclared>);
} // namespace
int main() {
    CDerived object;
    CObject* ptr = &object;
    check(peer_object_identity() == detail::native_class_id<CObject>());
    check(peer_object_identity() != detail::native_class_id<CBase>());
    check(peer_object_cast(ptr) == ptr);
    check(object_cast<CDerived>(ptr) == &object);
    check(object_cast<CBase>(ptr) == static_cast<CBase*>(&object));
    check(object_cast<CObject>(ptr) == ptr);
    check(object_cast<COther>(ptr) == nullptr);
    check(object_cast<CDerived>(nullptr) == nullptr);
    const CObject* const_ptr = ptr;
    check(object_cast<CDerived>(const_ptr) == &object);
    CBase base;
    check(detail::has_exact_native_class<CBase>(base));
    check(detail::has_exact_native_class<CDerived>(object));
    check(!detail::has_exact_native_class<CBase>(object));
    check(!detail::has_exact_native_class<COther>(object));
    CUndeclared undeclared;
    check(detail::has_exact_native_class<CDerived>(undeclared) == !bool(LO6RS_HAS_RTTI));
    check(object_cast<CDerived>(&undeclared) == &undeclared);
    check(object_cast<CUndeclared>(&undeclared) == nullptr);
#if LO6RS_HAS_RTTI
    // The declared chain is not a promise to expose undeclared subclasses.
    check(dynamic_cast<CUndeclared*>(static_cast<CObject*>(&undeclared)) == &undeclared);
    check(dynamic_cast<CDerived*>(ptr) == object_cast<CDerived>(ptr));
    check(dynamic_cast<COther*>(ptr) == object_cast<COther>(ptr));
#endif
    CVirtual virtual_base;
    check(object_cast<CVirtual>(&virtual_base) == &virtual_base);
    check(detail::has_exact_native_class<CVirtual>(virtual_base));
    auto owner_ptr = std::make_shared<CDerived>();
    std::shared_ptr<CObject> base_ptr = owner_ptr;
    auto next_ptr = shared_object_cast<CDerived>(base_ptr);
    check(next_ptr.get() == owner_ptr.get() && !next_ptr.owner_before(owner_ptr) &&
          !owner_ptr.owner_before(next_ptr));
    const auto before = base_ptr.use_count();
    check(!shared_object_cast<COther>(base_ptr) && base_ptr.use_count() == before);
    std::shared_ptr<const CObject> const_owner_ptr = base_ptr;
    auto const_next_ptr = shared_object_cast<CDerived>(const_owner_ptr);
    static_assert(std::same_as<decltype(const_next_ptr), std::shared_ptr<const CDerived>>);
    check(const_next_ptr.get() == owner_ptr.get());
    std::shared_ptr<CObject> null_ptr(base_ptr, nullptr);
    check(!shared_object_cast<CDerived>(null_ptr) &&
          shared_object_cast<CDerived>(null_ptr).use_count() == 0);
}
