#include <lo6rs/lua.hpp>
#include "script/lua_api.hpp"
#include "script/lua_bootstrap.hpp"
#include "script/host_callables.hpp"
#include <thread>
namespace lo6rs::scripting {
using namespace lua_detail;
namespace {
constexpr auto object_type = "lo6rs.object";
constexpr auto list_type = "lo6rs.list";
constexpr std::size_t max_array = 65536;
constexpr unsigned max_depth = 32;
} // namespace
struct CLuaEngine::CImpl {
    CSession owned;
    CSession& session;
    lua_State* state{};
    std::thread::id thread = std::this_thread::get_id();
    detail::CHostCallables host_callables;
    char null_marker{};
    struct CObjectBox {
        CImpl* owner;
        CObjectToken token;
    };
    struct CListBox {
        CImpl* owner;
        CListToken token;
    };
    explicit CImpl(CSession* borrowed) : session(borrowed ? *borrowed : owned) {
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
    ~CImpl() {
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
    void push(lua_State* s, const CValue& v, unsigned depth = 0, bool nested = false) {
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
        else if (auto t = std::get_if<CObjectToken>(&v))
            push_token<CObjectBox>(s, object_type, *t);
        else if (auto l = std::get_if<CListToken>(&v))
            push_token<CListBox>(s, list_type, *l);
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
    CValue read(lua_State* s, int i, unsigned depth = 0) {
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
            if (auto* b = token<CObjectBox>(s, i, object_type))
                return b->token;
            if (auto* b = token<CListBox>(s, i, list_type))
                return b->token;
            break;
        case LUA_TTABLE: {
            CStackRestore restore(s);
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
    CValue dispatch(lua_State* s) {
        auto op = read_string(s, 1);
        if (op == "host")
            return host_callables.invoke(read_string(s, 2), [&] { return arguments(s, 3); });
        if (op == "equal") {
            auto a = read(s, 2), b = read(s, 3);
            if (auto t = std::get_if<CObjectToken>(&a)) {
                auto q = std::get_if<CObjectToken>(&b);
                return q && *q == *t;
            }
            if (auto t = std::get_if<CListToken>(&a)) {
                auto q = std::get_if<CListToken>(&b);
                return q && *q == *t;
            }
            return false;
        }
        auto t = std::get<CObjectToken>(read(s, 2));
        if (op == "genericKeys") {
            Array keys;
            for (auto& key : session.genericKeys(t))
                keys.emplace_back(std::move(key));
            return keys;
        }
        auto key = read_string(s, 3);
        if (op == "getBit")
            return session.getBitfield(t, key, read_string(s, 4));
        if (op == "setBit") {
            session.setBitfield(t, key, read_string(s, 4), read(s, 5));
            return {};
        }
        if (op == "genericGet")
            return session.genericGet(t, key);
        if (op == "genericSet") {
            session.genericSet(t, key, read_string(s, 4));
            return {};
        }
        if (op == "genericAdd") {
            session.genericAdd(t, key, read_string(s, 4));
            return {};
        }
        if (op == "genericErase") {
            session.genericErase(t, key);
            return {};
        }
        if (op == "isMethod") {
            auto d = session.describe(t);
            for (const auto& m : d.m_methods)
                if (std::string_view(m.m_programmatic) == key)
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
        auto* self = static_cast<CImpl*>(lua_touserdata(s, lua_upvalueindex(1)));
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
    CValue invoke(const Array& args) {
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
    struct CRoot {
        std::weak_ptr<CImpl> owner;
        int ref = LUA_NOREF;
        ~CRoot() {
            if (auto p = owner.lock(); p && p->thread == std::this_thread::get_id())
                luaL_unref(p->state, LUA_REGISTRYINDEX, ref);
        }
    };
};
CLuaEngine::CLuaEngine() : m_pImpl(memory::make_shared<CImpl>(nullptr)) {}
CLuaEngine::CLuaEngine(CSession& session) : m_pImpl(memory::make_shared<CImpl>(&session)) {}
CLuaEngine::~CLuaEngine() = default;
void CLuaEngine::bind(std::string_view name, CObject& object) {
    m_pImpl->on_thread();
    CStackRestore restore(m_pImpl->state);
    auto key = binding_name(name);
    m_pImpl->push(m_pImpl->state, m_pImpl->session.bind(object));
    set_global(m_pImpl->state, key);
}
void CLuaEngine::bind(std::string_view name, const CObject& object) {
    m_pImpl->on_thread();
    CStackRestore restore(m_pImpl->state);
    auto key = binding_name(name);
    m_pImpl->push(m_pImpl->state, m_pImpl->session.bind(object));
    set_global(m_pImpl->state, key);
}
void CLuaEngine::bind_list_item(std::string_view name, const CListBase& list, std::int32_t index) {
    if (!list.validId(index))
        throw std::invalid_argument("invalid list item");
    m_pImpl->on_thread();
    CStackRestore restore(m_pImpl->state);
    auto key = binding_name(name);
    m_pImpl->push(m_pImpl->state, CListToken{&list, index});
    set_global(m_pImpl->state, key);
}
CValue CLuaEngine::evaluate(std::string_view source) {
    m_pImpl->on_thread();
    auto* s = m_pImpl->state;
    CStackRestore restore(s);
    check(s, luaL_loadbufferx(s, source.data(), source.size(), "lo6rs script", "t"));
    check(s, lua_pcall(s, 0, 1, 0));
    return m_pImpl->read(s, -1);
}
CValue CLuaEngine::call_global(std::string_view name, const Array& args) {
    m_pImpl->on_thread();
    CStackRestore restore(m_pImpl->state);
    m_pImpl->get_callable(name);
    return m_pImpl->invoke(args);
}
bool CLuaEngine::has_global_callable(std::string_view name) {
    m_pImpl->on_thread();
    CStackRestore restore(m_pImpl->state);
    get_global(m_pImpl->state, global_name(name));
    return lua_isfunction(m_pImpl->state, -1);
}
CSession::Callable CLuaEngine::retain_global_callable(std::string_view name) {
    m_pImpl->on_thread();
    CStackRestore restore(m_pImpl->state);
    m_pImpl->get_callable(name);
    auto root = memory::make_shared<CImpl::CRoot>();
    root->owner = m_pImpl;
    root->ref = luaL_ref(m_pImpl->state, LUA_REGISTRYINDEX);
    return [root](const Array& args) -> CValue {
        auto p = root->owner.lock();
        if (!p)
            throw std::runtime_error("Lua engine expired");
        p->on_thread();
        CStackRestore restore(p->state);
        lua_rawgeti(p->state, LUA_REGISTRYINDEX, root->ref);
        return p->invoke(args);
    };
}
void CLuaEngine::bind_host_callable(std::string name, CSession::Callable callable) {
    m_pImpl->on_thread();
    (void)global_name(name);
    m_pImpl->host_callables.bind(std::move(name), std::move(callable));
}
} // namespace lo6rs::scripting
