/** @file
 * @brief Node-API error conversion, handle scopes and rooted references.
 */
#pragma once
#include <node_api.h>
#include <stdexcept>
#include <string>
namespace lo6rs::scripting::detail::node_api {
inline void check(napi_env env, napi_status status) {
    if (status == napi_ok)
        return;
    bool pending = false;
    if (napi_is_exception_pending(env, &pending) == napi_ok && pending) {
        napi_value exception{};
        if (napi_get_and_clear_last_exception(env, &exception) == napi_ok) {
            napi_value message{};
            std::size_t n{};
            // Error conversion may itself run trusted JavaScript. Never leave
            // a second pending exception crossing a native API boundary.
            if (napi_coerce_to_string(env, exception, &message) == napi_ok &&
                napi_get_value_string_utf8(env, message, nullptr, 0, &n) == napi_ok && n <= 65536) {
                std::string text(n + 1, '\0');
                if (napi_get_value_string_utf8(env, message, text.data(), text.size(), &n) ==
                    napi_ok) {
                    text.resize(n);
                    throw std::runtime_error(text);
                }
            }
            if (napi_is_exception_pending(env, &pending) == napi_ok && pending)
                napi_get_and_clear_last_exception(env, &exception);
        }
        throw std::runtime_error("JavaScript exception in Node adapter");
    }
    throw std::runtime_error("Node-API operation failed: " + std::to_string(status));
}
struct CScope {
    napi_env env;
    napi_handle_scope scope{};
    explicit CScope(napi_env e) : env(e) {
        check(env, napi_open_handle_scope(env, &scope));
    }
    ~CScope() {
        napi_close_handle_scope(env, scope);
    }
};
struct CRoot {
    napi_env env;
    napi_ref ref{};
    explicit CRoot(napi_env e) : env(e) {}
    ~CRoot() {
        if (ref)
            napi_delete_reference(env, ref);
    }
    void set(napi_value value) {
        check(env, napi_create_reference(env, value, 1, &ref));
    }
    napi_value get() const {
        napi_value result{};
        check(env, napi_get_reference_value(env, ref, &result));
        if (!result)
            throw std::runtime_error("expired Node reference");
        return result;
    }
    CRoot(const CRoot&) = delete;
    CRoot& operator=(const CRoot&) = delete;
};
} // namespace lo6rs::scripting::detail::node_api
