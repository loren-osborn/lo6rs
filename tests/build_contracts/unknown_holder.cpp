#include "unknown_shared.hpp"
LO6RS_BEGIN_CLASS_NAMED(split::CHolder, "split::Holder", "Split Holder")
LO6RS_PROPERTY_NAMED(m_pTarget, "target", "Target", lo6rs::shared_object_type<split::CBase>());
LO6RS_END_CLASS()

LO6RS_BEGIN_CLASS_NAMED(split::CDerived, "split::Derived", "Split Derived")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X)                                                            \
    X(                                                                                             \
        fallback_allowed, int, bonus, "bonus", (), const, (), "Bonus",                             \
        { return Lo6rsSelf::bonus(); }, ::lo6rs::integer_type<int>())
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
LO6RS_BEGIN_CLASS_NAMED(split::CInheritedOnly, "split::InheritedOnly", "Split Inherited Only")
LO6RS_END_CLASS()
