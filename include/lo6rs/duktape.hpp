/** @file
 * @brief Optional Duktape adapter for trusted native reflection.
 */
#pragma once
#include <lo6rs/scripting.hpp>
namespace lo6rs::scripting {
/// Optional adapter for trusted application scripts. The core has no engine dependency.
class CDuktapeEngine {
    struct CImpl;
    memory::UniquePtr<CImpl> m_pImpl;

public:
    CDuktapeEngine();
    // The borrowed engine-neutral session must outlive this engine.
    explicit CDuktapeEngine(CSession& session);
    ~CDuktapeEngine();
    CDuktapeEngine(const CDuktapeEngine&) = delete;
    CDuktapeEngine& operator=(const CDuktapeEngine&) = delete;
    void bind(std::string_view global, CObject& object);
    void bind(std::string_view global, const CObject& object);
    void bind_list_item(std::string_view global, const CListBase& list, std::int32_t index);
    // Primitive result or undefined/null. Object wrappers are used inside scripts.
    CValue evaluate(std::string_view source);
    // Late-bound named global, invoked synchronously with reflected values.
    CValue call_global(std::string_view name, const Array& args);
    bool has_global_callable(std::string_view name);
    /// Snapshot the current function (including its closure), not its global
    /// name. Copies share one engine root; invocation after engine destruction
    /// fails. Like other adapter operations, use on the owning thread only.
    CSession::Callable retain_global_callable(std::string_view name);
    // Expose an explicitly named engine-neutral host operation to trusted
    // scripts through lo6rsHost.call(name, ...args).
    void bind_host_callable(std::string name, CSession::Callable callable);
};
} // namespace lo6rs::scripting
