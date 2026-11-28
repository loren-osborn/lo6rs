#pragma once
#include <lo6rs/graph.hpp>
namespace split {
struct Base : lo6rs::CObject {
    virtual int action() = 0;
    virtual int baseline() const {
        return 3;
    }
    LO6RS_DECLARE_CLASS(Base, lo6rs::CObject);
};
struct Derived : Base {
    virtual int bonus() const {
        return 5;
    }
    int baseline() const override {
        return 8;
    }
    LO6RS_DECLARE_CLASS(Derived, Base);
};
struct InheritedOnly : Base {
    LO6RS_DECLARE_CLASS(InheritedOnly, Base);
};
struct Holder : lo6rs::CObject {
    std::shared_ptr<Base> target;
    LO6RS_DECLARE_CLASS(Holder, lo6rs::CObject);
};
} // namespace split

// The native signature list is declared once in a shared header, so derived
// definitions in other translation units need not repeat the inherited list.
#define SPLIT_BASE_METHODS(X)                                                                      \
    X(                                                                                             \
        required, int, action, "action", (), , (), "Action", { return -1; },                       \
        ::lo6rs::integer_type<int>())                                                              \
    X(                                                                                             \
        fallback_allowed, int, baseline, "baseline", (), const, (), "Baseline",                    \
        { return lo6rs_self::baseline(); }, ::lo6rs::integer_type<int>())
LO6RS_DECLARE_INHERITABLE_METHODS(split::Base, SPLIT_BASE_METHODS)
#undef SPLIT_BASE_METHODS
