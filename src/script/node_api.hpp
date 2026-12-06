/** @file
 * @brief Node-API error conversion, handle scopes and rooted references.
 */
#pragma once
#include <node_api.h>
#include <stdexcept>
#include <string>
namespace lo6rs::scripting::detail::node_api {
inline void check(napi_env env_ptr, napi_status status) {
    if (status == napi_ok)
        return;
    bool pending_bool = false;
    if (napi_is_exception_pending(env_ptr, &pending_bool) == napi_ok && pending_bool) {
        napi_value exception_ptr{};
        if (napi_get_and_clear_last_exception(env_ptr, &exception_ptr) == napi_ok) {
            napi_value message_ptr{};
            std::size_t n{};
            // Error conversion may itself run trusted JavaScript. Never leave
            // a second pending exception crossing a native API boundary.
            if (napi_coerce_to_string(env_ptr, exception_ptr, &message_ptr) == napi_ok &&
                napi_get_value_string_utf8(env_ptr, message_ptr, nullptr, 0, &n) == napi_ok &&
                n <= 65536) {
                std::string text(n + 1, '\0');
                if (napi_get_value_string_utf8(env_ptr, message_ptr, text.data(), text.size(),
                                               &n) == napi_ok) {
                    text.resize(n);
                    throw std::runtime_error(text);
                }
            }
            if (napi_is_exception_pending(env_ptr, &pending_bool) == napi_ok && pending_bool)
                napi_get_and_clear_last_exception(env_ptr, &exception_ptr);
        }
        throw std::runtime_error("JavaScript exception in Node adapter");
    }
    throw std::runtime_error("Node-API operation failed: " + std::to_string(status));
}
struct CScope {
    napi_env m_pEnv;
    napi_handle_scope m_pScope{};
    explicit CScope(napi_env e_ptr) : m_pEnv(e_ptr) {
        check(m_pEnv, napi_open_handle_scope(m_pEnv, &m_pScope));
    }
    ~CScope() {
        napi_close_handle_scope(m_pEnv, m_pScope);
    }
};
struct CRoot {
    napi_env m_pEnv;
    napi_ref m_pRef{};
    explicit CRoot(napi_env e_ptr) : m_pEnv(e_ptr) {}
    ~CRoot() {
        if (m_pRef)
            napi_delete_reference(m_pEnv, m_pRef);
    }
    void set(napi_value value_ptr) {
        check(m_pEnv, napi_create_reference(m_pEnv, value_ptr, 1, &m_pRef));
    }
    napi_value get() const {
        napi_value result_ptr{};
        check(m_pEnv, napi_get_reference_value(m_pEnv, m_pRef, &result_ptr));
        if (!result_ptr)
            throw std::runtime_error("expired Node reference");
        return result_ptr;
    }
    CRoot(const CRoot&) = delete;
    CRoot& operator=(const CRoot&) = delete;
};
} // namespace lo6rs::scripting::detail::node_api
