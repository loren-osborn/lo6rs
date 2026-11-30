/** @file
 * @brief Trusted Lua wrapper protocol for native reflected operations.
 */
#pragma once
namespace lo6rs::scripting::lua_detail {
// Return native errors before raising them in Lua. Do not lua_error through
// C++ callbacks. Allocation failures in the Lua C API remain unqualified.
inline constexpr char bootstrap[] = R"LUA(
local native, object, list = __lo6rs_native, __lo6rs_object, __lo6rs_list
__lo6rs_native, __lo6rs_object, __lo6rs_list = nil, nil, nil
local function checked(...)
    local ok, value = native(...)
    if not ok then error(value, 3) end
    return value
end
object.__index = function(self, key)
    if checked('isMethod', self, key) then
        return function(receiver, ...) return checked('invoke', receiver, key, ...) end
    end
    return checked('get', self, key)
end
object.__newindex = function(self, key, value) checked('set', self, key, value) end
object.__eq = function(a,b) return checked('equal', a,b) end
list.__eq = object.__eq
object.__metatable, list.__metatable = 'LO6RS object', 'LO6RS list item'
lo6rsHost = {call = function(name, ...) return checked('host', name, ...) end}
lo6rsProperties = {
    get = function(o,k) return checked('get',o,k) end,
    set = function(o,k,v) return checked('set',o,k,v) end}
lo6rsBitfield = {
    get = function(o,p,f) return checked('getBit',o,p,f) end,
    set = function(o,p,f,v) return checked('setBit',o,p,f,v) end}
lo6rsGeneric = {
    keys = function(o) return checked('genericKeys',o) end,
    get = function(o,k) return checked('genericGet',o,k) end,
    set = function(o,k,v) return checked('genericSet',o,k,v) end,
    add = function(o,k,v) return checked('genericAdd',o,k,v) end,
    erase = function(o,k) return checked('genericErase',o,k) end}

)LUA";
} // namespace lo6rs::scripting::lua_detail
