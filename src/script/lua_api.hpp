/** @file
 * @brief Lua SDK access, stack restoration and protected-call primitives.
 */
#pragma once
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}
#include <stdexcept>
#include <string>
#include <string_view>

namespace lo6rs::scripting::lua_detail {
struct CStackRestore {
    lua_State* m_pState;
    int m_top;
    explicit CStackRestore(lua_State* s_ptr) : m_pState(s_ptr), m_top(lua_gettop(s_ptr)) {}
    ~CStackRestore() {
        lua_settop(m_pState, m_top);
    }
};
inline void check_stack(lua_State* s_ptr, int count) {
    if (!lua_checkstack(s_ptr, count))
        throw std::runtime_error("Lua stack limit");
}
inline std::string read_string(lua_State* s_ptr, int i) {
    if (lua_type(s_ptr, i) != LUA_TSTRING)
        throw std::invalid_argument("expected Lua string");
    std::size_t n{};
    const auto* p_ptr = lua_tolstring(s_ptr, i, &n);
    return {p_ptr, n};
}
inline std::string global_name(std::string_view name) {
    if (name.empty() || name.find('\0') != name.npos)
        throw std::invalid_argument("invalid Lua global name");
    return std::string(name);
}
inline std::string binding_name(std::string_view name) {
    if (name == "lo6rsHost" || name == "lo6rsNull" || name == "lo6rsProperties" ||
        name == "lo6rsGeneric" || name == "lo6rsBitfield" || name.starts_with("__lo6rs_"))
        throw std::invalid_argument("reserved Lua binding name");
    return global_name(name);
}
// Global access does not invoke user metatables outside a protected call.
inline void get_global(lua_State* s_ptr, std::string_view key) {
    check_stack(s_ptr, 3);
    lua_rawgeti(s_ptr, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    lua_pushlstring(s_ptr, key.data(), key.size());
    lua_rawget(s_ptr, -2);
    lua_remove(s_ptr, -2);
}
inline void set_global(lua_State* s_ptr, std::string_view key) {
    check_stack(s_ptr, 4);
    lua_rawgeti(s_ptr, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    lua_pushlstring(s_ptr, key.data(), key.size());
    lua_pushvalue(s_ptr, -3);
    lua_rawset(s_ptr, -3);
    lua_pop(s_ptr, 2);
}
inline void check(lua_State* s_ptr, int status) {
    if (status != LUA_OK) {
        const char* message_ptr =
            lua_type(s_ptr, -1) == LUA_TSTRING ? lua_tostring(s_ptr, -1) : nullptr;
        throw std::runtime_error(message_ptr ? message_ptr : "Lua error (non-string error object)");
    }
}
} // namespace lo6rs::scripting::lua_detail
