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
    lua_State* state;
    int top;
    explicit CStackRestore(lua_State* s) : state(s), top(lua_gettop(s)) {}
    ~CStackRestore() {
        lua_settop(state, top);
    }
};
inline void check_stack(lua_State* s, int count) {
    if (!lua_checkstack(s, count))
        throw std::runtime_error("Lua stack limit");
}
inline std::string read_string(lua_State* s, int i) {
    if (lua_type(s, i) != LUA_TSTRING)
        throw std::invalid_argument("expected Lua string");
    std::size_t n{};
    const auto* p = lua_tolstring(s, i, &n);
    return {p, n};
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
inline void get_global(lua_State* s, std::string_view key) {
    check_stack(s, 3);
    lua_rawgeti(s, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    lua_pushlstring(s, key.data(), key.size());
    lua_rawget(s, -2);
    lua_remove(s, -2);
}
inline void set_global(lua_State* s, std::string_view key) {
    check_stack(s, 4);
    lua_rawgeti(s, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    lua_pushlstring(s, key.data(), key.size());
    lua_pushvalue(s, -3);
    lua_rawset(s, -3);
    lua_pop(s, 2);
}
inline void check(lua_State* s, int status) {
    if (status != LUA_OK) {
        const char* message = lua_type(s, -1) == LUA_TSTRING ? lua_tostring(s, -1) : nullptr;
        throw std::runtime_error(message ? message : "Lua error (non-string error object)");
    }
}
} // namespace lo6rs::scripting::lua_detail
