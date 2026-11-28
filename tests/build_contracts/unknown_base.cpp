#include "unknown_shared.hpp"
LO6RS_BEGIN_CLASS(split::Base, "Split Base")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X) \
    X(lo6rs::RuntimeOverride::required, int, action, "action", (), , (), "Action", { return -1; }, ::lo6rs::integer_type<int>())
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
