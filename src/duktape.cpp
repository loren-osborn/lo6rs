#include <lo6rs/duktape.hpp>
#include <thread>
#ifdef LO6RS_DUKTAPE_DEBIAN_ABI
// Narrow public C API declarations for Debian's Duktape 2.7 Linux ABI only.
// See https://duktape.org/api.html and https://wiki.duktape.org/apictypes.
// Normal builds use the upstream development header instead.
extern "C" {
struct duk_hthread;
using duk_context = duk_hthread;
using duk_ret_t = int;
using duk_idx_t = int;
using duk_c_function = duk_ret_t (*)(duk_context*);
using duk_alloc_function = void* (*)(void*, std::size_t);
using duk_realloc_function = void* (*)(void*, void*, std::size_t);
using duk_free_function = void (*)(void*, void*);
using duk_fatal_function = void (*)(void*, const char*);
duk_context* duk_create_heap(duk_alloc_function, duk_realloc_function, duk_free_function, void*,
                             duk_fatal_function);
void duk_destroy_heap(duk_context*);
int duk_get_global_string(duk_context*, const char*);
int duk_put_global_string(duk_context*, const char*);
int duk_push_c_function(duk_context*, duk_c_function, int);
int duk_pcall(duk_context*, int);
void duk_push_number(duk_context*, double);
void duk_push_boolean(duk_context*, int);
void duk_push_null(duk_context*);
const char* duk_push_lstring(duk_context*, const char*, std::size_t);
int duk_push_array(duk_context*);
int duk_put_prop_index(duk_context*, int, unsigned int);
int duk_is_array(duk_context*, int);
std::size_t duk_get_length(duk_context*, int);
int duk_get_prop_index(duk_context*, int, unsigned int);
int duk_check_stack(duk_context*, int);
int duk_get_top(duk_context*);
void duk_set_top(duk_context*, int);
void duk_pop(duk_context*);
int duk_is_number(duk_context*, int);
int duk_is_boolean(duk_context*, int);
int duk_is_string(duk_context*, int);
int duk_is_null(duk_context*, int);
int duk_is_undefined(duk_context*, int);
double duk_get_number(duk_context*, int);
int duk_get_boolean(duk_context*, int);
const char* duk_get_lstring(duk_context*, int, std::size_t*);
const char* duk_safe_to_lstring(duk_context*, int, std::size_t*);
}
#else
#include <duktape.h>
#endif
namespace lo6rs::scripting {
namespace {
// Duktape's C callbacks do not report allocation sizes when freeing. Keep
// the size in an aligned prefix; never let a C++ exception cross the C ABI.
struct alignas(std::max_align_t) HeapHeader {
    std::size_t size;
};
void* heap_allocate(void*, std::size_t n) noexcept {
    if (!n || n > std::numeric_limits<std::size_t>::max() - sizeof(HeapHeader))
        return nullptr;
    try {
        auto raw =
            static_cast<std::byte*>(memory::allocate(n + sizeof(HeapHeader), alignof(HeapHeader)));
        std::memcpy(raw, &n, sizeof(n));
        return raw + sizeof(HeapHeader);
    } catch (...) {
        return nullptr;
    }
}
void heap_free(void*, void* p) noexcept {
    if (!p)
        return;
    auto raw = static_cast<std::byte*>(p) - sizeof(HeapHeader);
    std::size_t n;
    std::memcpy(&n, raw, sizeof(n));
    memory::deallocate(raw, n + sizeof(HeapHeader), alignof(HeapHeader));
}
void* heap_reallocate(void* user, void* p, std::size_t n) noexcept {
    if (!p)
        return heap_allocate(user, n);
    if (!n) {
        heap_free(user, p);
        return nullptr;
    }
    std::size_t old;
    std::memcpy(&old, static_cast<std::byte*>(p) - sizeof(HeapHeader), sizeof(old));
    if (n == old)
        return p;
    auto next = heap_allocate(user, n);
    if (!next)
        return nullptr;
    std::memcpy(next, p, std::min(n, old));
    heap_free(user, p);
    return next;
}
constexpr std::string_view bootstrap = R"JS(
(function(global, describe, get, set, invoke, generic, bitfield, hostCall) {
    'use strict';
    var objects=[], lists=[];
    function checked(r) { if (r[0]==='error') throw new Error(r[1]); return r; }
    function wrap(id) {
        if (objects[id]) return objects[id];
        var d=checked(describe(id))[1], o=Object.create(null);
        d[0].forEach(function(n) {
            // Recovered keys may coincide with a declared method. Preserve
            // method dispatch; lo6rsProperties gives explicit typed access.
            if(d[1].indexOf(n)>=0)return;
            Object.defineProperty(o,n,{enumerable:true,
                get:function(){return unpack(get(id,n));},
                set:function(v){var p=pack(v);checked(set(id,n,p[0],p[1]));}});
        });
        d[1].forEach(function(n) {
            Object.defineProperty(o,n,{enumerable:true,value:function(){
                var a=[id,n]; for(var i=0;i<arguments.length;i++){var p=pack(arguments[i]);a.push(p[0],p[1]);}
                return unpack(invoke.apply(null,a));
            }});
        });
        objects[id]=o;return Object.preventExtensions(o);
    }
    function list(id) { if(!lists[id]) lists[id]=Object.freeze(Object.create(null));return lists[id]; }
    function pack(v,depth) {
        depth=depth||0;if(depth>=64)throw new TypeError("array nesting limit");
        if(v===null||v===undefined)return ['null',null];
        var t=typeof v;if(t==='number'||t==='boolean'||t==='string')return [t,v];
        var i=objects.indexOf(v);if(i>=0)return ['object',i];
        i=lists.indexOf(v);if(i>=0)return ['list',i];
        if(Array.isArray(v)){if(v.length>65536)throw new RangeError('array length limit');var a=[];for(var j=0;j<v.length;j++)a.push(pack(v[j],depth+1));return ['array',a];}
        throw new TypeError('not a reflected value');
    }
    function unpack(r) { checked(r);if(r[0]==='object')return wrap(r[1]);if(r[0]==='list')return list(r[1]);if(r[0]==='array')return r[1].map(unpack);return r[1]; }
    function objectId(o) { var i=objects.indexOf(o); if(i<0) throw new TypeError('expected reflected object'); return i; }
    global.lo6rsProperties=Object.freeze({
        get:function(o,k){return unpack(get(objectId(o),k));},
        set:function(o,k,v){var p=pack(v);return unpack(set(objectId(o),k,p[0],p[1]));}
    });
    global.lo6rsGeneric=Object.freeze({
        keys:function(o){return unpack(generic('keys',objectId(o)));},
        get:function(o,k){return unpack(generic('get',objectId(o),k));},
        set:function(o,k,v){return unpack(generic('set',objectId(o),k,v));},
        add:function(o,k,v){return unpack(generic('add',objectId(o),k,v));},
        erase:function(o,k){return unpack(generic('erase',objectId(o),k));}
    });
    global.lo6rsBitfield=Object.freeze({
        get:function(o,p,f){return unpack(bitfield('get',objectId(o),p,f));},
        set:function(o,p,f,v){var a=pack(v);return unpack(bitfield('set',objectId(o),p,f,a[0],a[1]));}
    });
    global.lo6rsHost=Object.freeze({call:function(name){
        var args=pack(Array.prototype.slice.call(arguments,1));
        return unpack(hostCall(name,args[0],args[1]));
    }});
    // Keep retained functions private to this bootstrap closure, independently
    // of later global rebinding. Trusted scripts are not a security boundary.
    var retained=Object.create(null);
    Object.defineProperty(global,'__lo6rs_capture',{value:function(name,id){
        var fn=global[name];if(typeof fn!=='function')throw new TypeError('not a callable global');
        retained[id]=fn;
    }});
    Object.defineProperty(global,'__lo6rs_release',{value:function(id){delete retained[id];}});
    Object.defineProperty(global,'__lo6rs_call_retained',{value:function(id,args){
        var fn=retained[id];if(typeof fn!=='function')throw new TypeError('invalid retained callable');
        return pack(fn.apply(undefined,unpack(args)));
    }});
    global.__lo6rs_has_callable=function(name){return typeof global[name]==='function';};
    global.__lo6rs_wrap=wrap;global.__lo6rs_list=list;
    global.__lo6rs_call=function(name,args){
        var fn=global[name];if(typeof fn!=='function')throw new TypeError('not a callable global');
        return pack(fn.apply(undefined,unpack(args)));
    };
})(this,__lo6rs_describe,__lo6rs_get,__lo6rs_set,__lo6rs_invoke,__lo6rs_generic,__lo6rs_bitfield,__lo6rs_host_call);
)JS";
void push_string(duk_context* c, std::string_view s) {
    duk_push_lstring(c, s.data(), s.size());
}
std::string get_string(duk_context* c, int i) {
    if (!duk_is_string(c, i))
        throw std::invalid_argument("expected string");
    std::size_t n{};
    auto p = duk_get_lstring(c, i, &n);
    return {p, n};
}
std::size_t get_id(duk_context* c, int i) {
    if (!duk_is_number(c, i))
        throw std::invalid_argument("expected token");
    auto v = duk_get_number(c, i);
    if (!std::isfinite(v) || v < 0 || v > 9007199254740991.0 || std::trunc(v) != v ||
        static_cast<long double>(v) >
            static_cast<long double>(std::numeric_limits<std::size_t>::max()))
        throw std::invalid_argument("invalid token");
    return static_cast<std::size_t>(v);
}
void push_pair(duk_context* c, std::string_view tag, std::string_view text) {
    auto a = duk_push_array(c);
    push_string(c, tag);
    duk_put_prop_index(c, a, 0);
    push_string(c, text);
    duk_put_prop_index(c, a, 1);
}
struct StackRestore {
    duk_context* c;
    int top;
    ~StackRestore() {
        duk_set_top(c, top);
    }
};
void check_call(duk_context* c, int n) {
    if (duk_pcall(c, n)) {
        std::size_t len{};
        auto p = duk_safe_to_lstring(c, -1, &len);
        throw std::runtime_error(std::string(p, len));
    }
}
} // namespace
struct DuktapeEngine::Impl {
    duk_context* ctx{};
    Session owned_session;
    Session& session;
    memory::Vector<ListToken> list_tokens;
    memory::UnorderedMap<std::string, Session::Callable> host_callables;
    // Permanent runtime descriptors may own callables, but must never extend
    // the engine's lifetime or dereference a destroyed heap.
    struct Lifetime {
        Impl* engine;
        std::thread::id owner;
    };
    std::shared_ptr<Lifetime> lifetime =
        memory::make_shared<Lifetime>(Lifetime{this, std::this_thread::get_id()});
    std::uint64_t next_retained = 1;
    struct Retained {
        std::weak_ptr<Lifetime> lifetime;
        std::thread::id owner;
        std::uint32_t id = 0;
        ~Retained() {
            // Destruction on another thread cannot enter the engine. Its
            // remaining root will be reclaimed with the heap instead.
            if (id && std::this_thread::get_id() == owner)
                if (auto live = lifetime.lock(); live && live->engine)
                    live->engine->release_retained(id);
        }
        Value invoke(const Array& args) const {
            if (std::this_thread::get_id() != owner)
                throw std::logic_error("retained callable used on another thread");
            auto live = lifetime.lock();
            if (!live || !live->engine)
                throw std::runtime_error("retained script engine expired");
            return live->engine->call_retained(id, args);
        }
    };
    static auto& instances() {
        static thread_local memory::UnorderedMap<duk_context*, Impl*> map;
        return map;
    }
    explicit Impl(Session* external = nullptr) : session(external ? *external : owned_session) {
        ctx = duk_create_heap(&heap_allocate, &heap_reallocate, &heap_free, nullptr, nullptr);
        if (!ctx)
            throw std::bad_alloc();
        try {
            instances().emplace(ctx, this);
            register_native("__lo6rs_describe", &describe);
            register_native("__lo6rs_get", &get);
            register_native("__lo6rs_set", &set);
            register_native("__lo6rs_invoke", &invoke);
            register_native("__lo6rs_generic", &generic);
            register_native("__lo6rs_bitfield", &bitfield);
            register_native("__lo6rs_host_call", &host_call);
            (void)evaluate(bootstrap);
        } catch (...) {
            instances().erase(ctx);
            duk_destroy_heap(ctx);
            throw;
        }
    }
    ~Impl() {
        // Invalidate all external callables before destroying any heap roots.
        lifetime->engine = nullptr;
        instances().erase(ctx);
        duk_destroy_heap(ctx);
    }
    void register_native(const char* n, duk_c_function fn) {
        duk_push_c_function(ctx, fn, -1);
        duk_put_global_string(ctx, n);
    }
    std::size_t list_id(ListToken t) {
        auto i = std::find(list_tokens.begin(), list_tokens.end(), t);
        if (i != list_tokens.end())
            return static_cast<std::size_t>(i - list_tokens.begin());
        list_tokens.push_back(t);
        return list_tokens.size() - 1;
    }
    void push_value(duk_context* c, const Value& v, std::size_t depth = 0) {
        if (depth >= 64 || !duk_check_stack(c, 8))
            throw std::invalid_argument("array nesting limit");
        auto a = duk_push_array(c);
        std::visit(
            [&](const auto& x) {
                using T = std::decay_t<decltype(x)>;
                if constexpr (std::same_as<T, std::monostate>) {
                    push_string(c, "null");
                    duk_put_prop_index(c, a, 0);
                    duk_push_null(c);
                } else if constexpr (std::same_as<T, bool>) {
                    push_string(c, "boolean");
                    duk_put_prop_index(c, a, 0);
                    duk_push_boolean(c, x);
                } else if constexpr (std::same_as<T, double>) {
                    push_string(c, "number");
                    duk_put_prop_index(c, a, 0);
                    duk_push_number(c, x);
                } else if constexpr (std::same_as<T, std::string>) {
                    push_string(c, "string");
                    duk_put_prop_index(c, a, 0);
                    push_string(c, x);
                } else if constexpr (std::same_as<T, ObjectToken>) {
                    push_string(c, "object");
                    duk_put_prop_index(c, a, 0);
                    duk_push_number(c, static_cast<double>(x.id));
                } else if constexpr (std::same_as<T, ListToken>) {
                    push_string(c, "list");
                    duk_put_prop_index(c, a, 0);
                    duk_push_number(c, static_cast<double>(list_id(x)));
                } else {
                    if (x.size() > 65536)
                        throw std::invalid_argument("array length limit");
                    push_string(c, "array");
                    duk_put_prop_index(c, a, 0);
                    auto arr = duk_push_array(c);
                    unsigned i = 0;
                    for (auto& item : x) {
                        push_value(c, item, depth + 1);
                        duk_put_prop_index(c, arr, i++);
                    }
                }
            },
            v);
        duk_put_prop_index(c, a, 1);
    }
    Value read_value(duk_context* c, int i, std::size_t depth = 0) {
        if (depth >= 64 || !duk_check_stack(c, 8))
            throw std::invalid_argument("array nesting limit");
        auto tag = get_string(c, i);
        int j = i + 1;
        if (tag == "null")
            return std::monostate{};
        if (tag == "boolean" && duk_is_boolean(c, j))
            return bool(duk_get_boolean(c, j));
        if (tag == "number" && duk_is_number(c, j))
            return duk_get_number(c, j);
        if (tag == "string")
            return get_string(c, j);
        if (tag == "object")
            return ObjectToken{get_id(c, j)};
        if (tag == "list")
            return list_tokens.at(get_id(c, j));
        if (tag == "array" && duk_is_array(c, j)) {
            auto n = duk_get_length(c, j);
            if (n > 65536)
                throw std::invalid_argument("array length limit");
            Array values;
            values.reserve(n);
            for (unsigned k = 0; k < n; ++k) {
                StackRestore restore{c, duk_get_top(c)};
                auto pair = duk_get_top(c);
                duk_get_prop_index(c, j, k);
                if (!duk_is_array(c, pair) || duk_get_length(c, pair) != 2)
                    throw std::invalid_argument("invalid array item");
                duk_get_prop_index(c, pair, 0);
                duk_get_prop_index(c, pair, 1);
                values.push_back(read_value(c, pair + 1, depth + 1));
            }
            return values;
        }
        throw std::invalid_argument("invalid script value");
    }
    template <class F> static duk_ret_t protect(duk_context* c, F fn) {
        int top = duk_get_top(c);
        try {
            fn(*instances().at(c), top);
            return 1;
        } catch (const std::exception& e) {
            duk_set_top(c, top);
            push_pair(c, "error", e.what());
            return 1;
        } catch (...) {
            duk_set_top(c, top);
            push_pair(c, "error", "native exception");
            return 1;
        }
    }
    static duk_ret_t describe(duk_context* c) {
        return protect(c, [&](Impl& i, int n) {
            if (n != 1)
                throw std::invalid_argument("describe argument count");
            auto d = i.session.describe({get_id(c, 0)});
            auto a = duk_push_array(c);
            push_string(c, "description");
            duk_put_prop_index(c, a, 0);
            auto payload = duk_push_array(c);
            auto fields = duk_push_array(c);
            unsigned j = 0;
            for (auto& p : d.properties) {
                push_string(c, p.programmatic);
                duk_put_prop_index(c, fields, j++);
            }
            duk_put_prop_index(c, payload, 0);
            auto methods = duk_push_array(c);
            j = 0;
            for (auto& m : d.methods) {
                push_string(c, m.programmatic);
                duk_put_prop_index(c, methods, j++);
            }
            duk_put_prop_index(c, payload, 1);
            duk_put_prop_index(c, a, 1);
        });
    }
    static duk_ret_t get(duk_context* c) {
        return protect(c, [&](Impl& i, int n) {
            if (n != 2)
                throw std::invalid_argument("get argument count");
            i.push_value(c, i.session.get({get_id(c, 0)}, get_string(c, 1)));
        });
    }
    static duk_ret_t set(duk_context* c) {
        return protect(c, [&](Impl& i, int n) {
            if (n != 4)
                throw std::invalid_argument("set argument count");
            i.session.set({get_id(c, 0)}, get_string(c, 1), i.read_value(c, 2));
            i.push_value(c, std::monostate{});
        });
    }
    static duk_ret_t invoke(duk_context* c) {
        return protect(c, [&](Impl& i, int n) {
            if (n < 2 || n % 2)
                throw std::invalid_argument("invoke argument count");
            std::vector<Value> args;
            for (int j = 2; j < n; j += 2)
                args.push_back(i.read_value(c, j));
            i.push_value(c, i.session.invoke({get_id(c, 0)}, get_string(c, 1), args));
        });
    }
    static duk_ret_t generic(duk_context* c) {
        return protect(c, [&](Impl& i, int n) {
            if (n < 2)
                throw std::invalid_argument("generic argument count");
            auto op = get_string(c, 0);
            ObjectToken token{get_id(c, 1)};
            if (op == "keys" && n == 2) {
                Array keys;
                for (auto& key : i.session.generic_keys(token))
                    keys.emplace_back(std::move(key));
                i.push_value(c, keys);
                return;
            }
            if (op == "get" && n == 3) {
                i.push_value(c, i.session.generic_get(token, get_string(c, 2)));
                return;
            }
            if (op == "set" && n == 4)
                i.session.generic_set(token, get_string(c, 2), get_string(c, 3));
            else if (op == "add" && n == 4)
                i.session.generic_add(token, get_string(c, 2), get_string(c, 3));
            else if (op == "erase" && n == 3)
                i.session.generic_erase(token, get_string(c, 2));
            else
                throw std::invalid_argument("invalid generic operation or argument count");
            i.push_value(c, std::monostate{});
        });
    }
    static duk_ret_t bitfield(duk_context* c) {
        return protect(c, [&](Impl& i, int n) {
            if (n != 4 && n != 6)
                throw std::invalid_argument("bitfield argument count");
            auto op = get_string(c, 0);
            ObjectToken token{get_id(c, 1)};
            auto property = get_string(c, 2), member = get_string(c, 3);
            if (op == "get" && n == 4)
                i.push_value(c, i.session.get_bitfield(token, property, member));
            else if (op == "set" && n == 6) {
                i.session.set_bitfield(token, property, member, i.read_value(c, 4));
                i.push_value(c, std::monostate{});
            } else
                throw std::invalid_argument("invalid bitfield operation");
        });
    }
    static duk_ret_t host_call(duk_context* c) {
        return protect(c, [&](Impl& i, int n) {
            if (n != 3)
                throw std::invalid_argument("host call argument count");
            auto found = i.host_callables.find(get_string(c, 0));
            if (found == i.host_callables.end())
                throw std::invalid_argument("host callable not exposed");
            auto args = i.read_value(c, 1);
            auto array = std::get_if<Array>(&args);
            if (!array)
                throw std::invalid_argument("expected host call argument array");
            i.push_value(c, found->second(*array));
        });
    }
    Value evaluate(std::string_view code) {
        StackRestore restore{ctx, duk_get_top(ctx)};
        duk_get_global_string(ctx, "eval");
        push_string(ctx, code);
        check_call(ctx, 1);
        if (duk_is_number(ctx, -1))
            return duk_get_number(ctx, -1);
        if (duk_is_boolean(ctx, -1))
            return bool(duk_get_boolean(ctx, -1));
        if (duk_is_string(ctx, -1))
            return get_string(ctx, -1);
        if (duk_is_null(ctx, -1) || duk_is_undefined(ctx, -1))
            return std::monostate{};
        throw std::invalid_argument("evaluation result is not a primitive");
    }
    static void validate_callable_name(std::string_view name) {
        if (name.empty() || name.find('\0') != std::string_view::npos ||
            name.starts_with("__lo6rs_"))
            throw std::invalid_argument("invalid callable name");
    }
    bool has_global_callable(std::string_view name) {
        validate_callable_name(name);
        StackRestore restore{ctx, duk_get_top(ctx)};
        duk_get_global_string(ctx, "__lo6rs_has_callable");
        push_string(ctx, name);
        check_call(ctx, 1);
        if (!duk_is_boolean(ctx, -1))
            throw std::invalid_argument("invalid callable query result");
        return bool(duk_get_boolean(ctx, -1));
    }
    Value call_global(std::string_view name, const Array& args) {
        validate_callable_name(name);
        StackRestore restore{ctx, duk_get_top(ctx)};
        duk_get_global_string(ctx, "__lo6rs_call");
        push_string(ctx, name);
        push_value(ctx, Value(args));
        check_call(ctx, 2);
        return read_callable_result();
    }
    Value read_callable_result() {
        auto pair = duk_get_top(ctx) - 1;
        if (!duk_is_array(ctx, pair) || duk_get_length(ctx, pair) != 2)
            throw std::invalid_argument("invalid callable result");
        duk_get_prop_index(ctx, pair, 0);
        duk_get_prop_index(ctx, pair, 1);
        return read_value(ctx, pair + 1);
    }
    Session::Callable retain_global_callable(std::string_view name) {
        validate_callable_name(name);
        if (std::this_thread::get_id() != lifetime->owner)
            throw std::logic_error("retained callable created on another thread");
        if (next_retained > std::numeric_limits<std::uint32_t>::max())
            throw std::overflow_error("retained callable identity exhausted");
        auto handle = memory::make_shared<Retained>();
        handle->lifetime = lifetime;
        handle->owner = lifetime->owner;
        const auto id = static_cast<std::uint32_t>(next_retained++);
        // Allocate the native callable before rooting the engine function.
        Session::Callable callable = [handle](const Array& args) { return handle->invoke(args); };
        StackRestore restore{ctx, duk_get_top(ctx)};
        duk_get_global_string(ctx, "__lo6rs_capture");
        push_string(ctx, name);
        duk_push_number(ctx, id);
        check_call(ctx, 2);
        handle->id = id;
        return callable;
    }
    void release_retained(std::uint32_t id) noexcept {
        try {
            StackRestore restore{ctx, duk_get_top(ctx)};
            duk_get_global_string(ctx, "__lo6rs_release");
            duk_push_number(ctx, id);
            check_call(ctx, 1);
        } catch (...) {
            // No exceptions from callable destruction. A failed cleanup root
            // remains confined to this heap and is freed at engine teardown.
        }
    }
    Value call_retained(std::uint32_t id, const Array& args) {
        StackRestore restore{ctx, duk_get_top(ctx)};
        duk_get_global_string(ctx, "__lo6rs_call_retained");
        duk_push_number(ctx, id);
        push_value(ctx, Value(args));
        check_call(ctx, 2);
        return read_callable_result();
    }
    void bind_global(std::string_view name, const char* helper, std::size_t id) {
        if (name.empty() || name.find('\0') != std::string_view::npos ||
            name.starts_with("__lo6rs_") || name == "lo6rsGeneric" || name == "lo6rsBitfield" ||
            name == "lo6rsHost" || name == "lo6rsProperties")
            throw std::invalid_argument("invalid global name");
        StackRestore restore{ctx, duk_get_top(ctx)};
        duk_get_global_string(ctx, helper);
        duk_push_number(ctx, static_cast<double>(id));
        check_call(ctx, 1);
        duk_put_global_string(ctx, std::string(name).c_str());
    }
};
DuktapeEngine::DuktapeEngine() : impl_(memory::make_unique<Impl>()) {}
DuktapeEngine::DuktapeEngine(Session& session) : impl_(memory::make_unique<Impl>(&session)) {}
DuktapeEngine::~DuktapeEngine() = default;
void DuktapeEngine::bind(std::string_view name, CObject& o) {
    impl_->bind_global(name, "__lo6rs_wrap", impl_->session.bind(o).id);
}
void DuktapeEngine::bind(std::string_view name, const CObject& o) {
    impl_->bind_global(name, "__lo6rs_wrap", impl_->session.bind(o).id);
}
void DuktapeEngine::bind_list_item(std::string_view name, const CListBase& list,
                                   std::int32_t index) {
    if (!list.valid_id(index))
        throw std::invalid_argument("invalid list item");
    impl_->bind_global(name, "__lo6rs_list", impl_->list_id({&list, index}));
}
Value DuktapeEngine::evaluate(std::string_view source) {
    return impl_->evaluate(source);
}
Value DuktapeEngine::call_global(std::string_view name, const Array& args) {
    return impl_->call_global(name, args);
}
bool DuktapeEngine::has_global_callable(std::string_view name) {
    return impl_->has_global_callable(name);
}
Session::Callable DuktapeEngine::retain_global_callable(std::string_view name) {
    return impl_->retain_global_callable(name);
}
void DuktapeEngine::bind_host_callable(std::string name, Session::Callable callable) {
    Impl::validate_callable_name(name);
    if (!callable || !impl_->host_callables.emplace(std::move(name), std::move(callable)).second)
        throw std::invalid_argument("empty or duplicate host callable");
}
} // namespace lo6rs::scripting
