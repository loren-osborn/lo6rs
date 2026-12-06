#include <lo6rs/lua.hpp>
#include "script/lua_api.hpp"
#include "script/lua_bootstrap.hpp"
#include "script/host_callables.hpp"
#include <thread>
namespace lo6rs::scripting {
using namespace lua_detail;
namespace {
constexpr auto OBJECT_TYPE = "lo6rs.object";
constexpr auto LIST_TYPE = "lo6rs.list";
constexpr std::size_t MAX_ARRAY = 65536;
constexpr unsigned MAX_DEPTH = 32;
} // namespace
struct CLuaEngine::CImpl {
    CSession m_owned;
    CSession& m_session;
    lua_State* m_pState{};
    std::thread::id m_thread = std::this_thread::get_id();
    detail::CHostCallables m_hostCallables;
    char m_nullMarker{};
    struct CObjectBox {
        CImpl* m_pOwner;
        CObjectToken m_token;
    };
    struct CListBox {
        CImpl* m_pOwner;
        CListToken m_token;
    };
    explicit CImpl(CSession* borrowed_ptr) : m_session(borrowed_ptr ? *borrowed_ptr : m_owned) {
        m_pState = luaL_newstate();
        if (!m_pState)
            throw std::bad_alloc();
        try {
            luaL_openlibs(m_pState);
            lua_pushlightuserdata(m_pState, this);
            lua_pushcclosure(m_pState, callback, 1);
            lua_setglobal(m_pState, "__lo6rs_native");
            luaL_newmetatable(m_pState, OBJECT_TYPE);
            lua_setglobal(m_pState, "__lo6rs_object");
            luaL_newmetatable(m_pState, LIST_TYPE);
            lua_setglobal(m_pState, "__lo6rs_list");
            lua_pushlightuserdata(m_pState, &m_nullMarker);
            lua_setglobal(m_pState, "lo6rsNull");
            check(m_pState,
                  luaL_loadbuffer(m_pState, BOOTSTRAP, sizeof(BOOTSTRAP) - 1, "lo6rs bootstrap"));
            check(m_pState, lua_pcall(m_pState, 0, 0, 0));
        } catch (...) {
            lua_close(m_pState);
            throw;
        }
    }
    ~CImpl() {
        lua_close(m_pState);
    }
    void onThread() const {
        if (m_thread != std::this_thread::get_id())
            throw std::logic_error("Lua engine used on another thread");
    }
    template <class Box, class Token>
    void pushToken(lua_State* s_ptr, const char* type_ptr, Token token) {
        auto* box_ptr = lua_newuserdatauv(s_ptr, sizeof(Box), 0);
        new (box_ptr) Box{this, token};
        luaL_setmetatable(s_ptr, type_ptr);
    }
    template <class Box> Box* token(lua_State* s_ptr, int i, const char* type_ptr) {
        auto* b_ptr = static_cast<Box*>(luaL_testudata(s_ptr, i, type_ptr));
        if (!b_ptr)
            return nullptr;
        if (lua_rawlen(s_ptr, i) != sizeof(Box) || b_ptr->m_pOwner != this)
            throw std::invalid_argument("invalid Lua reflected token");
        return b_ptr;
    }
    void push(lua_State* s_ptr, const CValue& v, unsigned depth = 0, bool nested_bool = false) {
        if (depth > MAX_DEPTH)
            throw std::invalid_argument("Lua value nesting limit");
        check_stack(s_ptr, 8);
        if (std::holds_alternative<std::monostate>(v)) {
            if (nested_bool)
                lua_pushlightuserdata(s_ptr, &m_nullMarker);
            else
                lua_pushnil(s_ptr);
        } else if (auto b_ptr = std::get_if<bool>(&v))
            lua_pushboolean(s_ptr, *b_ptr);
        else if (auto n_ptr = std::get_if<double>(&v))
            lua_pushnumber(s_ptr, *n_ptr);
        else if (auto text_ptr = std::get_if<std::string>(&v))
            lua_pushlstring(s_ptr, text_ptr->data(), text_ptr->size());
        else if (auto t_ptr = std::get_if<CObjectToken>(&v))
            pushToken<CObjectBox>(s_ptr, OBJECT_TYPE, *t_ptr);
        else if (auto l_ptr = std::get_if<CListToken>(&v))
            pushToken<CListBox>(s_ptr, LIST_TYPE, *l_ptr);
        else {
            const auto& array = std::get<Array>(v);
            if (array.size() > MAX_ARRAY)
                throw std::invalid_argument("Lua array limit");
            lua_createtable(s_ptr, static_cast<int>(array.size()), 0);
            for (std::size_t i = 0; i < array.size(); ++i) {
                push(s_ptr, array[i], depth + 1, true);
                lua_rawseti(s_ptr, -2, static_cast<lua_Integer>(i + 1));
            }
        }
    }
    CValue read(lua_State* s_ptr, int i, unsigned depth = 0) {
        if (depth > MAX_DEPTH)
            throw std::invalid_argument("Lua value nesting limit");
        check_stack(s_ptr, 8);
        switch (lua_type(s_ptr, i)) {
        case LUA_TNIL:
            return {};
        case LUA_TBOOLEAN:
            return lua_toboolean(s_ptr, i) != 0;
        case LUA_TNUMBER:
            if (lua_isinteger(s_ptr, i)) {
                auto n = lua_tointeger(s_ptr, i);
                if (n < -9007199254740991LL || n > 9007199254740991LL)
                    throw std::out_of_range("Lua integer outside shared safe-number range");
            }
            return static_cast<double>(lua_tonumber(s_ptr, i));
        case LUA_TSTRING:
            return read_string(s_ptr, i);
        case LUA_TLIGHTUSERDATA:
            if (lua_touserdata(s_ptr, i) == &m_nullMarker)
                return {};
            break;
        case LUA_TUSERDATA:
            if (auto* b_ptr = token<CObjectBox>(s_ptr, i, OBJECT_TYPE))
                return b_ptr->m_token;
            if (auto* b_ptr = token<CListBox>(s_ptr, i, LIST_TYPE))
                return b_ptr->m_token;
            break;
        case LUA_TTABLE: {
            CStackRestore restore(s_ptr);
            int absolute = lua_absindex(s_ptr, i);
            if (lua_getmetatable(s_ptr, absolute))
                throw std::invalid_argument("Lua array must be a plain table");
            auto size = lua_rawlen(s_ptr, absolute);
            if (size > MAX_ARRAY)
                throw std::invalid_argument("Lua array limit");
            std::size_t count = 0;
            lua_pushnil(s_ptr);
            while (lua_next(s_ptr, absolute)) {
                if (!lua_isinteger(s_ptr, -2))
                    throw std::invalid_argument("Lua array keys must be integers");
                auto key = lua_tointeger(s_ptr, -2);
                if (key < 1 || static_cast<lua_Unsigned>(key) > size)
                    throw std::invalid_argument("Lua array must be dense");
                ++count;
                lua_pop(s_ptr, 1);
            }
            if (count != size)
                throw std::invalid_argument("Lua array must be dense");
            Array result;
            result.reserve(size);
            for (decltype(size) n = 1; n <= size; ++n) {
                lua_rawgeti(s_ptr, absolute, static_cast<lua_Integer>(n));
                result.push_back(read(s_ptr, -1, depth + 1));
                lua_pop(s_ptr, 1);
            }
            return result;
        }
        }
        throw std::invalid_argument("unsupported Lua value");
    }
    Array arguments(lua_State* s_ptr, int first) {
        Array values;
        for (int i = first, n = lua_gettop(s_ptr); i <= n; ++i)
            values.push_back(read(s_ptr, i));
        return values;
    }
    CValue dispatch(lua_State* s_ptr) {
        auto op = read_string(s_ptr, 1);
        if (op == "host")
            return m_hostCallables.invoke(read_string(s_ptr, 2),
                                          [&] { return arguments(s_ptr, 3); });
        if (op == "equal") {
            auto a = read(s_ptr, 2), b = read(s_ptr, 3);
            if (auto t_ptr = std::get_if<CObjectToken>(&a)) {
                auto q_ptr = std::get_if<CObjectToken>(&b);
                return q_ptr && *q_ptr == *t_ptr;
            }
            if (auto t_ptr = std::get_if<CListToken>(&a)) {
                auto q_ptr = std::get_if<CListToken>(&b);
                return q_ptr && *q_ptr == *t_ptr;
            }
            return false;
        }
        auto t = std::get<CObjectToken>(read(s_ptr, 2));
        if (op == "genericKeys") {
            Array keys;
            for (auto& key : m_session.genericKeys(t))
                keys.emplace_back(std::move(key));
            return keys;
        }
        auto key = read_string(s_ptr, 3);
        if (op == "getBit")
            return m_session.getBitfield(t, key, read_string(s_ptr, 4));
        if (op == "setBit") {
            m_session.setBitfield(t, key, read_string(s_ptr, 4), read(s_ptr, 5));
            return {};
        }
        if (op == "genericGet")
            return m_session.genericGet(t, key);
        if (op == "genericSet") {
            m_session.genericSet(t, key, read_string(s_ptr, 4));
            return {};
        }
        if (op == "genericAdd") {
            m_session.genericAdd(t, key, read_string(s_ptr, 4));
            return {};
        }
        if (op == "genericErase") {
            m_session.genericErase(t, key);
            return {};
        }
        if (op == "isMethod") {
            auto d = m_session.describe(t);
            for (const auto& m : d.m_methods)
                if (std::string_view(m.m_programmatic) == key)
                    return true;
            return false;
        }
        if (op == "get")
            return m_session.get(t, key);
        if (op == "set") {
            m_session.set(t, key, read(s_ptr, 4));
            return {};
        }
        if (op == "invoke")
            return m_session.invoke(t, key, arguments(s_ptr, 4));
        throw std::invalid_argument("unknown Lua host operation");
    }
    static int callback(lua_State* s_ptr) {
        auto* self_ptr = static_cast<CImpl*>(lua_touserdata(s_ptr, lua_upvalueindex(1)));
        try {
            if (self_ptr->m_pState != s_ptr)
                throw std::logic_error("Lua coroutine host calls are unsupported");
            auto result = self_ptr->dispatch(s_ptr);
            lua_pushboolean(s_ptr, 1);
            self_ptr->push(s_ptr, result);
            return 2;
        } catch (const std::exception& e) {
            lua_pushboolean(s_ptr, 0);
            lua_pushstring(s_ptr, e.what());
            return 2;
        } catch (...) {
            lua_pushboolean(s_ptr, 0);
            lua_pushstring(s_ptr, "unknown native error");
            return 2;
        }
    }
    CValue invoke(const Array& args) {
        if (args.size() > MAX_ARRAY)
            throw std::invalid_argument("Lua argument limit");
        check_stack(m_pState, static_cast<int>(args.size()) + 8);
        for (const auto& v : args)
            push(m_pState, v);
        check(m_pState, lua_pcall(m_pState, static_cast<int>(args.size()), 1, 0));
        return read(m_pState, -1);
    }
    void getCallable(std::string_view name) {
        get_global(m_pState, global_name(name));
        if (!lua_isfunction(m_pState, -1))
            throw std::invalid_argument("expected Lua function");
    }
    struct CRoot {
        std::weak_ptr<CImpl> m_pOwner;
        int m_ref = LUA_NOREF;
        ~CRoot() {
            if (auto p_ptr = m_pOwner.lock();
                p_ptr && p_ptr->m_thread == std::this_thread::get_id())
                luaL_unref(p_ptr->m_pState, LUA_REGISTRYINDEX, m_ref);
        }
    };
};
CLuaEngine::CLuaEngine() : m_pImpl(memory::make_shared<CImpl>(nullptr)) {}
CLuaEngine::CLuaEngine(CSession& session) : m_pImpl(memory::make_shared<CImpl>(&session)) {}
CLuaEngine::~CLuaEngine() = default;
void CLuaEngine::bind(std::string_view name, CObject& object) {
    m_pImpl->onThread();
    CStackRestore restore(m_pImpl->m_pState);
    auto key = binding_name(name);
    m_pImpl->push(m_pImpl->m_pState, m_pImpl->m_session.bind(object));
    set_global(m_pImpl->m_pState, key);
}
void CLuaEngine::bind(std::string_view name, const CObject& object) {
    m_pImpl->onThread();
    CStackRestore restore(m_pImpl->m_pState);
    auto key = binding_name(name);
    m_pImpl->push(m_pImpl->m_pState, m_pImpl->m_session.bind(object));
    set_global(m_pImpl->m_pState, key);
}
void CLuaEngine::bindListItem(std::string_view name, const CListBase& list, std::int32_t index) {
    if (!list.validId(index))
        throw std::invalid_argument("invalid list item");
    m_pImpl->onThread();
    CStackRestore restore(m_pImpl->m_pState);
    auto key = binding_name(name);
    m_pImpl->push(m_pImpl->m_pState, CListToken{&list, index});
    set_global(m_pImpl->m_pState, key);
}
CValue CLuaEngine::evaluate(std::string_view source) {
    m_pImpl->onThread();
    auto* s_ptr = m_pImpl->m_pState;
    CStackRestore restore(s_ptr);
    check(s_ptr, luaL_loadbufferx(s_ptr, source.data(), source.size(), "lo6rs script", "t"));
    check(s_ptr, lua_pcall(s_ptr, 0, 1, 0));
    return m_pImpl->read(s_ptr, -1);
}
CValue CLuaEngine::callGlobal(std::string_view name, const Array& args) {
    m_pImpl->onThread();
    CStackRestore restore(m_pImpl->m_pState);
    m_pImpl->getCallable(name);
    return m_pImpl->invoke(args);
}
bool CLuaEngine::hasGlobalCallable(std::string_view name) {
    m_pImpl->onThread();
    CStackRestore restore(m_pImpl->m_pState);
    get_global(m_pImpl->m_pState, global_name(name));
    return lua_isfunction(m_pImpl->m_pState, -1);
}
CSession::Callable CLuaEngine::retainGlobalCallable(std::string_view name) {
    m_pImpl->onThread();
    CStackRestore restore(m_pImpl->m_pState);
    m_pImpl->getCallable(name);
    auto root_ptr = memory::make_shared<CImpl::CRoot>();
    root_ptr->m_pOwner = m_pImpl;
    root_ptr->m_ref = luaL_ref(m_pImpl->m_pState, LUA_REGISTRYINDEX);
    return CSession::retainCallable([root_ptr](const Array& args) -> CValue {
        auto p_ptr = root_ptr->m_pOwner.lock();
        if (!p_ptr)
            throw std::runtime_error("Lua engine expired");
        p_ptr->onThread();
        CStackRestore restore(p_ptr->m_pState);
        lua_rawgeti(p_ptr->m_pState, LUA_REGISTRYINDEX, root_ptr->m_ref);
        return p_ptr->invoke(args);
    });
}
void CLuaEngine::bindHostCallable(std::string name, CSession::Callable callable) {
    m_pImpl->onThread();
    (void)global_name(name);
    m_pImpl->m_hostCallables.bind(std::move(name), std::move(callable));
}
} // namespace lo6rs::scripting
