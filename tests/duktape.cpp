#include "javascript_conformance/fixture.hpp"

#ifdef LO6RS_TEST_NODE
thread_local napi_env g_pTestEnv;
thread_local napi_value g_pRealmFactory;
#endif

static int run_conformance() {
    try {
        host_callable_state();
        retained_callable_lifetime();
        promoted_fields();
        native_properties();
        runtime_script_dispatch();
        script_class_declarations();
#if defined(LO6RS_TEST_NODE) || defined(LO6RS_TEST_SHARED_DUKTAPE) || defined(LO6RS_TEST_SHARED_LUA)
        shared_engine_calls();
#endif
        std::cout << "JavaScript adapter conformance: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
#ifdef LO6RS_TEST_NODE
static void node_realm_lifetime() {
    napi_value global_ptr{}, pair_ptr{}, realm_ptr{}, evaluator_ptr{};
    node_check(napi_get_global(g_pTestEnv, &global_ptr));
    node_check(napi_call_function(g_pTestEnv, global_ptr, g_pRealmFactory, 0, nullptr, &pair_ptr));
    node_check(napi_get_element(g_pTestEnv, pair_ptr, 0, &realm_ptr));
    node_check(napi_get_element(g_pTestEnv, pair_ptr, 1, &evaluator_ptr));
    CSession::Callable saved;
    {
        CNodeEngine engine(g_pTestEnv, realm_ptr, evaluator_ptr);
        LO6RS_TEST_THROWS(CNodeEngine(g_pTestEnv, realm_ptr, evaluator_ptr));
        engine.bindHostCallable("sample", [](const Array&) -> CValue { return 9.0; });
        LO6RS_TEST_CHECK(std::get<double>(engine.evaluate("lo6rsHost.call('sample')")) == 9);
        engine.evaluate("var held=function(){return 19;}; void 0;");
        saved = engine.retainGlobalCallable("held");
        LO6RS_TEST_CHECK(std::get<double>(saved({})) == 19);
        LO6RS_TEST_CHECK(
            std::get<double>(engine.evaluate("__lo6rs_call_retained(1,['array',[]])[1]")) == 19);
    }
    LO6RS_TEST_THROWS(saved({}));
    auto reject = [&](const char* source_ptr) {
        napi_value text_ptr{}, result_ptr{}, exception_ptr{};
        node_check(napi_create_string_utf8(g_pTestEnv, source_ptr, NAPI_AUTO_LENGTH, &text_ptr));
        LO6RS_TEST_CHECK(napi_call_function(g_pTestEnv, global_ptr, evaluator_ptr, 1, &text_ptr,
                                            &result_ptr) == napi_pending_exception);
        node_check(napi_get_and_clear_last_exception(g_pTestEnv, &exception_ptr));
    };
    reject("lo6rsHost.call('sample')");
    reject("__lo6rs_call_retained(1,['array',[]])");
}
static napi_value run_node(napi_env env_ptr, napi_callback_info info_ptr) noexcept {
    try {
        std::size_t argc = 1;
        napi_value factory_ptr{};
        node_check(napi_get_cb_info(env_ptr, info_ptr, &argc, &factory_ptr, nullptr, nullptr));
        if (argc != 1 || g_pTestEnv)
            throw std::invalid_argument("expected one realm factory and one test invocation");
        g_pTestEnv = env_ptr;
        g_pRealmFactory = factory_ptr;
        node_realm_lifetime();
        auto result = run_conformance();
        g_pTestEnv = nullptr;
        g_pRealmFactory = nullptr;
        if (result)
            throw std::runtime_error("Node adapter conformance failed");
        napi_value undefined_ptr{};
        node_check(napi_get_undefined(env_ptr, &undefined_ptr));
        return undefined_ptr;
    } catch (const std::exception& e) {
        napi_throw_error(env_ptr, nullptr, e.what());
        return nullptr;
    } catch (...) {
        napi_throw_error(env_ptr, nullptr, "native exception");
        return nullptr;
    }
}
NAPI_MODULE_INIT() {
    napi_value fn_ptr{};
    if (napi_create_function(env, "run", NAPI_AUTO_LENGTH, run_node, nullptr, &fn_ptr) != napi_ok ||
        napi_set_named_property(env, exports, "run", fn_ptr) != napi_ok)
        return nullptr;
    return exports;
}
#else
int main() {
    return run_conformance();
}
#endif
