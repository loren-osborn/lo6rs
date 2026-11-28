#include "unknown_shared.hpp"
LO6RS_BEGIN_CLASS(split::Holder, "Split Holder")
LO6RS_PROPERTY(target, "Target", lo6rs::shared_object_type<split::Base>());
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS(split::Derived, "Split Derived")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X)                                                            \
    X(                                                                                             \
        fallback_allowed, int, bonus, "bonus", (), const, (), "Bonus",                             \
        { return lo6rs_self::bonus(); }, ::lo6rs::integer_type<int>())
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
LO6RS_BEGIN_CLASS(split::InheritedOnly, "Split Inherited Only")
LO6RS_END_CLASS()
