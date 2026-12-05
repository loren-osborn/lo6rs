#pragma once
// Real-engine harness and assertions; Node realm state is owned by the entry point.
#ifdef LO6RS_TEST_NODE
#include <lo6rs/node.hpp>
#else
#include <lo6rs/duktape.hpp>
#endif
#include <lo6rs/tree.hpp>
#include <lo6rs/bitfield.hpp>
#include <lo6rs/runtime_class.hpp>
#include <lo6rs/script_class_declarations.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::scripting;
#ifdef LO6RS_TEST_NODE
// All engines run the same tests in independent realms. The Node runner
// supplies a fresh context/evaluator pair for each adapter instance.
extern thread_local napi_env test_env;
extern thread_local napi_value realm_factory;
inline void node_check(napi_status status) {
    if (status != napi_ok)
        throw std::runtime_error("Node conformance harness operation failed");
}
class CTestEngine : public CNodeEngine {
    struct CRealm {
        napi_value global, evaluator;
    };
    static CRealm fresh() {
        napi_value global{}, pair{};
        node_check(napi_get_global(test_env, &global));
        node_check(napi_call_function(test_env, global, realm_factory, 0, nullptr, &pair));
        CRealm r{};
        node_check(napi_get_element(test_env, pair, 0, &r.global));
        node_check(napi_get_element(test_env, pair, 1, &r.evaluator));
        return r;
    }
    explicit CTestEngine(CRealm r) : CNodeEngine(test_env, r.global, r.evaluator) {}
    CTestEngine(CRealm r, CSession& s) : CNodeEngine(test_env, r.global, r.evaluator, s) {}

public:
    CTestEngine() : CTestEngine(fresh()) {}
    explicit CTestEngine(CSession& s) : CTestEngine(fresh(), s) {}
};
#else
using CTestEngine = CDuktapeEngine;
#endif

#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
