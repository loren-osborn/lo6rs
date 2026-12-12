#include <lo6rs/reflection.hpp>
struct CNative : lo6rs::CObject {
#if defined(REJECT_FINAL_METHOD)
    virtual int run() final {
        return 1;
    }
#elif defined(REJECT_BOOLEAN_POLICY) || defined(REJECT_INVALID_POLICY)
    virtual int run() = 0;
#elif defined(REJECT_REFERENCE_METHOD)
    virtual int& run() = 0;
#else
    virtual int run() = 0;
    virtual int other() = 0;
#endif
    LO6RS_DECLARE_CLASS(CNative, lo6rs::CObject);
};
#if defined(REJECT_BOOLEAN_POLICY)
#define LO6RS_TEST_NEGATIVE_METHODS(X)                                                             \
    X(true, int, run, "run", (), , (), "Run", { return 0; }, lo6rs::integer_type<int>())
#elif defined(REJECT_INVALID_POLICY)
#define LO6RS_TEST_NEGATIVE_METHODS(X)                                                             \
    X(unknown_policy, int, run, "run", (), , (), "Run", { return 0; }, lo6rs::integer_type<int>())
#elif defined(REJECT_REFERENCE_METHOD)
#define LO6RS_TEST_NEGATIVE_METHODS(X)                                                             \
    X(required, int&, run, "run", (), , (), "Run", { throw 1; }, lo6rs::integer_type<int>())
#else
#define LO6RS_TEST_NEGATIVE_METHODS(X)                                                             \
    X(required, int, run, "run", (), , (), "Run", { return 0; }, lo6rs::integer_type<int>())
#endif
#if defined(REJECT_INHERITABLE_POLICY)
LO6RS_DECLARE_INHERITABLE_METHODS(CNative, LO6RS_TEST_NEGATIVE_METHODS)
#else
LO6RS_BEGIN_CLASS_NAMED(CNative, "Native", "Native")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X) LO6RS_TEST_NEGATIVE_METHODS(X)
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
#endif
#undef LO6RS_TEST_NEGATIVE_METHODS
