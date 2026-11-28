#include <lo6rs/reflection.hpp>
struct Native final : lo6rs::CObject {
    virtual int action() {
        return 1;
    }
    LO6RS_DECLARE_CLASS(Native, lo6rs::CObject);
};
#define NATIVE_METHODS(X)                                                                          \
    X(                                                                                             \
        fallback_allowed, int, action, "action", (), , (), "Action",                               \
        { return lo6rs_self::action(); }, ::lo6rs::integer_type<int>())
LO6RS_DECLARE_INHERITABLE_METHODS(Native, NATIVE_METHODS)
#undef NATIVE_METHODS
LO6RS_BEGIN_CLASS(Native, "Native")
LO6RS_END_CLASS()
