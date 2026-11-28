#include <lo6rs/node.hpp>
#include "script_bootstrap.hpp"
#include <thread>

namespace lo6rs::scripting {
namespace {
void check(napi_env env, napi_status status) {
    if (status == napi_ok)
        return;
    bool pending = false;
    if (napi_is_exception_pending(env, &pending) == napi_ok && pending) {
        napi_value exception{};
        if (napi_get_and_clear_last_exception(env, &exception) == napi_ok) {
            napi_value message{};
            std::size_t n{};
            // Error conversion may itself run trusted JavaScript. Never leave
            // a second pending exception crossing a native API boundary.
            if (napi_coerce_to_string(env, exception, &message) == napi_ok &&
                napi_get_value_string_utf8(env, message, nullptr, 0, &n) == napi_ok && n <= 65536) {
                std::string text(n + 1, '\0');
                if (napi_get_value_string_utf8(env, message, text.data(), text.size(), &n) ==
                    napi_ok) {
                    text.resize(n);
                    throw std::runtime_error(text);
                }
            }
            if (napi_is_exception_pending(env, &pending) == napi_ok && pending)
                napi_get_and_clear_last_exception(env, &exception);
        }
        throw std::runtime_error("JavaScript exception in Node adapter");
    }
    throw std::runtime_error("Node-API operation failed: " + std::to_string(status));
}
struct Scope {
    napi_env env;
    napi_handle_scope scope{};
    explicit Scope(napi_env e) : env(e) {
        check(env, napi_open_handle_scope(env, &scope));
    }
    ~Scope() {
        napi_close_handle_scope(env, scope);
    }
};
struct Root {
    napi_env env;
    napi_ref ref{};
    explicit Root(napi_env e) : env(e) {}
    ~Root() {
        if (ref)
            napi_delete_reference(env, ref);
    }
    void set(napi_value value) {
        check(env, napi_create_reference(env, value, 1, &ref));
    }
    napi_value get() const {
        napi_value result{};
        check(env, napi_get_reference_value(env, ref, &result));
        if (!result)
            throw std::runtime_error("expired Node reference");
        return result;
    }
    Root(const Root&) = delete;
    Root& operator=(const Root&) = delete;
};
void validate_name(std::string_view name) {
    if (name.empty() || name.find('\0') != std::string_view::npos || name.starts_with("__lo6rs_"))
        throw std::invalid_argument("invalid script name");
}
} // namespace

struct NodeEngine::Impl : std::enable_shared_from_this<Impl> {
    napi_env env;
    const std::thread::id owner = std::this_thread::get_id();
    Session owned_session;
    Session& session;
    Root realm, evaluator;
    memory::Vector<ListToken> lists;
    memory::UnorderedMap<std::string, Session::Callable> host_callables;
    std::uint64_t next_retained = 1;
    bool active = true;

