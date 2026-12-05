#include <lo6rs/duktape.hpp>
#include "script_bootstrap.hpp"
#include "script/duktape_api.hpp"
#include "script/javascript_bridge.hpp"
#include <thread>

namespace lo6rs::scripting {
using namespace detail::duktape_api;
using detail::Operation;
namespace {
std::size_t get_id(duk_context* c, int i) {
    if (!duk_is_number(c, i))
        throw std::invalid_argument("expected token");
    return detail::checked_token(duk_get_number(c, i));
}
} // namespace
struct CDuktapeEngine::CImpl {
    duk_context* ctx{};
    detail::CJavaScriptBridge bridge;
    // Permanent runtime descriptors may own callables, but must never extend
    // the engine's lifetime or dereference a destroyed heap.
    struct CLifetime {
        CImpl* engine;
        std::thread::id owner;
    };
    std::shared_ptr<CLifetime> lifetime =
        memory::make_shared<CLifetime>(CLifetime{this, std::this_thread::get_id()});
    std::uint64_t next_retained = 1;
    struct CRetained {
        std::weak_ptr<CLifetime> lifetime;
        std::thread::id owner;
        std::uint32_t id = 0;
        ~CRetained() {
            // Destruction on another thread cannot enter the engine. Its
            // remaining root will be reclaimed with the heap instead.
            if (id && std::this_thread::get_id() == owner)
                if (auto live = lifetime.lock(); live && live->engine)
                    live->engine->release_retained(id);
        }
        CValue invoke(const Array& args) const {
            if (std::this_thread::get_id() != owner)
                throw std::logic_error("retained callable used on another thread");
            auto live = lifetime.lock();
            if (!live || !live->engine)
                throw std::runtime_error("retained script engine expired");
            return live->engine->call_retained(id, args);
        }
    };
    static auto& instances() {
        static thread_local memory::UnorderedMap<duk_context*, CImpl*> map;
        return map;
    }
    explicit CImpl(CSession* external = nullptr) : bridge(external) {
        ctx = duk_create_heap(&heap_allocate, &heap_reallocate, &heap_free, nullptr, nullptr);
        if (!ctx)
            throw std::bad_alloc();
        try {
            instances().emplace(ctx, this);
            register_native("__lo6rs_describe", &dispatch<Operation::DESCRIBE>);
            register_native("__lo6rs_get", &dispatch<Operation::GET>);
            register_native("__lo6rs_set", &dispatch<Operation::SET>);
            register_native("__lo6rs_invoke", &dispatch<Operation::INVOKE>);
            register_native("__lo6rs_generic", &dispatch<Operation::GENERIC>);
            register_native("__lo6rs_bitfield", &dispatch<Operation::BITFIELD>);
            register_native("__lo6rs_host_call", &dispatch<Operation::HOST_CALL>);
            (void)evaluate(detail::bootstrap);
        } catch (...) {
            instances().erase(ctx);
            duk_destroy_heap(ctx);
            throw;
        }
    }
    ~CImpl() {
        // Invalidate all external callables before destroying any heap roots.
        lifetime->engine = nullptr;
        instances().erase(ctx);
        duk_destroy_heap(ctx);
    }
    void register_native(const char* n, duk_c_function fn) {
        duk_push_c_function(ctx, fn, -1);
        duk_put_global_string(ctx, n);
    }
    void push_value(duk_context* c, const CValue& v, std::size_t depth = 0) {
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
                } else if constexpr (std::same_as<T, CObjectToken>) {
                    push_string(c, "object");
                    duk_put_prop_index(c, a, 0);
                    duk_push_number(c, static_cast<double>(x.m_id));
                } else if constexpr (std::same_as<T, CListToken>) {
                    push_string(c, "list");
                    duk_put_prop_index(c, a, 0);
                    duk_push_number(c, static_cast<double>(bridge.list_id(x)));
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
    CValue readValue(duk_context* c, int i, std::size_t depth = 0) {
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
            return CObjectToken{get_id(c, j)};
        if (tag == "list")
            return bridge.list_token(get_id(c, j));
        if (tag == "array" && duk_is_array(c, j)) {
            auto n = duk_get_length(c, j);
            if (n > 65536)
                throw std::invalid_argument("array length limit");
            Array values;
            values.reserve(n);
            for (unsigned k = 0; k < n; ++k) {
                CStackRestore restore{c, duk_get_top(c)};
                auto pair = duk_get_top(c);
                duk_get_prop_index(c, j, k);
                if (!duk_is_array(c, pair) || duk_get_length(c, pair) != 2)
                    throw std::invalid_argument("invalid array item");
                duk_get_prop_index(c, pair, 0);
                duk_get_prop_index(c, pair, 1);
                values.push_back(readValue(c, pair + 1, depth + 1));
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
    template <Operation op> static duk_ret_t dispatch(duk_context* c) {
        return dispatch_operation(c, op);
    }
    static duk_ret_t dispatch_operation(duk_context* c, Operation op) {
        return protect(c, [&](CImpl& i, int n) {
            auto result = i.bridge.operation(
                op, static_cast<std::size_t>(n),
                [&](std::size_t j) { return CObjectToken{get_id(c, static_cast<int>(j))}; },
                [&](std::size_t j) { return get_string(c, static_cast<int>(j)); },
                [&](std::size_t j) { return i.readValue(c, static_cast<int>(j)); });
            if (auto* value = std::get_if<CValue>(&result)) {
                i.push_value(c, *value);
                return;
            }
            const auto& d = std::get<CDescription>(result);
            auto a = duk_push_array(c);
            push_string(c, "description");
            duk_put_prop_index(c, a, 0);
            auto payload = duk_push_array(c);
            auto fields = duk_push_array(c);
            unsigned j = 0;
            for (auto& p : d.m_properties) {
                push_string(c, p.m_programmatic);
                duk_put_prop_index(c, fields, j++);
            }
            duk_put_prop_index(c, payload, 0);
            auto methods = duk_push_array(c);
            j = 0;
            for (auto& m : d.m_methods) {
                push_string(c, m.m_programmatic);
                duk_put_prop_index(c, methods, j++);
            }
            duk_put_prop_index(c, payload, 1);
            duk_put_prop_index(c, a, 1);
        });
    }
    CValue evaluate(std::string_view code) {
        CStackRestore restore{ctx, duk_get_top(ctx)};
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
    bool has_global_callable(std::string_view name) {
        detail::validate_name(name);
        CStackRestore restore{ctx, duk_get_top(ctx)};
        duk_get_global_string(ctx, "__lo6rs_has_callable");
        push_string(ctx, name);
        check_call(ctx, 1);
        if (!duk_is_boolean(ctx, -1))
            throw std::invalid_argument("invalid callable query result");
        return bool(duk_get_boolean(ctx, -1));
    }
    CValue call_global(std::string_view name, const Array& args) {
        detail::validate_name(name);
        CStackRestore restore{ctx, duk_get_top(ctx)};
        duk_get_global_string(ctx, "__lo6rs_call");
        push_string(ctx, name);
        push_value(ctx, CValue(args));
        check_call(ctx, 2);
        return read_callable_result();
    }
    CValue read_callable_result() {
        auto pair = duk_get_top(ctx) - 1;
        if (!duk_is_array(ctx, pair) || duk_get_length(ctx, pair) != 2)
            throw std::invalid_argument("invalid callable result");
        duk_get_prop_index(ctx, pair, 0);
        duk_get_prop_index(ctx, pair, 1);
        return readValue(ctx, pair + 1);
    }
    CSession::Callable retain_global_callable(std::string_view name) {
        detail::validate_name(name);
        if (std::this_thread::get_id() != lifetime->owner)
            throw std::logic_error("retained callable created on another thread");
        if (next_retained > std::numeric_limits<std::uint32_t>::max())
            throw std::overflow_error("retained callable identity exhausted");
        auto handle = memory::make_shared<CRetained>();
        handle->lifetime = lifetime;
        handle->owner = lifetime->owner;
        const auto id = static_cast<std::uint32_t>(next_retained++);
        // Allocate the native callable before rooting the engine function.
        CSession::Callable callable = [handle](const Array& args) { return handle->invoke(args); };
        CStackRestore restore{ctx, duk_get_top(ctx)};
        duk_get_global_string(ctx, "__lo6rs_capture");
        push_string(ctx, name);
        duk_push_number(ctx, id);
        check_call(ctx, 2);
        handle->id = id;
        return callable;
    }
    void release_retained(std::uint32_t id) noexcept {
        try {
            CStackRestore restore{ctx, duk_get_top(ctx)};
            duk_get_global_string(ctx, "__lo6rs_release");
            duk_push_number(ctx, id);
            check_call(ctx, 1);
        } catch (...) {
            // No exceptions from callable destruction. A failed cleanup root
            // remains confined to this heap and is freed at engine teardown.
        }
    }
    CValue call_retained(std::uint32_t id, const Array& args) {
        CStackRestore restore{ctx, duk_get_top(ctx)};
        duk_get_global_string(ctx, "__lo6rs_call_retained");
        duk_push_number(ctx, id);
        push_value(ctx, CValue(args));
        check_call(ctx, 2);
        return read_callable_result();
    }
    void bind_global(std::string_view name, const char* helper, std::size_t id) {
        detail::validate_binding_name(name);
        CStackRestore restore{ctx, duk_get_top(ctx)};
        duk_get_global_string(ctx, helper);
        duk_push_number(ctx, static_cast<double>(id));
        check_call(ctx, 1);
        duk_put_global_string(ctx, std::string(name).c_str());
    }
};
CDuktapeEngine::CDuktapeEngine() : m_pImpl(memory::make_unique<CImpl>()) {}
CDuktapeEngine::CDuktapeEngine(CSession& session) : m_pImpl(memory::make_unique<CImpl>(&session)) {}
CDuktapeEngine::~CDuktapeEngine() = default;
void CDuktapeEngine::bind(std::string_view name, CObject& o) {
    m_pImpl->bind_global(name, "__lo6rs_wrap", m_pImpl->bridge.session.bind(o).m_id);
}
void CDuktapeEngine::bind(std::string_view name, const CObject& o) {
    m_pImpl->bind_global(name, "__lo6rs_wrap", m_pImpl->bridge.session.bind(o).m_id);
}
void CDuktapeEngine::bind_list_item(std::string_view name, const CListBase& list,
                                   std::int32_t index) {
    if (!list.validId(index))
        throw std::invalid_argument("invalid list item");
    m_pImpl->bind_global(name, "__lo6rs_list", m_pImpl->bridge.list_id({&list, index}));
}
CValue CDuktapeEngine::evaluate(std::string_view source) {
    return m_pImpl->evaluate(source);
}
CValue CDuktapeEngine::call_global(std::string_view name, const Array& args) {
    return m_pImpl->call_global(name, args);
}
bool CDuktapeEngine::has_global_callable(std::string_view name) {
    return m_pImpl->has_global_callable(name);
}
CSession::Callable CDuktapeEngine::retain_global_callable(std::string_view name) {
    return m_pImpl->retain_global_callable(name);
}
void CDuktapeEngine::bind_host_callable(std::string name, CSession::Callable callable) {
    m_pImpl->bridge.bind_host_callable(std::move(name), std::move(callable));
}
} // namespace lo6rs::scripting
