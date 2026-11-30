/** @file
 * @brief Native side of the shared JavaScript wrapper protocol (no engine SDK).
 */
#pragma once
#include <lo6rs/scripting.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace lo6rs::scripting::detail {
inline std::size_t checked_token(double n) {
    if (!std::isfinite(n) || n < 0 || n > 9007199254740991.0 || std::trunc(n) != n ||
        static_cast<long double>(n) >
            static_cast<long double>(std::numeric_limits<std::size_t>::max()))
        throw std::invalid_argument("invalid token");
    return static_cast<std::size_t>(n);
}
inline void validate_name(std::string_view name) {
    if (name.empty() || name.find('\0') != std::string_view::npos || name.starts_with("__lo6rs_"))
        throw std::invalid_argument("invalid script name");
}
inline void validate_binding_name(std::string_view name) {
    validate_name(name);
    if (name == "lo6rsProperties" || name == "lo6rsGeneric" || name == "lo6rsBitfield" ||
        name == "lo6rsHost")
        throw std::invalid_argument("reserved global");
}
enum class Operation { describe, get, set, invoke, generic, bitfield, host_call };
using OperationResult = std::variant<Value, Description>;

/// State scoped to one adapter/realm. Session may be borrowed; list wrapper
/// identities and host operations are local to this bridge, not the Session.
class JavaScriptBridge {
    Session owned_session_;
    memory::Vector<ListToken> lists_;
    memory::UnorderedMap<std::string, Session::Callable> host_callables_;

public:
    Session& session;
    explicit JavaScriptBridge(Session* external) : session(external ? *external : owned_session_) {}
    JavaScriptBridge(const JavaScriptBridge&) = delete;
    JavaScriptBridge& operator=(const JavaScriptBridge&) = delete;
    std::size_t list_id(ListToken t) {
        auto i = std::find(lists_.begin(), lists_.end(), t);
        if (i != lists_.end())
            return static_cast<std::size_t>(i - lists_.begin());
        lists_.push_back(t);
        return lists_.size() - 1;
    }
    ListToken list_token(std::size_t id) const {
        return lists_.at(id);
    }
    void bind_host_callable(std::string name, Session::Callable callable) {
        validate_name(name);
        if (!callable || !host_callables_.emplace(std::move(name), std::move(callable)).second)
            throw std::invalid_argument("empty or duplicate host callable");
    }
    /// Decode arguments lazily with SDK-specific readers. Dispatch and arity
    /// checks are shared; the caller encodes the value/description or reports
    /// exceptions using its engine's ABI. No engine handle crosses this seam.
    template <class Token, class Text, class ReadValue>
    OperationResult operation(Operation op, std::size_t n, Token token, Text text,
                              ReadValue value) {
        switch (op) {
        case Operation::describe:
            if (n == 1)
                return session.describe(token(0));
            break;
        case Operation::get:
            if (n == 2)
                return session.get(token(0), text(1));
            break;
        case Operation::set:
            if (n == 4) {
                session.set(token(0), text(1), value(2));
                return Value{};
            }
            break;
        case Operation::invoke:
            if (n >= 2 && n % 2 == 0) {
                Array args;
                for (std::size_t i = 2; i < n; i += 2)
                    args.push_back(value(i));
                return session.invoke(token(0), text(1), args);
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
                    return Value(std::move(keys));
                }
                if (command == "get" && n == 3)
                    return session.generic_get(t, text(2));
                if (command == "set" && n == 4)
                    session.generic_set(t, text(2), text(3));
                else if (command == "add" && n == 4)
                    session.generic_add(t, text(2), text(3));
                else if (command == "erase" && n == 3)
                    session.generic_erase(t, text(2));
                else
                    break;
                return Value{};
            }
            break;
        case Operation::bitfield:
            if (n == 4 && text(0) == "get")
                return session.get_bitfield(token(1), text(2), text(3));
            if (n == 6 && text(0) == "set") {
                session.set_bitfield(token(1), text(2), text(3), value(4));
                return Value{};
            }
            break;
        case Operation::host_call:
            if (n == 3) {
                auto i = host_callables_.find(text(0));
                if (i == host_callables_.end())
                    throw std::invalid_argument("host callable not exposed");
                auto& callable = i->second;
                auto args = value(1);
                auto* items = std::get_if<Array>(&args);
                if (!items)
                    throw std::invalid_argument("expected host call array");
                // Map entries are never erased, and insertion/rehash preserves
                // references. Invoke the registered instance, not a copy:
                // mutable callable state must persist across calls. Keep the
                // reference before decoding: decoding can execute trusted JS.
                return callable(*items);
            }
            break;
        }
        throw std::invalid_argument("invalid script operation or argument count");
    }
};
} // namespace lo6rs::scripting::detail
