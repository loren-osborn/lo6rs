#include <lo6rs/lua.hpp>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}
#include <thread>
namespace lo6rs::scripting {
namespace {
constexpr auto object_type = "lo6rs.object";
constexpr auto list_type = "lo6rs.list";
constexpr std::size_t max_array = 65536;
constexpr unsigned max_depth = 32;
struct StackRestore {
    lua_State* state;
    int top;
    explicit StackRestore(lua_State* s) : state(s), top(lua_gettop(s)) {}
    ~StackRestore() {
        lua_settop(state, top);
    }
};
void check_stack(lua_State* s, int count) {
    if (!lua_checkstack(s, count))
        throw std::runtime_error("Lua stack limit");
}
std::string read_string(lua_State* s, int i) {
    if (lua_type(s, i) != LUA_TSTRING)
        throw std::invalid_argument("expected Lua string");
    std::size_t n{};
    const auto* p = lua_tolstring(s, i, &n);
    return {p, n};
}
std::string global_name(std::string_view name) {
    if (name.empty() || name.find('\0') != name.npos)
        throw std::invalid_argument("invalid Lua global name");
    return std::string(name);
}
std::string binding_name(std::string_view name) {
    if (name == "lo6rsHost" || name == "lo6rsNull" || name == "lo6rsProperties" ||
        name == "lo6rsGeneric" || name == "lo6rsBitfield" || name.starts_with("__lo6rs_"))
        throw std::invalid_argument("reserved Lua binding name");
    return global_name(name);
}
// Global access does not invoke user metatables outside a protected call.
void get_global(lua_State* s, std::string_view key) {
    check_stack(s, 3);
    lua_rawgeti(s, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    lua_pushlstring(s, key.data(), key.size());
    lua_rawget(s, -2);
    lua_remove(s, -2);
}
void set_global(lua_State* s, std::string_view key) {
    check_stack(s, 4);
    lua_rawgeti(s, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
    lua_pushlstring(s, key.data(), key.size());
    lua_pushvalue(s, -3);
    lua_rawset(s, -3);
    lua_pop(s, 2);
}
void check(lua_State* s, int status) {
    if (status != LUA_OK) {
        const char* message = lua_type(s, -1) == LUA_TSTRING ? lua_tostring(s, -1) : nullptr;
        throw std::runtime_error(message ? message : "Lua error (non-string error object)");
    }
}
// Return native errors before raising them in Lua. Do not lua_error through
// C++ callbacks. Allocation failures in the Lua C API remain unqualified.
constexpr char bootstrap[] = R"LUA(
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
} // namespace
struct LuaEngine::Impl {
    Session owned;
    Session& session;
    lua_State* state{};
    std::thread::id thread = std::this_thread::get_id();
    memory::UnorderedMap<std::string, Session::Callable> host_callables;
    char null_marker{};
    struct ObjectBox {
        Impl* owner;
        ObjectToken token;
    };
    struct ListBox {
        Impl* owner;
        ListToken token;
    };
    explicit Impl(Session* borrowed) : session(borrowed ? *borrowed : owned) {
        state = luaL_newstate();
        if (!state)
            throw std::bad_alloc();
        try {
            luaL_openlibs(state);
            lua_pushlightuserdata(state, this);
            lua_pushcclosure(state, callback, 1);
            lua_setglobal(state, "__lo6rs_native");
            luaL_newmetatable(state, object_type);
            lua_setglobal(state, "__lo6rs_object");
            luaL_newmetatable(state, list_type);
            lua_setglobal(state, "__lo6rs_list");
            lua_pushlightuserdata(state, &null_marker);
            lua_setglobal(state, "lo6rsNull");
            check(state,
                  luaL_loadbuffer(state, bootstrap, sizeof(bootstrap) - 1, "lo6rs bootstrap"));
            check(state, lua_pcall(state, 0, 0, 0));
        } catch (...) {
            lua_close(state);
            throw;
        }
    }
    ~Impl() {
        lua_close(state);
    }
    void on_thread() const {
        if (thread != std::this_thread::get_id())
            throw std::logic_error("Lua engine used on another thread");
    }
    template <class Box, class Token> void push_token(lua_State* s, const char* type, Token token) {
        auto* box = lua_newuserdatauv(s, sizeof(Box), 0);
        new (box) Box{this, token};
        luaL_setmetatable(s, type);
    }
    template <class Box> Box* token(lua_State* s, int i, const char* type) {
        auto* b = static_cast<Box*>(luaL_testudata(s, i, type));
        if (!b)
            return nullptr;
        if (lua_rawlen(s, i) != sizeof(Box) || b->owner != this)
            throw std::invalid_argument("invalid Lua reflected token");
        return b;
    }
    void push(lua_State* s, const Value& v, unsigned depth = 0, bool nested = false) {
        if (depth > max_depth)
            throw std::invalid_argument("Lua value nesting limit");
        check_stack(s, 8);
        if (std::holds_alternative<std::monostate>(v)) {
            if (nested)
                lua_pushlightuserdata(s, &null_marker);
            else
                lua_pushnil(s);
        } else if (auto b = std::get_if<bool>(&v))
            lua_pushboolean(s, *b);
        else if (auto n = std::get_if<double>(&v))
            lua_pushnumber(s, *n);
        else if (auto text = std::get_if<std::string>(&v))
            lua_pushlstring(s, text->data(), text->size());
        else if (auto t = std::get_if<ObjectToken>(&v))
            push_token<ObjectBox>(s, object_type, *t);
        else if (auto l = std::get_if<ListToken>(&v))
            push_token<ListBox>(s, list_type, *l);
        else {
            const auto& array = std::get<Array>(v);
            if (array.size() > max_array)
                throw std::invalid_argument("Lua array limit");
            lua_createtable(s, static_cast<int>(array.size()), 0);
            for (std::size_t i = 0; i < array.size(); ++i) {
                push(s, array[i], depth + 1, true);
                lua_rawseti(s, -2, static_cast<lua_Integer>(i + 1));
            }
        }
    }
    Value read(lua_State* s, int i, unsigned depth = 0) {
        if (depth > max_depth)
            throw std::invalid_argument("Lua value nesting limit");
        check_stack(s, 8);
        switch (lua_type(s, i)) {
        case LUA_TNIL:
            return {};
        case LUA_TBOOLEAN:
            return lua_toboolean(s, i) != 0;
        case LUA_TNUMBER:
            if (lua_isinteger(s, i)) {
                auto n = lua_tointeger(s, i);
                if (n < -9007199254740991LL || n > 9007199254740991LL)
                    throw std::out_of_range("Lua integer outside shared safe-number range");
            }
            return static_cast<double>(lua_tonumber(s, i));
        case LUA_TSTRING:
            return read_string(s, i);
        case LUA_TLIGHTUSERDATA:
            if (lua_touserdata(s, i) == &null_marker)
                return {};
            break;
        case LUA_TUSERDATA:
            if (auto* b = token<ObjectBox>(s, i, object_type))
                return b->token;
            if (auto* b = token<ListBox>(s, i, list_type))
                return b->token;
            break;
        case LUA_TTABLE: {
            StackRestore restore(s);
            int absolute = lua_absindex(s, i);
            if (lua_getmetatable(s, absolute))
                throw std::invalid_argument("Lua array must be a plain table");
            auto size = lua_rawlen(s, absolute);
            if (size > max_array)
                throw std::invalid_argument("Lua array limit");
            std::size_t count = 0;
            lua_pushnil(s);
            while (lua_next(s, absolute)) {
                if (!lua_isinteger(s, -2))
                    throw std::invalid_argument("Lua array keys must be integers");
                auto key = lua_tointeger(s, -2);
                if (key < 1 || static_cast<lua_Unsigned>(key) > size)
                    throw std::invalid_argument("Lua array must be dense");
                ++count;
                lua_pop(s, 1);
            }
            if (count != size)
                throw std::invalid_argument("Lua array must be dense");
            Array result;
            result.reserve(size);
            for (decltype(size) n = 1; n <= size; ++n) {
                lua_rawgeti(s, absolute, static_cast<lua_Integer>(n));
                result.push_back(read(s, -1, depth + 1));
                lua_pop(s, 1);
            }
            return result;
        }
        }
        throw std::invalid_argument("unsupported Lua value");
    }
    Array arguments(lua_State* s, int first) {
        Array values;
        for (int i = first, n = lua_gettop(s); i <= n; ++i)
            values.push_back(read(s, i));
        return values;
    }
    Value dispatch(lua_State* s) {
        auto op = read_string(s, 1);
        if (op == "host") {
            auto it = host_callables.find(read_string(s, 2));
            if (it == host_callables.end())
                throw std::out_of_range("unknown host callable");
            auto callable = it->second;
            return callable(arguments(s, 3));
        }
        if (op == "equal") {
            auto a = read(s, 2), b = read(s, 3);
            if (auto t = std::get_if<ObjectToken>(&a)) {
                auto q = std::get_if<ObjectToken>(&b);
                return q && *q == *t;
            }
            if (auto t = std::get_if<ListToken>(&a)) {
                auto q = std::get_if<ListToken>(&b);
                return q && *q == *t;
            }
            return false;
        }
        auto t = std::get<ObjectToken>(read(s, 2));
        if (op == "genericKeys") {
            Array keys;
            for (auto& key : session.generic_keys(t))
                keys.emplace_back(std::move(key));
            return keys;
        }
        auto key = read_string(s, 3);
        if (op == "getBit")
            return session.get_bitfield(t, key, read_string(s, 4));
        if (op == "setBit") {
            session.set_bitfield(t, key, read_string(s, 4), read(s, 5));
            return {};
        }
        if (op == "genericGet")
            return session.generic_get(t, key);
        if (op == "genericSet") {
            session.generic_set(t, key, read_string(s, 4));
            return {};
        }
        if (op == "genericAdd") {
            session.generic_add(t, key, read_string(s, 4));
            return {};
        }
        if (op == "genericErase") {
            session.generic_erase(t, key);
            return {};
        }
        if (op == "isMethod") {
            auto d = session.describe(t);
            for (const auto& m : d.methods)
                if (std::string_view(m.programmatic) == key)
                    return true;
            return false;
        }
        if (op == "get")
            return session.get(t, key);
        if (op == "set") {
            session.set(t, key, read(s, 4));
            return {};
        }
        if (op == "invoke")
            return session.invoke(t, key, arguments(s, 4));
        throw std::invalid_argument("unknown Lua host operation");
    }
    static int callback(lua_State* s) {
        auto* self = static_cast<Impl*>(lua_touserdata(s, lua_upvalueindex(1)));
        try {
            if (self->state != s)
                throw std::logic_error("Lua coroutine host calls are unsupported");
            auto result = self->dispatch(s);
            lua_pushboolean(s, 1);
            self->push(s, result);
            return 2;
        } catch (const std::exception& e) {
            lua_pushboolean(s, 0);
            lua_pushstring(s, e.what());
            return 2;
        } catch (...) {
            lua_pushboolean(s, 0);
            lua_pushstring(s, "unknown native error");
            return 2;
        }
    }
    Value invoke(const Array& args) {
        if (args.size() > max_array)
            throw std::invalid_argument("Lua argument limit");
        check_stack(state, static_cast<int>(args.size()) + 8);
        for (const auto& v : args)
            push(state, v);
        check(state, lua_pcall(state, static_cast<int>(args.size()), 1, 0));
        return read(state, -1);
    }
    void get_callable(std::string_view name) {
        get_global(state, global_name(name));
        if (!lua_isfunction(state, -1))
            throw std::invalid_argument("expected Lua function");
    }
    struct Root {
        std::weak_ptr<Impl> owner;
        int ref = LUA_NOREF;
        ~Root() {
            if (auto p = owner.lock(); p && p->thread == std::this_thread::get_id())
                luaL_unref(p->state, LUA_REGISTRYINDEX, ref);
        }
    };
};
LuaEngine::LuaEngine() : impl_(memory::make_shared<Impl>(nullptr)) {}
LuaEngine::LuaEngine(Session& session) : impl_(memory::make_shared<Impl>(&session)) {}
LuaEngine::~LuaEngine() = default;
void LuaEngine::bind(std::string_view name, CObject& object) {
    impl_->on_thread();
    StackRestore restore(impl_->state);
    auto key = binding_name(name);
    impl_->push(impl_->state, impl_->session.bind(object));
    set_global(impl_->state, key);
}
void LuaEngine::bind(std::string_view name, const CObject& object) {
    impl_->on_thread();
    StackRestore restore(impl_->state);
    auto key = binding_name(name);
    impl_->push(impl_->state, impl_->session.bind(object));
    set_global(impl_->state, key);
}
void LuaEngine::bind_list_item(std::string_view name, const CListBase& list, std::int32_t index) {
    if (!list.valid_id(index))
        throw std::invalid_argument("invalid list item");
    impl_->on_thread();
    StackRestore restore(impl_->state);
    auto key = binding_name(name);
    impl_->push(impl_->state, ListToken{&list, index});
    set_global(impl_->state, key);
}
Value LuaEngine::evaluate(std::string_view source) {
    impl_->on_thread();
    auto* s = impl_->state;
    StackRestore restore(s);
    check(s, luaL_loadbufferx(s, source.data(), source.size(), "lo6rs script", "t"));
    check(s, lua_pcall(s, 0, 1, 0));
    return impl_->read(s, -1);
}
Value LuaEngine::call_global(std::string_view name, const Array& args) {
    impl_->on_thread();
    StackRestore restore(impl_->state);
    impl_->get_callable(name);
    return impl_->invoke(args);
}
bool LuaEngine::has_global_callable(std::string_view name) {
    impl_->on_thread();
    StackRestore restore(impl_->state);
    get_global(impl_->state, global_name(name));
    return lua_isfunction(impl_->state, -1);
}
Session::Callable LuaEngine::retain_global_callable(std::string_view name) {
    impl_->on_thread();
    StackRestore restore(impl_->state);
    impl_->get_callable(name);
    auto root = memory::make_shared<Impl::Root>();
    root->owner = impl_;
    root->ref = luaL_ref(impl_->state, LUA_REGISTRYINDEX);
    return [root](const Array& args) -> Value {
        auto p = root->owner.lock();
        if (!p)
            throw std::runtime_error("Lua engine expired");
        p->on_thread();
        StackRestore restore(p->state);
        lua_rawgeti(p->state, LUA_REGISTRYINDEX, root->ref);
        return p->invoke(args);
    };
}
void LuaEngine::bind_host_callable(std::string name, Session::Callable callable) {
    impl_->on_thread();
    (void)global_name(name);
    if (!callable || !impl_->host_callables.emplace(std::move(name), std::move(callable)).second)
        throw std::invalid_argument("invalid or duplicate Lua host callable");
}
} // namespace lo6rs::scripting
