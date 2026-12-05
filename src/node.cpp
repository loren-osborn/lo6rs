#include <lo6rs/node.hpp>
#include "script_bootstrap.hpp"
#include "script/javascript_bridge.hpp"
#include "script/node_api.hpp"
#include <thread>

namespace lo6rs::scripting {
using namespace detail::node_api;
using detail::Operation;
using detail::validate_name;

struct CNodeEngine::CImpl : std::enable_shared_from_this<CImpl> {
    napi_env env;
    const std::thread::id owner = std::this_thread::get_id();
    detail::CJavaScriptBridge bridge;
    CRoot realm, evaluator;
    std::uint64_t next_retained = 1;
    bool active = true;

    CImpl(napi_env e, napi_value r, napi_value eval, CSession* s)
        : env(e), bridge(s), realm(e), evaluator(e) {
        if (type(r) != napi_object || type(eval) != napi_function)
            throw std::invalid_argument("expected realm object and evaluator function");
        realm.set(r);
        evaluator.set(eval);
    }
    void require_active() const {
        if (std::this_thread::get_id() != owner)
            throw std::logic_error("Node adapter used on another thread");
        if (!active)
            throw std::runtime_error("Node script engine expired");
    }
    napi_valuetype type(napi_value v) const {
        napi_valuetype result{};
        check(env, napi_typeof(env, v, &result));
        return result;
    }
    napi_value str(std::string_view s) const {
        napi_value v{};
        check(env, napi_create_string_utf8(env, s.empty() ? "" : s.data(), s.size(), &v));
        return v;
    }
    napi_value num(double d) const {
        napi_value v{};
        check(env, napi_create_double(env, d, &v));
        return v;
    }
    napi_value boolean(bool b) const {
        napi_value v{};
        check(env, napi_get_boolean(env, b, &v));
        return v;
    }
    napi_value null() const {
        napi_value v{};
        check(env, napi_get_null(env, &v));
        return v;
    }
    napi_value undefined() const {
        napi_value v{};
        check(env, napi_get_undefined(env, &v));
        return v;
    }
    std::string string(napi_value v) const {
        if (type(v) != napi_string)
            throw std::invalid_argument("expected string");
        std::size_t n{};
        check(env, napi_get_value_string_utf8(env, v, nullptr, 0, &n));
        std::string result(n + 1, '\0');
        check(env, napi_get_value_string_utf8(env, v, result.data(), result.size(), &n));
        result.resize(n);
        return result;
    }
    double number(napi_value v) const {
        if (type(v) != napi_number)
            throw std::invalid_argument("expected number");
        double n{};
        check(env, napi_get_value_double(env, v, &n));
        return n;
    }
    std::size_t id(napi_value v) const {
        return detail::checked_token(number(v));
    }
    napi_value array(std::size_t n) const {
        napi_value v{};
        check(env, napi_create_array_with_length(env, n, &v));
        return v;
    }
    std::uint32_t length(napi_value v) const {
        bool a{};
        check(env, napi_is_array(env, v, &a));
        if (!a)
            throw std::invalid_argument("expected array");
        std::uint32_t n{};
        check(env, napi_get_array_length(env, v, &n));
        return n;
    }
    napi_value at(napi_value v, std::uint32_t i) const {
        napi_value r{};
        check(env, napi_get_element(env, v, i, &r));
        return r;
    }
    void put(napi_value v, std::uint32_t i, napi_value item) const {
        check(env, napi_set_element(env, v, i, item));
    }
    napi_value pair(std::string_view tag, napi_value v) const {
        auto a = array(2);
        put(a, 0, str(tag));
        put(a, 1, v);
        return a;
    }
    napi_value pack(const CValue& v, std::size_t depth = 0) {
        if (depth >= 64)
            throw std::invalid_argument("array nesting limit");
        return std::visit(
            [&](const auto& x) -> napi_value {
                using T = std::decay_t<decltype(x)>;
                if constexpr (std::same_as<T, std::monostate>)
                    return pair("null", null());
                else if constexpr (std::same_as<T, bool>)
                    return pair("boolean", boolean(x));
                else if constexpr (std::same_as<T, double>)
                    return pair("number", num(x));
                else if constexpr (std::same_as<T, std::string>)
                    return pair("string", str(x));
                else if constexpr (std::same_as<T, CObjectToken>)
                    return pair("object", num(static_cast<double>(x.m_id)));
                else if constexpr (std::same_as<T, CListToken>)
                    return pair("list", num(static_cast<double>(bridge.list_id(x))));
                else {
                    if (x.size() > 65536)
                        throw std::invalid_argument("array length limit");
                    auto a = array(x.size());
                    std::uint32_t i = 0;
                    for (auto& item : x)
                        put(a, i++, pack(item, depth + 1));
                    return pair("array", a);
                }
            },
            v);
    }
    CValue primitive(napi_value v) const {
        switch (type(v)) {
        case napi_null:
        case napi_undefined:
            return std::monostate{};
        case napi_number:
            return number(v);
        case napi_string:
            return string(v);
        case napi_boolean: {
            bool b{};
            check(env, napi_get_value_bool(env, v, &b));
            return b;
        }
        default:
            throw std::invalid_argument("evaluation result is not a primitive");
        }
    }
    CValue unpack(napi_value tag, napi_value v, std::size_t depth = 0) {
        if (depth >= 64)
            throw std::invalid_argument("array nesting limit");
        auto t = string(tag);
        if (t == "null")
            return std::monostate{};
        if (t == "boolean" && type(v) == napi_boolean)
            return primitive(v);
        if (t == "number" && type(v) == napi_number)
            return number(v);
        if (t == "string")
            return string(v);
        if (t == "object")
            return CObjectToken{id(v)};
        if (t == "list")
            return bridge.list_token(id(v));
        if (t == "array") {
            auto n = length(v);
            if (n > 65536)
                throw std::invalid_argument("array length limit");
            Array result;
            result.reserve(n);
            for (std::uint32_t i = 0; i < n; ++i)
                result.push_back(unpack_pair(at(v, i), depth + 1));
            return result;
        }
        throw std::invalid_argument("invalid script value");
    }
    CValue unpack_pair(napi_value v, std::size_t depth = 0) {
        if (length(v) != 2)
            throw std::invalid_argument("invalid script value pair");
        return unpack(at(v, 0), at(v, 1), depth);
    }
    napi_value call(napi_value fn, const std::vector<napi_value>& args) const {
        napi_value result{};
        check(env, napi_call_function(env, realm.get(), fn, args.size(), args.data(), &result));
        return result;
    }
    napi_value helper(const char* name, const std::vector<napi_value>& args) const {
        napi_value fn{};
        check(env, napi_get_named_property(env, realm.get(), name, &fn));
        return call(fn, args);
    }
    void set_global(std::string_view name, napi_value value) const {
        check(env, napi_set_property(env, realm.get(), str(name), value));
    }
    struct CCallback {
        std::weak_ptr<CImpl> engine;
        Operation op;
    };
    static void finalize(napi_env, void* p, void*) noexcept {
        memory::CDeleter<CCallback>{}(static_cast<CCallback*>(p));
    }
    static napi_value dispatch(napi_env env, napi_callback_info info) noexcept {
        try {
            void* p{};
            std::size_t n = 0;
            check(env, napi_get_cb_info(env, info, &n, nullptr, nullptr, &p));
            if (n > 131074)
                throw std::invalid_argument("argument count limit");
            std::vector<napi_value> args(n);
            check(env, napi_get_cb_info(env, info, &n, args.data(), nullptr, &p));
            auto* callback = static_cast<CCallback*>(p);
            auto engine = callback->engine.lock();
            if (!engine)
                throw std::runtime_error("Node script engine expired");
            engine->require_active();
            return engine->operation(callback->op, args);
        } catch (const std::exception& e) {
            napi_throw_error(env, nullptr, e.what());
        } catch (...) {
            napi_throw_error(env, nullptr, "native exception");
        }
        return nullptr;
    }
    void install(const char* name, Operation op) {
        auto data = memory::make_unique<CCallback>(CCallback{weak_from_this(), op});
        napi_value fn{};
        check(env, napi_create_function(env, name, NAPI_AUTO_LENGTH, dispatch, data.get(), &fn));
        check(env, napi_add_finalizer(env, fn, data.get(), finalize, nullptr, nullptr));
        data.release(); // JS function now owns callback data, even if publishing throws.
        set_global(name, fn);
    }
    void initialize() {
        CScope scope(env);
        // Never overwrite a previous adapter's callbacks in the same realm.
        bool present{};
        check(env, napi_has_named_property(env, realm.get(), "__lo6rs_describe", &present));
        if (present)
            throw std::invalid_argument("realm already initialized");
        install("__lo6rs_describe", Operation::DESCRIBE);
        install("__lo6rs_get", Operation::GET);
        install("__lo6rs_set", Operation::SET);
        install("__lo6rs_invoke", Operation::INVOKE);
        install("__lo6rs_generic", Operation::GENERIC);
        install("__lo6rs_bitfield", Operation::BITFIELD);
        install("__lo6rs_host_call", Operation::HOST_CALL);
        (void)call(evaluator.get(), {str(detail::bootstrap)});
    }
    napi_value operation(Operation op, const std::vector<napi_value>& a) {
        auto result = bridge.operation(
            op, a.size(), [&](std::size_t i) { return CObjectToken{id(a.at(i))}; },
            [&](std::size_t i) { return string(a.at(i)); },
            [&](std::size_t i) { return unpack(a.at(i), a.at(i + 1)); });
        if (auto* value = std::get_if<CValue>(&result))
            return pack(*value);
        const auto& d = std::get<CDescription>(result);
        auto payload = array(2), fields = array(d.m_properties.size()),
             methods = array(d.m_methods.size());
        std::uint32_t i = 0;
        for (auto& p : d.m_properties)
            put(fields, i++, str(p.m_programmatic));
        i = 0;
        for (auto& m : d.m_methods)
            put(methods, i++, str(m.m_programmatic));
        put(payload, 0, fields);
        put(payload, 1, methods);
        return pair("description", payload);
    }
    void bind_global(std::string_view name, const char* fn, std::size_t index) {
        detail::validate_binding_name(name);
        set_global(name, helper(fn, {num(static_cast<double>(index))}));
    }
    struct CRetained {
        std::weak_ptr<CImpl> engine;
        std::thread::id owner;
        std::uint32_t id = 0;
        ~CRetained() {
            if (!id || std::this_thread::get_id() != owner)
                return;
            if (auto e = engine.lock(); e && e->active) {
                try {
                    CScope scope(e->env);
                    (void)e->helper("__lo6rs_release", {e->num(id)});
                } catch (...) {
                }
            }
        }
        CValue invoke(const Array& args) const {
            if (std::this_thread::get_id() != owner)
                throw std::logic_error("retained callable used on another thread");
            auto e = engine.lock();
            if (!e)
                throw std::runtime_error("retained script engine expired");
            e->require_active();
            CScope scope(e->env);
            return e->unpack_pair(e->helper("__lo6rs_call_retained", {e->num(id), e->pack(args)}));
        }
    };
    CSession::Callable retain(std::string_view name) {
        if (next_retained > std::numeric_limits<std::uint32_t>::max())
            throw std::overflow_error("retained callable identity exhausted");
        auto handle = memory::make_shared<CRetained>();
        handle->engine = weak_from_this();
        handle->owner = owner;
        CSession::Callable result = [handle](const Array& args) { return handle->invoke(args); };
        auto id = static_cast<std::uint32_t>(next_retained++);
        (void)helper("__lo6rs_capture", {str(name), num(id)});
        handle->id = id;
        return result;
    }
};
CNodeEngine::CNodeEngine(napi_env env, napi_value realm, napi_value evaluator)
    : m_pImpl(memory::make_shared<CImpl>(env, realm, evaluator, nullptr)) {
    m_pImpl->initialize();
}
CNodeEngine::CNodeEngine(napi_env env, napi_value realm, napi_value evaluator, CSession& session)
    : m_pImpl(memory::make_shared<CImpl>(env, realm, evaluator, &session)) {
    m_pImpl->initialize();
}
CNodeEngine::~CNodeEngine() {
    // The host can retain the realm after this adapter dies. Clear native
    // function roots even in that case, and invalidate native callbacks.
    try {
        m_pImpl->require_active();
        CScope scope(m_pImpl->env);
        (void)m_pImpl->helper("__lo6rs_clear_retained", {});
    } catch (...) {
        // Teardown cannot propagate a script exception.
    }
    m_pImpl->active = false;
}
void CNodeEngine::bind(std::string_view name, CObject& o) {
    m_pImpl->require_active();
    CScope scope(m_pImpl->env);
    m_pImpl->bind_global(name, "__lo6rs_wrap", m_pImpl->bridge.session.bind(o).m_id);
}
void CNodeEngine::bind(std::string_view name, const CObject& o) {
    m_pImpl->require_active();
    CScope scope(m_pImpl->env);
    m_pImpl->bind_global(name, "__lo6rs_wrap", m_pImpl->bridge.session.bind(o).m_id);
}
void CNodeEngine::bind_list_item(std::string_view name, const CListBase& list, std::int32_t index) {
    m_pImpl->require_active();
    CScope scope(m_pImpl->env);
    if (!list.validId(index))
        throw std::invalid_argument("invalid list item");
    m_pImpl->bind_global(name, "__lo6rs_list", m_pImpl->bridge.list_id({&list, index}));
}
CValue CNodeEngine::evaluate(std::string_view source) {
    m_pImpl->require_active();
    CScope scope(m_pImpl->env);
    return m_pImpl->primitive(m_pImpl->call(m_pImpl->evaluator.get(), {m_pImpl->str(source)}));
}
CValue CNodeEngine::call_global(std::string_view name, const Array& args) {
    m_pImpl->require_active();
    validate_name(name);
    CScope scope(m_pImpl->env);
    return m_pImpl->unpack_pair(m_pImpl->helper("__lo6rs_call", {m_pImpl->str(name), m_pImpl->pack(args)}));
}
bool CNodeEngine::has_global_callable(std::string_view name) {
    m_pImpl->require_active();
    validate_name(name);
    CScope scope(m_pImpl->env);
    return std::get<bool>(
        m_pImpl->primitive(m_pImpl->helper("__lo6rs_has_callable", {m_pImpl->str(name)})));
}
CSession::Callable CNodeEngine::retain_global_callable(std::string_view name) {
    m_pImpl->require_active();
    validate_name(name);
    CScope scope(m_pImpl->env);
    return m_pImpl->retain(name);
}
void CNodeEngine::bind_host_callable(std::string name, CSession::Callable fn) {
    m_pImpl->require_active();
    m_pImpl->bridge.bind_host_callable(std::move(name), std::move(fn));
}
} // namespace lo6rs::scripting
