#include <lo6rs/duktape.hpp>
#include "script_bootstrap.hpp"
#include "script/duktape_api.hpp"
#include "script/javascript_bridge.hpp"
#include <thread>

namespace lo6rs::scripting {
using namespace detail::duktape_api;
using detail::Operation;
namespace {
std::size_t get_id(duk_context* c_ptr, int i) {
    if (!duk_is_number(c_ptr, i))
        throw std::invalid_argument("expected token");
    return detail::checked_token(duk_get_number(c_ptr, i));
}
} // namespace
struct CDuktapeEngine::CImpl {
    duk_context* m_pCtx{};
    detail::CJavaScriptBridge m_bridge;
    // Permanent runtime descriptors may own callables, but must never extend
    // the engine's lifetime or dereference a destroyed heap.
    struct CLifetime {
        CImpl* m_pEngine;
        std::thread::id m_owner;
    };
    std::shared_ptr<CLifetime> m_pLifetime =
        memory::make_shared<CLifetime>(CLifetime{this, std::this_thread::get_id()});
    std::uint64_t m_nextRetained = 1;
    struct CRetained {
        std::weak_ptr<CLifetime> m_pLifetime;
        std::thread::id m_owner;
        std::uint32_t m_id = 0;
        ~CRetained() {
            // Destruction on another thread cannot enter the engine. Its
            // remaining root will be reclaimed with the heap instead.
            if (m_id && std::this_thread::get_id() == m_owner)
                if (auto live_ptr = m_pLifetime.lock(); live_ptr && live_ptr->m_pEngine)
                    live_ptr->m_pEngine->releaseRetained(m_id);
        }
        CValue invoke(const Array& args) const {
            if (std::this_thread::get_id() != m_owner)
                throw std::logic_error("retained callable used on another thread");
            auto live_ptr = m_pLifetime.lock();
            if (!live_ptr || !live_ptr->m_pEngine)
                throw std::runtime_error("retained script engine expired");
            return live_ptr->m_pEngine->callRetained(m_id, args);
        }
    };
    static auto& instances() {
        static thread_local memory::UnorderedMap<duk_context*, CImpl*> map;
        return map;
    }
    explicit CImpl(CSession* external_ptr = nullptr) : m_bridge(external_ptr) {
        m_pCtx = duk_create_heap(&heap_allocate, &heap_reallocate, &heap_free, nullptr, nullptr);
        if (!m_pCtx)
            throw std::bad_alloc();
        try {
            instances().emplace(m_pCtx, this);
            registerNative("__lo6rs_describe", &dispatch<Operation::DESCRIBE>);
            registerNative("__lo6rs_get", &dispatch<Operation::GET>);
            registerNative("__lo6rs_set", &dispatch<Operation::SET>);
            registerNative("__lo6rs_invoke", &dispatch<Operation::INVOKE>);
            registerNative("__lo6rs_generic", &dispatch<Operation::GENERIC>);
            registerNative("__lo6rs_bitfield", &dispatch<Operation::BITFIELD>);
            registerNative("__lo6rs_host_call", &dispatch<Operation::HOST_CALL>);
            (void)evaluate(detail::BOOTSTRAP);
        } catch (...) {
            instances().erase(m_pCtx);
            duk_destroy_heap(m_pCtx);
            throw;
        }
    }
    ~CImpl() {
        // Invalidate all external callables before destroying any heap roots.
        m_pLifetime->m_pEngine = nullptr;
        instances().erase(m_pCtx);
        duk_destroy_heap(m_pCtx);
    }
    void registerNative(const char* n_ptr, duk_c_function fn_ptr) {
        duk_push_c_function(m_pCtx, fn_ptr, -1);
        duk_put_global_string(m_pCtx, n_ptr);
    }
    void pushValue(duk_context* c_ptr, const CValue& v, std::size_t depth = 0) {
        if (depth >= 64 || !duk_check_stack(c_ptr, 8))
            throw std::invalid_argument("array nesting limit");
        auto a = duk_push_array(c_ptr);
        std::visit(
            [&](const auto& x) {
                using T = std::decay_t<decltype(x)>;
                if constexpr (std::same_as<T, std::monostate>) {
                    push_string(c_ptr, "null");
                    duk_put_prop_index(c_ptr, a, 0);
                    duk_push_null(c_ptr);
                } else if constexpr (std::same_as<T, bool>) {
                    push_string(c_ptr, "boolean");
                    duk_put_prop_index(c_ptr, a, 0);
                    duk_push_boolean(c_ptr, x);
                } else if constexpr (std::same_as<T, double>) {
                    push_string(c_ptr, "number");
                    duk_put_prop_index(c_ptr, a, 0);
                    duk_push_number(c_ptr, x);
                } else if constexpr (std::same_as<T, std::string>) {
                    push_string(c_ptr, "string");
                    duk_put_prop_index(c_ptr, a, 0);
                    push_string(c_ptr, x);
                } else if constexpr (std::same_as<T, CObjectToken>) {
                    push_string(c_ptr, "object");
                    duk_put_prop_index(c_ptr, a, 0);
                    duk_push_number(c_ptr, static_cast<double>(x.m_id));
                } else if constexpr (std::same_as<T, CListToken>) {
                    push_string(c_ptr, "list");
                    duk_put_prop_index(c_ptr, a, 0);
                    duk_push_number(c_ptr, static_cast<double>(m_bridge.listId(x)));
                } else {
                    if (x.size() > 65536)
                        throw std::invalid_argument("array length limit");
                    push_string(c_ptr, "array");
                    duk_put_prop_index(c_ptr, a, 0);
                    auto arr = duk_push_array(c_ptr);
                    unsigned i = 0;
                    for (auto& item : x) {
                        pushValue(c_ptr, item, depth + 1);
                        duk_put_prop_index(c_ptr, arr, i++);
                    }
                }
            },
            v);
        duk_put_prop_index(c_ptr, a, 1);
    }
    CValue readValue(duk_context* c_ptr, int i, std::size_t depth = 0) {
        if (depth >= 64 || !duk_check_stack(c_ptr, 8))
            throw std::invalid_argument("array nesting limit");
        auto tag = get_string(c_ptr, i);
        int j = i + 1;
        if (tag == "null")
            return std::monostate{};
        if (tag == "boolean" && duk_is_boolean(c_ptr, j))
            return bool(duk_get_boolean(c_ptr, j));
        if (tag == "number" && duk_is_number(c_ptr, j))
            return duk_get_number(c_ptr, j);
        if (tag == "string")
            return get_string(c_ptr, j);
        if (tag == "object")
            return CObjectToken{get_id(c_ptr, j)};
        if (tag == "list")
            return m_bridge.listToken(get_id(c_ptr, j));
        if (tag == "array" && duk_is_array(c_ptr, j)) {
            auto n = duk_get_length(c_ptr, j);
            if (n > 65536)
                throw std::invalid_argument("array length limit");
            Array values;
            values.reserve(n);
            for (unsigned k = 0; k < n; ++k) {
                CStackRestore restore{c_ptr, duk_get_top(c_ptr)};
                auto pair = duk_get_top(c_ptr);
                duk_get_prop_index(c_ptr, j, k);
                if (!duk_is_array(c_ptr, pair) || duk_get_length(c_ptr, pair) != 2)
                    throw std::invalid_argument("invalid array item");
                duk_get_prop_index(c_ptr, pair, 0);
                duk_get_prop_index(c_ptr, pair, 1);
                values.push_back(readValue(c_ptr, pair + 1, depth + 1));
            }
            return values;
        }
        throw std::invalid_argument("invalid script value");
    }
    template <class F> static duk_ret_t protect(duk_context* c_ptr, F fn) {
        int top = duk_get_top(c_ptr);
        try {
            fn(*instances().at(c_ptr), top);
            return 1;
        } catch (const std::exception& e) {
            duk_set_top(c_ptr, top);
            push_pair(c_ptr, "error", e.what());
            return 1;
        } catch (...) {
            duk_set_top(c_ptr, top);
            push_pair(c_ptr, "error", "native exception");
            return 1;
        }
    }
    template <Operation op> static duk_ret_t dispatch(duk_context* c_ptr) {
        return dispatchOperation(c_ptr, op);
    }
    static duk_ret_t dispatchOperation(duk_context* c_ptr, Operation op) {
        return protect(c_ptr, [&](CImpl& i, int n) {
            auto result = i.m_bridge.operation(
                op, static_cast<std::size_t>(n),
                [&](std::size_t j) { return CObjectToken{get_id(c_ptr, static_cast<int>(j))}; },
                [&](std::size_t j) { return get_string(c_ptr, static_cast<int>(j)); },
                [&](std::size_t j) { return i.readValue(c_ptr, static_cast<int>(j)); });
            if (auto* value_ptr = std::get_if<CValue>(&result)) {
                i.pushValue(c_ptr, *value_ptr);
                return;
            }
            const auto& d = std::get<CDescription>(result);
            auto a = duk_push_array(c_ptr);
            push_string(c_ptr, "description");
            duk_put_prop_index(c_ptr, a, 0);
            auto payload = duk_push_array(c_ptr);
            auto fields = duk_push_array(c_ptr);
            unsigned j = 0;
            for (auto& p : d.m_properties) {
                push_string(c_ptr, p.m_programmatic);
                duk_put_prop_index(c_ptr, fields, j++);
            }
            duk_put_prop_index(c_ptr, payload, 0);
            auto methods = duk_push_array(c_ptr);
            j = 0;
            for (auto& m : d.m_methods) {
                push_string(c_ptr, m.m_programmatic);
                duk_put_prop_index(c_ptr, methods, j++);
            }
            duk_put_prop_index(c_ptr, payload, 1);
            duk_put_prop_index(c_ptr, a, 1);
        });
    }
    CValue evaluate(std::string_view code) {
        CStackRestore restore{m_pCtx, duk_get_top(m_pCtx)};
        duk_get_global_string(m_pCtx, "eval");
        push_string(m_pCtx, code);
        check_call(m_pCtx, 1);
        if (duk_is_number(m_pCtx, -1))
            return duk_get_number(m_pCtx, -1);
        if (duk_is_boolean(m_pCtx, -1))
            return bool(duk_get_boolean(m_pCtx, -1));
        if (duk_is_string(m_pCtx, -1))
            return get_string(m_pCtx, -1);
        if (duk_is_null(m_pCtx, -1) || duk_is_undefined(m_pCtx, -1))
            return std::monostate{};
        throw std::invalid_argument("evaluation result is not a primitive");
    }
    bool hasGlobalCallable(std::string_view name) {
        detail::validate_name(name);
        CStackRestore restore{m_pCtx, duk_get_top(m_pCtx)};
        duk_get_global_string(m_pCtx, "__lo6rs_has_callable");
        push_string(m_pCtx, name);
        check_call(m_pCtx, 1);
        if (!duk_is_boolean(m_pCtx, -1))
            throw std::invalid_argument("invalid callable query result");
        return bool(duk_get_boolean(m_pCtx, -1));
    }
    CValue callGlobal(std::string_view name, const Array& args) {
        detail::validate_name(name);
        CStackRestore restore{m_pCtx, duk_get_top(m_pCtx)};
        duk_get_global_string(m_pCtx, "__lo6rs_call");
        push_string(m_pCtx, name);
        pushValue(m_pCtx, CValue(args));
        check_call(m_pCtx, 2);
        return readCallableResult();
    }
    CValue readCallableResult() {
        auto pair = duk_get_top(m_pCtx) - 1;
        if (!duk_is_array(m_pCtx, pair) || duk_get_length(m_pCtx, pair) != 2)
            throw std::invalid_argument("invalid callable result");
        duk_get_prop_index(m_pCtx, pair, 0);
        duk_get_prop_index(m_pCtx, pair, 1);
        return readValue(m_pCtx, pair + 1);
    }
    CSession::Callable retainGlobalCallable(std::string_view name) {
        detail::validate_name(name);
        if (std::this_thread::get_id() != m_pLifetime->m_owner)
            throw std::logic_error("retained callable created on another thread");
        if (m_nextRetained > std::numeric_limits<std::uint32_t>::max())
            throw std::overflow_error("retained callable identity exhausted");
        auto handle_ptr = memory::make_shared<CRetained>();
        handle_ptr->m_pLifetime = m_pLifetime;
        handle_ptr->m_owner = m_pLifetime->m_owner;
        const auto id = static_cast<std::uint32_t>(m_nextRetained++);
        // Allocate the native callable before rooting the engine function.
        CSession::Callable callable = CSession::retainCallable(
            [handle_ptr](const Array& args) { return handle_ptr->invoke(args); });
        CStackRestore restore{m_pCtx, duk_get_top(m_pCtx)};
        duk_get_global_string(m_pCtx, "__lo6rs_capture");
        push_string(m_pCtx, name);
        duk_push_number(m_pCtx, id);
        check_call(m_pCtx, 2);
        handle_ptr->m_id = id;
        return callable;
    }
    void releaseRetained(std::uint32_t id) noexcept {
        try {
            CStackRestore restore{m_pCtx, duk_get_top(m_pCtx)};
            duk_get_global_string(m_pCtx, "__lo6rs_release");
            duk_push_number(m_pCtx, id);
            check_call(m_pCtx, 1);
        } catch (...) {
            // No exceptions from callable destruction. A failed cleanup root
            // remains confined to this heap and is freed at engine teardown.
        }
    }
    CValue callRetained(std::uint32_t id, const Array& args) {
        CStackRestore restore{m_pCtx, duk_get_top(m_pCtx)};
        duk_get_global_string(m_pCtx, "__lo6rs_call_retained");
        duk_push_number(m_pCtx, id);
        pushValue(m_pCtx, CValue(args));
        check_call(m_pCtx, 2);
        return readCallableResult();
    }
    void bindGlobal(std::string_view name, const char* helper_ptr, std::size_t id) {
        detail::validate_binding_name(name);
        CStackRestore restore{m_pCtx, duk_get_top(m_pCtx)};
        duk_get_global_string(m_pCtx, helper_ptr);
        duk_push_number(m_pCtx, static_cast<double>(id));
        check_call(m_pCtx, 1);
        duk_put_global_string(m_pCtx, std::string(name).c_str());
    }
};
CDuktapeEngine::CDuktapeEngine() : m_pImpl(memory::make_unique<CImpl>()) {}
CDuktapeEngine::CDuktapeEngine(CSession& session) : m_pImpl(memory::make_unique<CImpl>(&session)) {}
CDuktapeEngine::~CDuktapeEngine() = default;
void CDuktapeEngine::bind(std::string_view name, CObject& o) {
    m_pImpl->bindGlobal(name, "__lo6rs_wrap", m_pImpl->m_bridge.m_session.bind(o).m_id);
}
void CDuktapeEngine::bind(std::string_view name, const CObject& o) {
    m_pImpl->bindGlobal(name, "__lo6rs_wrap", m_pImpl->m_bridge.m_session.bind(o).m_id);
}
void CDuktapeEngine::bindListItem(std::string_view name, const CListBase& list,
                                   std::int32_t index) {
    if (!list.validId(index))
        throw std::invalid_argument("invalid list item");
    m_pImpl->bindGlobal(name, "__lo6rs_list", m_pImpl->m_bridge.listId({&list, index}));
}
CValue CDuktapeEngine::evaluate(std::string_view source) {
    return m_pImpl->evaluate(source);
}
CValue CDuktapeEngine::callGlobal(std::string_view name, const Array& args) {
    return m_pImpl->callGlobal(name, args);
}
bool CDuktapeEngine::hasGlobalCallable(std::string_view name) {
    return m_pImpl->hasGlobalCallable(name);
}
CSession::Callable CDuktapeEngine::retainGlobalCallable(std::string_view name) {
    return m_pImpl->retainGlobalCallable(name);
}
void CDuktapeEngine::bindHostCallable(std::string name, CSession::Callable callable) {
    m_pImpl->m_bridge.bindHostCallable(std::move(name), std::move(callable));
}
} // namespace lo6rs::scripting
