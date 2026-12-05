#include "javascript_conformance/fixture.hpp"

#ifdef LO6RS_TEST_NODE
thread_local napi_env test_env;
thread_local napi_value realm_factory;
#endif

static int run_conformance() {
    try {
        host_callable_state();
        retained_callable_lifetime();
        promoted_fields();
        native_properties();
        runtime_script_dispatch();
        script_class_declarations();
        std::cout << "JavaScript adapter conformance: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
#ifdef LO6RS_TEST_NODE
static void node_realm_lifetime() {
    napi_value global{}, pair{}, realm{}, evaluator{};
    node_check(napi_get_global(test_env, &global));
    node_check(napi_call_function(test_env, global, realm_factory, 0, nullptr, &pair));
    node_check(napi_get_element(test_env, pair, 0, &realm));
    node_check(napi_get_element(test_env, pair, 1, &evaluator));
    CSession::Callable saved;
    {
        CNodeEngine engine(test_env, realm, evaluator);
        THROWS(CNodeEngine(test_env, realm, evaluator));
        engine.bind_host_callable("sample", [](const Array&) -> CValue { return 9.0; });
        CHECK(std::get<double>(engine.evaluate("lo6rsHost.call('sample')")) == 9);
        engine.evaluate("var held=function(){return 19;}; void 0;");
        saved = engine.retain_global_callable("held");
        CHECK(std::get<double>(saved({})) == 19);
        CHECK(std::get<double>(engine.evaluate("__lo6rs_call_retained(1,['array',[]])[1]")) == 19);
    }
    THROWS(saved({}));
    auto reject = [&](const char* source) {
        napi_value text{}, result{}, exception{};
        node_check(napi_create_string_utf8(test_env, source, NAPI_AUTO_LENGTH, &text));
        CHECK(napi_call_function(test_env, global, evaluator, 1, &text, &result) ==
              napi_pending_exception);
        node_check(napi_get_and_clear_last_exception(test_env, &exception));
    };
    reject("lo6rsHost.call('sample')");
    reject("__lo6rs_call_retained(1,['array',[]])");
}
static napi_value run_node(napi_env env, napi_callback_info info) noexcept {
    try {
        std::size_t argc = 1;
        napi_value factory{};
        node_check(napi_get_cb_info(env, info, &argc, &factory, nullptr, nullptr));
        if (argc != 1 || test_env)
            throw std::invalid_argument("expected one realm factory and one test invocation");
        test_env = env;
        realm_factory = factory;
        node_realm_lifetime();
        auto result = run_conformance();
        test_env = nullptr;
        realm_factory = nullptr;
        if (result)
            throw std::runtime_error("Node adapter conformance failed");
        napi_value undefined{};
        node_check(napi_get_undefined(env, &undefined));
        return undefined;
    } catch (const std::exception& e) {
        napi_throw_error(env, nullptr, e.what());
        return nullptr;
    } catch (...) {
        napi_throw_error(env, nullptr, "native exception");
        return nullptr;
    }
}
NAPI_MODULE_INIT() {
    napi_value fn{};
    if (napi_create_function(env, "run", NAPI_AUTO_LENGTH, run_node, nullptr, &fn) != napi_ok ||
        napi_set_named_property(env, exports, "run", fn) != napi_ok)
        return nullptr;
    return exports;
}
#else
int main() {
    return run_conformance();
}
#endif