    Impl(napi_env e, napi_value r, napi_value eval, Session* s)
        : env(e), session(s ? *s : owned_session), realm(e), evaluator(e) {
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
        auto n = number(v);
        if (!std::isfinite(n) || n < 0 || n > 9007199254740991.0 || std::trunc(n) != n ||
            static_cast<long double>(n) >
                static_cast<long double>(std::numeric_limits<std::size_t>::max()))
            throw std::invalid_argument("invalid token");
        return static_cast<std::size_t>(n);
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
    std::size_t list_id(ListToken t) {
        auto i = std::find(lists.begin(), lists.end(), t);
        if (i != lists.end())
            return static_cast<std::size_t>(i - lists.begin());
        lists.push_back(t);
        return lists.size() - 1;
    }
    napi_value pack(const Value& v, std::size_t depth = 0) {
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
                else if constexpr (std::same_as<T, ObjectToken>)
                    return pair("object", num(static_cast<double>(x.id)));
                else if constexpr (std::same_as<T, ListToken>)
                    return pair("list", num(static_cast<double>(list_id(x))));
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
    Value primitive(napi_value v) const {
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
    Value unpack(napi_value tag, napi_value v, std::size_t depth = 0) {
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
            return ObjectToken{id(v)};
        if (t == "list")
            return lists.at(id(v));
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
    Value unpack_pair(napi_value v, std::size_t depth = 0) {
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
    enum class Operation { describe, get, set, invoke, generic, bitfield, host_call };
    struct Callback {
        std::weak_ptr<Impl> engine;
        Operation op;
    };
    static void finalize(napi_env, void* p, void*) noexcept {
        memory::Deleter<Callback>{}(static_cast<Callback*>(p));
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
            auto* callback = static_cast<Callback*>(p);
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
        auto data = memory::make_unique<Callback>(Callback{weak_from_this(), op});
        napi_value fn{};
        check(env, napi_create_function(env, name, NAPI_AUTO_LENGTH, dispatch, data.get(), &fn));
        check(env, napi_add_finalizer(env, fn, data.get(), finalize, nullptr, nullptr));
        data.release(); // JS function now owns callback data, even if publishing throws.
        set_global(name, fn);
    }
    void initialize() {
        Scope scope(env);
        // Never overwrite a previous adapter's callbacks in the same realm.
        bool present{};
        check(env, napi_has_named_property(env, realm.get(), "__lo6rs_describe", &present));
        if (present)
            throw std::invalid_argument("realm already initialized");
        install("__lo6rs_describe", Operation::describe);
        install("__lo6rs_get", Operation::get);
        install("__lo6rs_set", Operation::set);
        install("__lo6rs_invoke", Operation::invoke);
        install("__lo6rs_generic", Operation::generic);
        install("__lo6rs_bitfield", Operation::bitfield);
        install("__lo6rs_host_call", Operation::host_call);
        (void)call(evaluator.get(), {str(detail::bootstrap)});
    }
    napi_value operation(Operation op, const std::vector<napi_value>& a) {
        auto n = a.size();
        auto token = [&](std::size_t i) { return ObjectToken{id(a.at(i))}; };
        auto text = [&](std::size_t i) { return string(a.at(i)); };
        auto value = [&](std::size_t i) { return unpack(a.at(i), a.at(i + 1)); };
        switch (op) {
        case Operation::describe:
            if (n == 1) {
                auto d = session.describe(token(0));
                auto payload = array(2), fields = array(d.properties.size()),
                     methods = array(d.methods.size());
                std::uint32_t i = 0;
                for (auto& p : d.properties)
                    put(fields, i++, str(p.programmatic));
                i = 0;
                for (auto& m : d.methods)
                    put(methods, i++, str(m.programmatic));
                put(payload, 0, fields);
                put(payload, 1, methods);
                return pair("description", payload);
            }
            break;
        case Operation::get:
            if (n == 2)
                return pack(session.get(token(0), text(1)));
            break;
        case Operation::set:
            if (n == 4) {
                session.set(token(0), text(1), value(2));
                return pack({});
            }
            break;
        case Operation::invoke:
            if (n >= 2 && n % 2 == 0) {
                Array args;
                for (std::size_t i = 2; i < n; i += 2)
                    args.push_back(value(i));
                return pack(session.invoke(token(0), text(1), args));
            }
            break;
        case Operation::generic:
            if (n >= 2) {
                auto command = text(0);
                auto t = token(1);
                if (command == "keys" && n == 2) {
                    Array keys;
                    for (auto& key : session.generic_keys(t))
                        keys.emplace_back(std::move(key));
                    return pack(keys);
                }
                if (command == "get" && n == 3)
                    return pack(session.generic_get(t, text(2)));
                if (command == "set" && n == 4)
                    session.generic_set(t, text(2), text(3));
                else if (command == "add" && n == 4)
                    session.generic_add(t, text(2), text(3));
                else if (command == "erase" && n == 3)
                    session.generic_erase(t, text(2));
                else
                    break;
                return pack({});
            }
            break;
        case Operation::bitfield:
            if (n == 4 && text(0) == "get")
                return pack(session.get_bitfield(token(1), text(2), text(3)));
            if (n == 6 && text(0) == "set") {
                session.set_bitfield(token(1), text(2), text(3), value(4));
                return pack({});
            }
            break;
        case Operation::host_call:
            if (n == 3) {
                auto i = host_callables.find(text(0));
                if (i == host_callables.end())
                    throw std::invalid_argument("host callable not exposed");
                auto args = value(1);
                auto* items = std::get_if<Array>(&args);
                if (!items)
                    throw std::invalid_argument("expected host call array");
                auto fn = i->second;
                return pack(fn(*items));
            }
            break;
        }
        throw std::invalid_argument("invalid script operation or argument count");
    }
    void bind_global(std::string_view name, const char* fn, std::size_t index) {
        validate_name(name);
        if (name == "lo6rsProperties" || name == "lo6rsGeneric" || name == "lo6rsBitfield" ||
            name == "lo6rsHost")
            throw std::invalid_argument("reserved global");
        set_global(name, helper(fn, {num(static_cast<double>(index))}));
    }
    struct Retained {
        std::weak_ptr<Impl> engine;
        std::thread::id owner;
        std::uint32_t id = 0;
        ~Retained() {
            if (!id || std::this_thread::get_id() != owner)
                return;
            if (auto e = engine.lock(); e && e->active) {
                try {
                    Scope scope(e->env);
                    (void)e->helper("__lo6rs_release", {e->num(id)});
                } catch (...) {
                }
            }
        }
        Value invoke(const Array& args) const {
            if (std::this_thread::get_id() != owner)
                throw std::logic_error("retained callable used on another thread");
            auto e = engine.lock();
            if (!e)
                throw std::runtime_error("retained script engine expired");
            e->require_active();
            Scope scope(e->env);
            return e->unpack_pair(e->helper("__lo6rs_call_retained", {e->num(id), e->pack(args)}));
        }
    };
    Session::Callable retain(std::string_view name) {
        if (next_retained > std::numeric_limits<std::uint32_t>::max())
            throw std::overflow_error("retained callable identity exhausted");
        auto handle = memory::make_shared<Retained>();
        handle->engine = weak_from_this();
        handle->owner = owner;
        Session::Callable result = [handle](const Array& args) { return handle->invoke(args); };
        auto id = static_cast<std::uint32_t>(next_retained++);
        (void)helper("__lo6rs_capture", {str(name), num(id)});
        handle->id = id;
        return result;
    }
};
NodeEngine::NodeEngine(napi_env env, napi_value realm, napi_value evaluator)
    : impl_(memory::make_shared<Impl>(env, realm, evaluator, nullptr)) {
    impl_->initialize();
}
NodeEngine::NodeEngine(napi_env env, napi_value realm, napi_value evaluator, Session& session)
    : impl_(memory::make_shared<Impl>(env, realm, evaluator, &session)) {
    impl_->initialize();
}
NodeEngine::~NodeEngine() {
    // The host can retain the realm after this adapter dies. Clear native
    // function roots even in that case, and invalidate native callbacks.
    try {
        impl_->require_active();
        Scope scope(impl_->env);
        (void)impl_->helper("__lo6rs_clear_retained", {});
    } catch (...) {
        // Teardown cannot propagate a script exception.
    }
    impl_->active = false;
}
void NodeEngine::bind(std::string_view name, CObject& o) {
    impl_->require_active();
    Scope scope(impl_->env);
    impl_->bind_global(name, "__lo6rs_wrap", impl_->session.bind(o).id);
}
void NodeEngine::bind(std::string_view name, const CObject& o) {
    impl_->require_active();
    Scope scope(impl_->env);
    impl_->bind_global(name, "__lo6rs_wrap", impl_->session.bind(o).id);
}
void NodeEngine::bind_list_item(std::string_view name, const CListBase& list, std::int32_t index) {
    impl_->require_active();
    Scope scope(impl_->env);
    if (!list.valid_id(index))
        throw std::invalid_argument("invalid list item");
    impl_->bind_global(name, "__lo6rs_list", impl_->list_id({&list, index}));
}
Value NodeEngine::evaluate(std::string_view source) {
    impl_->require_active();
    Scope scope(impl_->env);
    return impl_->primitive(impl_->call(impl_->evaluator.get(), {impl_->str(source)}));
}
Value NodeEngine::call_global(std::string_view name, const Array& args) {
    impl_->require_active();
    validate_name(name);
    Scope scope(impl_->env);
    return impl_->unpack_pair(impl_->helper("__lo6rs_call", {impl_->str(name), impl_->pack(args)}));
}
bool NodeEngine::has_global_callable(std::string_view name) {
    impl_->require_active();
    validate_name(name);
    Scope scope(impl_->env);
    return std::get<bool>(
        impl_->primitive(impl_->helper("__lo6rs_has_callable", {impl_->str(name)})));
}
Session::Callable NodeEngine::retain_global_callable(std::string_view name) {
    impl_->require_active();
    validate_name(name);
    Scope scope(impl_->env);
    return impl_->retain(name);
}
void NodeEngine::bind_host_callable(std::string name, Session::Callable fn) {
    impl_->require_active();
    validate_name(name);
    if (!fn || !impl_->host_callables.emplace(std::move(name), std::move(fn)).second)
        throw std::invalid_argument("empty or duplicate host callable");
}
} // namespace lo6rs::scripting
