/** @file
 * @brief Optional Lua 5.4 adapter for trusted native reflection.
 */
#pragma once
#include <lo6rs/scripting.hpp>
namespace lo6rs::scripting {
/// Experimental Lua 5.4 adapter for trusted scripts. Owning thread only;
/// a borrowed Session must outlive the engine.
class CLuaEngine {
    struct CImpl;
    std::shared_ptr<CImpl> m_pImpl;

public:
    CLuaEngine();
    explicit CLuaEngine(CSession& session);
    ~CLuaEngine();
    CLuaEngine(const CLuaEngine&) = delete;
    CLuaEngine& operator=(const CLuaEngine&) = delete;
    void bind(std::string_view global, CObject& object);
    void bind(std::string_view global, const CObject& object);
    void bind_list_item(std::string_view global, const CListBase& list, std::int32_t index);
    // Lua chunks explicitly return results; dense one-based arrays use
    // lo6rsNull for null elements.
    CValue evaluate(std::string_view source);
    CValue call_global(std::string_view name, const Array& args);
    bool has_global_callable(std::string_view name);
    /// Retain the current function and closure, rather than looking up its name each call.
    /// Invoke on the owning thread; invocation after engine destruction rejects.
    CSession::Callable retain_global_callable(std::string_view name);
    void bind_host_callable(std::string name, CSession::Callable callable);
};
} // namespace lo6rs::scripting
