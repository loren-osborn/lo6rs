// Research only. Build with the matching official Lua 5.4 SDK.
// Narrow trusted probe, not an adapter or public token/lifetime API.
#include <lo6rs/script_class_declarations.hpp>
#include <lo6rs/tree.hpp>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::scripting;
#define CHECK(...) do { if (!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while (false)
#define THROWS(...) do { bool caught = false; try { (void)(__VA_ARGS__); } catch (const std::exception&) { caught = true; } CHECK(caught); } while (false)
struct LuaDecision : CObject {
    virtual int decide(int energy) const = 0;
    LO6RS_DECLARE_CLASS(LuaDecision, CObject);
};
LO6RS_BEGIN_CLASS(LuaDecision, "Lua decision")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X) \
    X(required, int, decide, "decide", ([[maybe_unused]] int energy), const, (energy), \
      "Decide", { throw std::logic_error("unknown decision"); }, integer_type<int>(0, 10), \
      parameter("energy", integer_type<int>(0, 100)))
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
struct StackRestore {
    lua_State* state;
    int top;
    explicit StackRestore(lua_State* s) : state(s), top(lua_gettop(s)) {}
    ~StackRestore() { lua_settop(state, top); }
};
struct Probe : std::enable_shared_from_this<Probe> {
    std::shared_ptr<CSession> session = std::make_shared<CSession>();
    lua_State* state = luaL_newstate();
    std::unique_ptr<CClassDeclarations> declarations;
    Probe() { if (!state) throw std::bad_alloc(); luaL_openlibs(state); }
    ~Probe() { lua_close(state); }
    static std::string string(lua_State* s, int i) {
        if (lua_type(s, i) != LUA_TSTRING) throw std::invalid_argument("expected string");
        std::size_t n{};
        auto text = lua_tolstring(s, i, &n);
        return {text, n};
    }
    static CValue read(lua_State* s, int i, unsigned depth = 0) {
        if (depth > 16) throw std::invalid_argument("too deeply nested table");
        switch (lua_type(s, i)) {
        case LUA_TNIL: return {};
        case LUA_TBOOLEAN: return lua_toboolean(s, i) != 0;
        case LUA_TNUMBER: {
            if (lua_isinteger(s, i)) {
                auto n = lua_tointeger(s, i);
                if (n < -9007199254740991LL || n > 9007199254740991LL)
                    throw std::out_of_range("integer outside shared safe-number range");
            }
            return lua_tonumber(s, i);
        }
        case LUA_TSTRING: return string(s, i);
        case LUA_TTABLE: {
            StackRestore restore(s);
            auto absolute = lua_absindex(s, i);
            auto size = lua_rawlen(s, absolute);
            if (size > 256) throw std::invalid_argument("oversized table");
            Array values;
            for (decltype(size) n = 1; n <= size; ++n) {
                lua_rawgeti(s, absolute, static_cast<lua_Integer>(n));
                values.push_back(read(s, -1, depth + 1));
                lua_pop(s, 1);
            }
            return values;
        }
        default: throw std::invalid_argument("unsupported probe value");
        }
    }
    static void push(lua_State* s, const CValue& v) {
        if (std::holds_alternative<std::monostate>(v)) lua_pushnil(s);
        else if (auto b = std::get_if<bool>(&v)) lua_pushboolean(s, *b);
        else if (auto n = std::get_if<double>(&v)) lua_pushnumber(s, *n);
        else if (auto text = std::get_if<std::string>(&v)) lua_pushlstring(s, text->data(), text->size());
        else if (auto t = std::get_if<CObjectToken>(&v)) lua_pushinteger(s, static_cast<lua_Integer>(t->id));
        else throw std::invalid_argument("unsupported probe argument");
    }
    static CObjectToken token(lua_State* s) {
        int valid{};
        auto n = lua_tointegerx(s, 1, &valid);
        if (!valid || n < 0) throw std::invalid_argument("invalid probe object token");
        return {static_cast<std::size_t>(n)};
    }
    void check(int status) {
        if (status != LUA_OK) {
            const auto* text = lua_tostring(state, -1);
            throw std::runtime_error(text ? text : "Lua error");
        }
    }
    CValue evaluate(const char* code) {
        StackRestore restore(state);
        check(luaL_loadstring(state, code));
        check(lua_pcall(state, 0, 1, 0));
        return read(state, -1);
    }
    struct Root {
        std::weak_ptr<Probe> owner;
        int ref = LUA_NOREF;
        ~Root() { if (auto p = owner.lock()) luaL_unref(p->state, LUA_REGISTRYINDEX, ref); }
    };
    CSession::Callable retain(std::string_view name) {
        StackRestore restore(state);
        lua_getglobal(state, std::string(name).c_str());
        if (!lua_isfunction(state, -1)) throw std::invalid_argument("expected Lua function");
        auto root = std::make_shared<Root>();
        root->owner = weak_from_this();
        root->ref = luaL_ref(state, LUA_REGISTRYINDEX);
        return [root](const Array& args) -> CValue {
            auto p = root->owner.lock();
            if (!p) throw std::runtime_error("Lua probe expired");
            StackRestore restore(p->state);
            lua_rawgeti(p->state, LUA_REGISTRYINDEX, root->ref);
            for (const auto& v : args) push(p->state, v);
            p->check(lua_pcall(p->state, static_cast<int>(args.size()), 1, 0));
            return read(p->state, -1);
        };
    }
    // Report ordinary errors as return values. Lua's assert raises on the
    // script side rather than invoking lua_error across C++ frames here.
    template <int operation> static int host(lua_State* s) {
        try {
            auto& p = *static_cast<Probe*>(lua_touserdata(s, lua_upvalueindex(1)));
            if constexpr (operation == 0) {
                auto name = std::string(p.declarations->define(std::get<Array>(read(s, 1))).name().m_programmatic);
                push(s, CValue(name));
            } else if constexpr (operation == 1) {
                push(s, p.session->get(token(s), string(s, 2)));
            } else {
                p.session->set(token(s), string(s, 2), read(s, 3));
                lua_pushboolean(s, 1);
            }
            return 1;
        } catch (const std::exception& e) {
            lua_pushnil(s);
            lua_pushstring(s, e.what());
            return 2;
        }
    }
    void bind(const char* name, lua_CFunction fn) {
        lua_pushlightuserdata(state, this);
        lua_pushcclosure(state, fn, 1);
        lua_setglobal(state, name);
    }
    void initialize() {
        declarations = std::make_unique<CClassDeclarations>(session, [weak = weak_from_this()](std::string_view n) {
            auto p = weak.lock();
            if (!p) throw std::runtime_error("Lua probe expired");
            return p->retain(n);
        });
        declarations->allow_base(LuaDecision::GetStaticClassInfo());
        declarations->allowType<int>("bounded", [](CSession& s, const std::optional<CValue>& v) {
            auto type = integer_type<int>(0, 100);
            return v ? integer_type<int>(0, 100, lo6rs::memory::any_cast<int>(s.decodeValue(*type, *v))) : type;
        });
        bind("defineClass", host<0>);
        bind("get", host<1>);
        bind("set", host<2>);
    }
};
int main() {
    try {
        auto engine = std::make_shared<Probe>();
        engine->initialize();
        auto session = engine->session;
        CHECK(std::get<std::string>(engine->evaluate(R"LUA(
            local offset = 1
            function decide(self, energy)
                if energy == 99 then assert(set(self, 'threshold', 0)) end
                return energy < assert(get(self, 'threshold')) and offset or offset + 1
            end
            return assert(defineClass({'LuaGrazer','Lua grazer','LuaDecision',
                {{'threshold','Threshold','bounded',{10},{}}}, {}, {{'decide','decide'}}}))
        )LUA")) == "LuaGrazer");
        const CClassInfo* descriptor = nullptr;
        for (auto c : class_registry()) if (c->name().m_programmatic == "LuaGrazer") descriptor = c;
        CHECK(descriptor);
        auto object = descriptor->create();
        auto& native = dynamic_cast<LuaDecision&>(*object);
        CHECK(native.decide(15) == 2);
        auto token = session->bind(native);
        session->set(token, "threshold", 30.0);
        CHECK(native.decide(15) == 1);
        THROWS(native.decide(99));
        CHECK(std::get<double>(session->get(token, "threshold")) == 30);
        THROWS(native.decide(101));
        THROWS(engine->evaluate("return assert(defineClass({'BadLua','Bad Lua','LuaDecision',{{'threshold','Threshold','bounded',{101},{}}},{},{{'decide','decide'}}}))"));
        engine->evaluate("decide = function() return 9 end; local n = 0; function counter() n=n+1; return n end");
        auto counter = engine->retain("counter");
        CHECK(std::get<double>(counter({})) == 1);
        engine->evaluate("counter = nil; collectgarbage()");
        CHECK(std::get<double>(counter({})) == 2);
        CHECK(native.decide(15) == 1);
        for (auto format : serialization::formats()) {
            std::stringstream stream;
            serialization::write_tree(stream, native, *format);
            auto restored = serialization::read_tree_strict(stream, *format);
            CHECK(&restored->GetClassInfo() == descriptor);
            CHECK(dynamic_cast<LuaDecision&>(*restored).decide(15) == 1);
            CHECK(descriptor->property("threshold").get<int>(*restored) == 30);
            std::cout << "PASS Lua-declared generated native class persistence\n";
        }
        THROWS(engine->evaluate("error('deliberate Lua error')"));
        engine.reset();
        THROWS(counter({}));
        THROWS(native.decide(15));
        std::cout << "PASS Lua class declaration, native dispatch, reflected access, const/validation, retained closure, script error and expiry\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
