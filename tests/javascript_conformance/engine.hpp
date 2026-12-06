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
extern thread_local napi_env g_pTestEnv;
extern thread_local napi_value g_pRealmFactory;
inline void node_check(napi_status status) {
    if (status != napi_ok)
        throw std::runtime_error("Node conformance harness operation failed");
}
class CTestEngine : public CNodeEngine {
    struct CRealm {
        napi_value m_pGlobal, m_pEvaluator;
    };
    static CRealm fresh() {
        napi_value global_ptr{}, pair_ptr{};
        node_check(napi_get_global(g_pTestEnv, &global_ptr));
        node_check(napi_call_function(g_pTestEnv, global_ptr, g_pRealmFactory, 0, nullptr, &pair_ptr));
        CRealm r{};
        node_check(napi_get_element(g_pTestEnv, pair_ptr, 0, &r.m_pGlobal));
        node_check(napi_get_element(g_pTestEnv, pair_ptr, 1, &r.m_pEvaluator));
        return r;
    }
    explicit CTestEngine(CRealm r) : CNodeEngine(g_pTestEnv, r.m_pGlobal, r.m_pEvaluator) {}
    CTestEngine(CRealm r, CSession& s) : CNodeEngine(g_pTestEnv, r.m_pGlobal, r.m_pEvaluator, s) {}

public:
    CTestEngine() : CTestEngine(fresh()) {}
    explicit CTestEngine(CSession& s) : CTestEngine(fresh(), s) {}
};
#else
using CTestEngine = CDuktapeEngine;
#endif

#define LO6RS_TEST_CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                         \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                                             \
    } while (false)
