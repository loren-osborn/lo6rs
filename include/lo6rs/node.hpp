/** @file
 * @brief Optional Node-API/V8 adapter for a consumer-owned JavaScript realm.
 */
#pragma once
#include <lo6rs/scripting.hpp>
#include <node_api.h>

namespace lo6rs::scripting {
/// Node-hosted V8 adapter. The supplied private realm and evaluator must belong
/// to env. The evaluator accepts source text and evaluates it in that realm.
/// Construct, use and destroy on the Node thread, before env is torn down.
/// The session (if supplied) must outlive the adapter. Trusted scripts only.
class CNodeEngine {
    struct CImpl;
    std::shared_ptr<CImpl> m_pImpl;

public:
    CNodeEngine(napi_env env, napi_value realm, napi_value evaluator);
    CNodeEngine(napi_env env, napi_value realm, napi_value evaluator, CSession& session);
    ~CNodeEngine();
    CNodeEngine(const CNodeEngine&) = delete;
    CNodeEngine& operator=(const CNodeEngine&) = delete;
    void bind(std::string_view global, CObject& object);
    void bind(std::string_view global, const CObject& object);
    void bind_list_item(std::string_view global, const CListBase& list, std::int32_t index);
    CValue evaluate(std::string_view source);
    CValue call_global(std::string_view name, const Array& args);
    bool has_global_callable(std::string_view name);
    /// Retain the current function and closure, rather than looking up its name each call.
    /// Invoke on the owning thread; invocation after engine destruction rejects.
    CSession::Callable retain_global_callable(std::string_view name);
    void bind_host_callable(std::string name, CSession::Callable callable);
};
} // namespace lo6rs::scripting
