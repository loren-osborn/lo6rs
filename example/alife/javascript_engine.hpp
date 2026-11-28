#pragma once
#include <lo6rs/scripting.hpp>
#ifdef LO6RS_ALIFE_NODE
#include <lo6rs/node.hpp>
#else
#include <lo6rs/duktape.hpp>
#endif

namespace alife {
#ifdef LO6RS_ALIFE_NODE
using JavaScriptEngine = lo6rs::scripting::NodeEngine;
// Each Node CLI process executes exactly one ALife command. The launcher
// supplies a fresh realm for every adapter; no engine is stored globally.
extern thread_local napi_env command_env;
extern thread_local napi_value realm_factory;
inline std::shared_ptr<JavaScriptEngine>
make_javascript_engine(lo6rs::scripting::Session& session) {
    auto check = [](napi_status status) {
        if (status != napi_ok)
            throw std::runtime_error("Node realm factory failed");
    };
    napi_value global{}, pair{}, realm{}, evaluator{};
    check(napi_get_global(command_env, &global));
    check(napi_call_function(command_env, global, realm_factory, 0, nullptr, &pair));
    check(napi_get_element(command_env, pair, 0, &realm));
    check(napi_get_element(command_env, pair, 1, &evaluator));
    return std::make_shared<JavaScriptEngine>(command_env, realm, evaluator, session);
}
#else
using JavaScriptEngine = lo6rs::scripting::DuktapeEngine;
inline std::shared_ptr<JavaScriptEngine>
make_javascript_engine(lo6rs::scripting::Session& session) {
    return std::make_shared<JavaScriptEngine>(session);
}
#endif
} // namespace alife
