/** @file
 * @brief Native side of the shared JavaScript wrapper protocol (no engine SDK).
 */
#pragma once
#include <lo6rs/scripting.hpp>
#include "host_callables.hpp"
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
enum class Operation { DESCRIBE, GET, SET, INVOKE, GENERIC, BITFIELD, HOST_CALL };
using OperationResult = std::variant<CValue, CDescription>;

/// State scoped to one adapter/realm. Session may be borrowed; list wrapper
/// identities and host operations are local to this bridge, not the Session.
class CJavaScriptBridge {
    CSession m_ownedSession;
    memory::Vector<CListToken> m_lists;
    CHostCallables m_hostCallables;

public:
    CSession& m_session;
    explicit CJavaScriptBridge(CSession* external_ptr)
        : m_session(external_ptr ? *external_ptr : m_ownedSession) {}
    CJavaScriptBridge(const CJavaScriptBridge&) = delete;
    CJavaScriptBridge& operator=(const CJavaScriptBridge&) = delete;
    std::size_t listId(CListToken t) {
        auto i = std::find(m_lists.begin(), m_lists.end(), t);
        if (i != m_lists.end())
            return static_cast<std::size_t>(i - m_lists.begin());
        m_lists.push_back(t);
        return m_lists.size() - 1;
    }
    CListToken listToken(std::size_t id) const {
        return m_lists.at(id);
    }
    void bindHostCallable(std::string name, CSession::Callable callable) {
        validate_name(name);
        m_hostCallables.bind(std::move(name), std::move(callable));
    }
    /// Decode arguments lazily with SDK-specific readers. Dispatch and arity
    /// checks are shared; the caller encodes the value/description or reports
    /// exceptions using its engine's ABI. No engine handle crosses this seam.
    template <class Token, class Text, class ReadValue>
    OperationResult operation(Operation op, std::size_t n, Token token, Text text,
                              ReadValue value) {
        switch (op) {
        case Operation::DESCRIBE:
            if (n == 1)
                return m_session.describe(token(0));
            break;
        case Operation::GET:
            if (n == 2)
                return m_session.get(token(0), text(1));
            break;
        case Operation::SET:
            if (n == 4) {
                m_session.set(token(0), text(1), value(2));
                return CValue{};
            }
            break;
        case Operation::INVOKE:
            if (n >= 2 && n % 2 == 0) {
                Array args;
                for (std::size_t i = 2; i < n; i += 2)
                    args.push_back(value(i));
                return m_session.invoke(token(0), text(1), args);
            }
            break;
        case Operation::GENERIC:
            if (n >= 2) {
                auto command = text(0);
                auto t = token(1);
                if (command == "keys" && n == 2) {
                    Array keys;
                    for (auto& key : m_session.genericKeys(t))
                        keys.emplace_back(std::move(key));
                    return CValue(std::move(keys));
                }
                if (command == "get" && n == 3)
                    return m_session.genericGet(t, text(2));
                if (command == "set" && n == 4)
                    m_session.genericSet(t, text(2), text(3));
                else if (command == "add" && n == 4)
                    m_session.genericAdd(t, text(2), text(3));
                else if (command == "erase" && n == 3)
                    m_session.genericErase(t, text(2));
                else
                    break;
                return CValue{};
            }
            break;
        case Operation::BITFIELD:
            if (n == 4 && text(0) == "get")
                return m_session.getBitfield(token(1), text(2), text(3));
            if (n == 6 && text(0) == "set") {
                m_session.setBitfield(token(1), text(2), text(3), value(4));
                return CValue{};
            }
            break;
        case Operation::HOST_CALL:
            if (n == 3) {
                return m_hostCallables.invoke(text(0), [&] {
                    auto args = value(1);
                    auto* items_ptr = std::get_if<Array>(&args);
                    if (!items_ptr)
                        throw std::invalid_argument("expected host call array");
                    return std::move(*items_ptr);
                });
            }
            break;
        }
        throw std::invalid_argument("invalid script operation or argument count");
    }
};
} // namespace lo6rs::scripting::detail
