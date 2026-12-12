#pragma once
#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/reflection/object_references.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
namespace split {
struct CBase : lo6rs::CObject {
    virtual int action() = 0;
    virtual int baseline() const {
        return 3;
    }
    LO6RS_DECLARE_CLASS(CBase, lo6rs::CObject);
};
struct CDerived : CBase {
    virtual int bonus() const {
        return 5;
    }
    int baseline() const override {
        return 8;
    }
    LO6RS_DECLARE_CLASS(CDerived, CBase);
};
struct CInheritedOnly : CBase {
    LO6RS_DECLARE_CLASS(CInheritedOnly, CBase);
};
struct CHolder : lo6rs::CObject {
    std::shared_ptr<CBase> m_pTarget;
    LO6RS_DECLARE_CLASS(CHolder, lo6rs::CObject);
};
} // namespace split

// The native signature list is declared once in a shared header, so derived
// definitions in other translation units need not repeat the inherited list.
#define LO6RS_TEST_SPLIT_BASE_METHODS(X)                                                           \
    X(                                                                                             \
        required, int, action, "action", (), , (), "Action", { return -1; },                       \
        ::lo6rs::integer_type<int>())                                                              \
    X(                                                                                             \
        fallback_allowed, int, baseline, "baseline", (), const, (), "Baseline",                    \
        { return Lo6rsSelf::baseline(); }, ::lo6rs::integer_type<int>())
LO6RS_DECLARE_INHERITABLE_METHODS(split::CBase, LO6RS_TEST_SPLIT_BASE_METHODS)
#undef LO6RS_TEST_SPLIT_BASE_METHODS
