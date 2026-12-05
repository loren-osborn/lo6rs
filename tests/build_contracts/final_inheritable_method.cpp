#include <lo6rs/reflection.hpp>
struct CNative final : lo6rs::CObject {
    virtual int action() {
        return 1;
    }
    LO6RS_DECLARE_CLASS(CNative, lo6rs::CObject);
};
#define NATIVE_METHODS(X)                                                                          \
    X(                                                                                             \
        fallback_allowed, int, action, "action", (), , (), "Action",                               \
        { return Lo6rsSelf::action(); }, ::lo6rs::integer_type<int>())
LO6RS_DECLARE_INHERITABLE_METHODS(CNative, NATIVE_METHODS)
#undef NATIVE_METHODS
LO6RS_BEGIN_CLASS_NAMED(CNative, "Native", "Native")
LO6RS_END_CLASS()
