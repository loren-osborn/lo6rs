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
    napi_env m_pEnv;
    const std::thread::id m_owner = std::this_thread::get_id();
    detail::CJavaScriptBridge m_bridge;
    CRoot m_realm, m_evaluator;
    std::uint64_t m_nextRetained = 1;
    bool m_bActive = true;

    CImpl(napi_env e_ptr, napi_value r_ptr, napi_value eval_ptr, CSession* s_ptr)
        : m_pEnv(e_ptr), m_bridge(s_ptr), m_realm(e_ptr), m_evaluator(e_ptr) {
        if (type(r_ptr) != napi_object || type(eval_ptr) != napi_function)
            throw std::invalid_argument("expected realm object and evaluator function");
        m_realm.set(r_ptr);
        m_evaluator.set(eval_ptr);
    }
    void requireActive() const {
        if (std::this_thread::get_id() != m_owner)
            throw std::logic_error("Node adapter used on another thread");
        if (!m_bActive)
            throw std::runtime_error("Node script engine expired");
    }
    napi_valuetype type(napi_value v_ptr) const {
        napi_valuetype result{};
        check(m_pEnv, napi_typeof(m_pEnv, v_ptr, &result));
        return result;
    }
    napi_value str(std::string_view s) const {
        napi_value v_ptr{};
        check(m_pEnv, napi_create_string_utf8(m_pEnv, s.empty() ? "" : s.data(), s.size(), &v_ptr));
        return v_ptr;
    }
    napi_value num(double d) const {
        napi_value v_ptr{};
        check(m_pEnv, napi_create_double(m_pEnv, d, &v_ptr));
        return v_ptr;
    }
    napi_value boolean(bool b_bool) const {
        napi_value v_ptr{};
        check(m_pEnv, napi_get_boolean(m_pEnv, b_bool, &v_ptr));
        return v_ptr;
    }
    napi_value null() const {
        napi_value v_ptr{};
        check(m_pEnv, napi_get_null(m_pEnv, &v_ptr));
        return v_ptr;
    }
    napi_value undefined() const {
        napi_value v_ptr{};
        check(m_pEnv, napi_get_undefined(m_pEnv, &v_ptr));
        return v_ptr;
    }
    std::string string(napi_value v_ptr) const {
        if (type(v_ptr) != napi_string)
            throw std::invalid_argument("expected string");
        std::size_t n{};
        check(m_pEnv, napi_get_value_string_utf8(m_pEnv, v_ptr, nullptr, 0, &n));
        std::string result(n + 1, '\0');
        check(m_pEnv, napi_get_value_string_utf8(m_pEnv, v_ptr, result.data(), result.size(), &n));
        result.resize(n);
        return result;
    }
    double number(napi_value v_ptr) const {
        if (type(v_ptr) != napi_number)
            throw std::invalid_argument("expected number");
        double n{};
        check(m_pEnv, napi_get_value_double(m_pEnv, v_ptr, &n));
        return n;
    }
    std::size_t id(napi_value v_ptr) const {
        return detail::checked_token(number(v_ptr));
    }
    napi_value array(std::size_t n) const {
        napi_value v_ptr{};
        check(m_pEnv, napi_create_array_with_length(m_pEnv, n, &v_ptr));
        return v_ptr;
    }
    std::uint32_t length(napi_value v_ptr) const {
        bool a_bool{};
        check(m_pEnv, napi_is_array(m_pEnv, v_ptr, &a_bool));
        if (!a_bool)
            throw std::invalid_argument("expected array");
        std::uint32_t n{};
        check(m_pEnv, napi_get_array_length(m_pEnv, v_ptr, &n));
        return n;
    }
    napi_value at(napi_value v_ptr, std::uint32_t i) const {
        napi_value r_ptr{};
        check(m_pEnv, napi_get_element(m_pEnv, v_ptr, i, &r_ptr));
        return r_ptr;
    }
    void put(napi_value v_ptr, std::uint32_t i, napi_value item_ptr) const {
        check(m_pEnv, napi_set_element(m_pEnv, v_ptr, i, item_ptr));
    }
    napi_value pair(std::string_view tag, napi_value v_ptr) const {
        auto a_ptr = array(2);
        put(a_ptr, 0, str(tag));
        put(a_ptr, 1, v_ptr);
        return a_ptr;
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
                    return pair("list", num(static_cast<double>(m_bridge.listId(x))));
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
    CValue primitive(napi_value v_ptr) const {
        switch (type(v_ptr)) {
        case napi_null:
        case napi_undefined:
            return std::monostate{};
        case napi_number:
            return number(v_ptr);
        case napi_string:
            return string(v_ptr);
        case napi_boolean: {
            bool b_bool{};
            check(m_pEnv, napi_get_value_bool(m_pEnv, v_ptr, &b_bool));
            return b_bool;
        }
        default:
            throw std::invalid_argument("evaluation result is not a primitive");
        }
    }
    CValue unpack(napi_value tag_ptr, napi_value v_ptr, std::size_t depth = 0) {
        if (depth >= 64)
            throw std::invalid_argument("array nesting limit");
        auto t = string(tag_ptr);
        if (t == "null")
            return std::monostate{};
        if (t == "boolean" && type(v_ptr) == napi_boolean)
            return primitive(v_ptr);
        if (t == "number" && type(v_ptr) == napi_number)
            return number(v_ptr);
        if (t == "string")
            return string(v_ptr);
        if (t == "object")
            return CObjectToken{id(v_ptr)};
        if (t == "list")
            return m_bridge.listToken(id(v_ptr));
        if (t == "array") {
            auto n = length(v_ptr);
            if (n > 65536)
                throw std::invalid_argument("array length limit");
            Array result;
            result.reserve(n);
            for (std::uint32_t i = 0; i < n; ++i)
                result.push_back(unpackPair(at(v_ptr, i), depth + 1));
            return result;
        }
        throw std::invalid_argument("invalid script value");
    }
    CValue unpackPair(napi_value v_ptr, std::size_t depth = 0) {
        if (length(v_ptr) != 2)
            throw std::invalid_argument("invalid script value pair");
        return unpack(at(v_ptr, 0), at(v_ptr, 1), depth);
    }
    napi_value call(napi_value fn_ptr, const std::vector<napi_value>& args) const {
        napi_value result_ptr{};
        check(m_pEnv, napi_call_function(m_pEnv, m_realm.get(), fn_ptr, args.size(), args.data(),
                                         &result_ptr));
        return result_ptr;
    }
    napi_value helper(const char* name_ptr, const std::vector<napi_value>& args) const {
        napi_value fn_ptr{};
        check(m_pEnv, napi_get_named_property(m_pEnv, m_realm.get(), name_ptr, &fn_ptr));
        return call(fn_ptr, args);
    }
    void setGlobal(std::string_view name, napi_value value_ptr) const {
        check(m_pEnv, napi_set_property(m_pEnv, m_realm.get(), str(name), value_ptr));
    }
    struct CCallback {
        std::weak_ptr<CImpl> m_pEngine;
        Operation m_op;
    };
    static void finalize(napi_env, void* p_ptr, void*) noexcept {
        memory::CDeleter<CCallback>{}(static_cast<CCallback*>(p_ptr));
    }
    static napi_value dispatch(napi_env env_ptr, napi_callback_info info_ptr) noexcept {
        try {
            void* p_ptr{};
            std::size_t n = 0;
            check(env_ptr, napi_get_cb_info(env_ptr, info_ptr, &n, nullptr, nullptr, &p_ptr));
            if (n > 131074)
                throw std::invalid_argument("argument count limit");
            std::vector<napi_value> args(n);
            check(env_ptr, napi_get_cb_info(env_ptr, info_ptr, &n, args.data(), nullptr, &p_ptr));
            auto* callback_ptr = static_cast<CCallback*>(p_ptr);
            auto engine_ptr = callback_ptr->m_pEngine.lock();
            if (!engine_ptr)
                throw std::runtime_error("Node script engine expired");
            engine_ptr->requireActive();
            return engine_ptr->operation(callback_ptr->m_op, args);
        } catch (const std::exception& e) {
            napi_throw_error(env_ptr, nullptr, e.what());
        } catch (...) {
            napi_throw_error(env_ptr, nullptr, "native exception");
        }
        return nullptr;
    }
    void install(const char* name_ptr, Operation op) {
        auto data_ptr = memory::make_unique<CCallback>(CCallback{weak_from_this(), op});
        napi_value fn_ptr{};
        check(m_pEnv, napi_create_function(m_pEnv, name_ptr, NAPI_AUTO_LENGTH, dispatch,
                                           data_ptr.get(), &fn_ptr));
        check(m_pEnv,
              napi_add_finalizer(m_pEnv, fn_ptr, data_ptr.get(), finalize, nullptr, nullptr));
        data_ptr.release(); // JS function now owns callback data, even if publishing throws.
        setGlobal(name_ptr, fn_ptr);
    }
    void initialize() {
        CScope scope(m_pEnv);
        // Never overwrite a previous adapter's callbacks in the same realm.
        bool present_bool{};
        check(m_pEnv,
              napi_has_named_property(m_pEnv, m_realm.get(), "__lo6rs_describe", &present_bool));
        if (present_bool)
            throw std::invalid_argument("realm already initialized");
        install("__lo6rs_describe", Operation::DESCRIBE);
        install("__lo6rs_get", Operation::GET);
        install("__lo6rs_set", Operation::SET);
        install("__lo6rs_invoke", Operation::INVOKE);
        install("__lo6rs_generic", Operation::GENERIC);
        install("__lo6rs_bitfield", Operation::BITFIELD);
        install("__lo6rs_host_call", Operation::HOST_CALL);
        (void)call(m_evaluator.get(), {str(detail::BOOTSTRAP)});
    }
    napi_value operation(Operation op, const std::vector<napi_value>& a) {
        auto result = m_bridge.operation(
            op, a.size(), [&](std::size_t i) { return CObjectToken{id(a.at(i))}; },
            [&](std::size_t i) { return string(a.at(i)); },
            [&](std::size_t i) { return unpack(a.at(i), a.at(i + 1)); });
        if (auto* value_ptr = std::get_if<CValue>(&result))
            return pack(*value_ptr);
        const auto& d = std::get<CDescription>(result);
        auto payload_ptr = array(2), fields_ptr = array(d.m_properties.size()),
             methods_ptr = array(d.m_methods.size());
        std::uint32_t i = 0;
        for (auto& p : d.m_properties)
            put(fields_ptr, i++, str(p.m_programmatic));
        i = 0;
        for (auto& m : d.m_methods)
            put(methods_ptr, i++, str(m.m_programmatic));
        put(payload_ptr, 0, fields_ptr);
        put(payload_ptr, 1, methods_ptr);
        return pair("description", payload_ptr);
    }
    void bindGlobal(std::string_view name, const char* fn_ptr, std::size_t index) {
        detail::validate_binding_name(name);
        setGlobal(name, helper(fn_ptr, {num(static_cast<double>(index))}));
    }
    struct CRetained {
        std::weak_ptr<CImpl> m_pEngine;
        std::thread::id m_owner;
        std::uint32_t m_id = 0;
        ~CRetained() {
            if (!m_id || std::this_thread::get_id() != m_owner)
                return;
            if (auto e_ptr = m_pEngine.lock(); e_ptr && e_ptr->m_bActive) {
                try {
                    CScope scope(e_ptr->m_pEnv);
                    (void)e_ptr->helper("__lo6rs_release", {e_ptr->num(m_id)});
                } catch (...) {
                }
            }
        }
        CValue invoke(const Array& args) const {
            if (std::this_thread::get_id() != m_owner)
                throw std::logic_error("retained callable used on another thread");
            auto e_ptr = m_pEngine.lock();
            if (!e_ptr)
                throw std::runtime_error("retained script engine expired");
            e_ptr->requireActive();
            CScope scope(e_ptr->m_pEnv);
            return e_ptr->unpackPair(
                e_ptr->helper("__lo6rs_call_retained", {e_ptr->num(m_id), e_ptr->pack(args)}));
        }
    };
    CSession::Callable retain(std::string_view name) {
        if (m_nextRetained > std::numeric_limits<std::uint32_t>::max())
            throw std::overflow_error("retained callable identity exhausted");
        auto handle_ptr = memory::make_shared<CRetained>();
        handle_ptr->m_pEngine = weak_from_this();
        handle_ptr->m_owner = m_owner;
        CSession::Callable result = CSession::retainCallable(
            [handle_ptr](const Array& args) { return handle_ptr->invoke(args); });
        auto id = static_cast<std::uint32_t>(m_nextRetained++);
        (void)helper("__lo6rs_capture", {str(name), num(id)});
        handle_ptr->m_id = id;
        return result;
    }
};
CNodeEngine::CNodeEngine(napi_env env_ptr, napi_value realm_ptr, napi_value evaluator_ptr)
    : m_pImpl(memory::make_shared<CImpl>(env_ptr, realm_ptr, evaluator_ptr, nullptr)) {
    m_pImpl->initialize();
}
CNodeEngine::CNodeEngine(napi_env env_ptr, napi_value realm_ptr, napi_value evaluator_ptr,
                         CSession& session)
    : m_pImpl(memory::make_shared<CImpl>(env_ptr, realm_ptr, evaluator_ptr, &session)) {
    m_pImpl->initialize();
}
CNodeEngine::~CNodeEngine() {
    // The host can retain the realm after this adapter dies. Clear native
    // function roots even in that case, and invalidate native callbacks.
    try {
        m_pImpl->requireActive();
        CScope scope(m_pImpl->m_pEnv);
        (void)m_pImpl->helper("__lo6rs_clear_retained", {});
    } catch (...) {
        // Teardown cannot propagate a script exception.
    }
    m_pImpl->m_bActive = false;
}
void CNodeEngine::bind(std::string_view name, CObject& o) {
    m_pImpl->requireActive();
    CScope scope(m_pImpl->m_pEnv);
    m_pImpl->bindGlobal(name, "__lo6rs_wrap", m_pImpl->m_bridge.m_session.bind(o).m_id);
}
void CNodeEngine::bind(std::string_view name, const CObject& o) {
    m_pImpl->requireActive();
    CScope scope(m_pImpl->m_pEnv);
    m_pImpl->bindGlobal(name, "__lo6rs_wrap", m_pImpl->m_bridge.m_session.bind(o).m_id);
}
void CNodeEngine::bindListItem(std::string_view name, const CListBase& list, std::int32_t index) {
    m_pImpl->requireActive();
    CScope scope(m_pImpl->m_pEnv);
    if (!list.validId(index))
        throw std::invalid_argument("invalid list item");
    m_pImpl->bindGlobal(name, "__lo6rs_list", m_pImpl->m_bridge.listId({&list, index}));
}
CValue CNodeEngine::evaluate(std::string_view source) {
    m_pImpl->requireActive();
    CScope scope(m_pImpl->m_pEnv);
    return m_pImpl->primitive(m_pImpl->call(m_pImpl->m_evaluator.get(), {m_pImpl->str(source)}));
}
CValue CNodeEngine::callGlobal(std::string_view name, const Array& args) {
    m_pImpl->requireActive();
    validate_name(name);
    CScope scope(m_pImpl->m_pEnv);
    return m_pImpl->unpackPair(
        m_pImpl->helper("__lo6rs_call", {m_pImpl->str(name), m_pImpl->pack(args)}));
}
bool CNodeEngine::hasGlobalCallable(std::string_view name) {
    m_pImpl->requireActive();
    validate_name(name);
    CScope scope(m_pImpl->m_pEnv);
    return std::get<bool>(
        m_pImpl->primitive(m_pImpl->helper("__lo6rs_has_callable", {m_pImpl->str(name)})));
}
CSession::Callable CNodeEngine::retainGlobalCallable(std::string_view name) {
    m_pImpl->requireActive();
    validate_name(name);
    CScope scope(m_pImpl->m_pEnv);
    return m_pImpl->retain(name);
}
void CNodeEngine::bindHostCallable(std::string name, CSession::Callable fn) {
    m_pImpl->requireActive();
    m_pImpl->m_bridge.bindHostCallable(std::move(name), std::move(fn));
}
} // namespace lo6rs::scripting
