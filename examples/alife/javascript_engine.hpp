#pragma once
#include <lo6rs/scripting.hpp>
#ifdef LO6RS_ALIFE_NODE
#include <lo6rs/node.hpp>
#elif defined(LO6RS_ALIFE_LUA)
#include <lo6rs/lua.hpp>
#else
#include <lo6rs/duktape.hpp>
#endif

namespace alife {
#ifdef LO6RS_ALIFE_NODE
using JavaScriptEngine = lo6rs::scripting::CNodeEngine;
// Each Node CLI process executes exactly one ALife command. The launcher
// supplies a fresh realm for every adapter; no engine is stored globally.
extern thread_local napi_env g_pCommandEnv;
extern thread_local napi_value g_pRealmFactory;
inline std::shared_ptr<JavaScriptEngine>
make_javascript_engine(lo6rs::scripting::CSession& session) {
    auto check = [](napi_status status) {
        if (status != napi_ok)
            throw std::runtime_error("Node realm factory failed");
    };
    napi_value global_ptr{}, pair_ptr{}, realm_ptr{}, evaluator_ptr{};
    check(napi_get_global(g_pCommandEnv, &global_ptr));
    check(napi_call_function(g_pCommandEnv, global_ptr, g_pRealmFactory, 0, nullptr, &pair_ptr));
    check(napi_get_element(g_pCommandEnv, pair_ptr, 0, &realm_ptr));
    check(napi_get_element(g_pCommandEnv, pair_ptr, 1, &evaluator_ptr));
    return std::make_shared<JavaScriptEngine>(g_pCommandEnv, realm_ptr, evaluator_ptr, session);
}
#else
#ifdef LO6RS_ALIFE_LUA
using JavaScriptEngine = lo6rs::scripting::CLuaEngine;
#else
using JavaScriptEngine = lo6rs::scripting::CDuktapeEngine;
#endif
inline std::shared_ptr<JavaScriptEngine>
make_javascript_engine(lo6rs::scripting::CSession& session) {
    return std::make_shared<JavaScriptEngine>(session);
}
#endif
} // namespace alife
