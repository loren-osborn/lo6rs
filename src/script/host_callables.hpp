/** @file
 * @brief Engine-private registration and invocation of trusted host functions.
 */
#pragma once
#include <lo6rs/scripting/session.hpp>

namespace lo6rs::scripting::detail {
/// A registry belongs to an engine instance, even when it borrows a Session.
class CHostCallables {
    memory::UnorderedMap<std::string, CSession::Callable> m_callables;

public:
    void bind(std::string name, CSession::Callable callable) {
        if (!callable || !m_callables.emplace(std::move(name), std::move(callable)).second)
            throw std::invalid_argument("empty or duplicate host callable");
    }
    /// The append-only map preserves the selected callable's reference across
    /// insertions, including during argument decoding. Never copy the callable:
    /// a mutable capture belongs to the registered function instance.
    template <class ReadArguments>
    CValue invoke(const std::string& name, ReadArguments&& read_arguments) {
        auto it = m_callables.find(name);
        if (it == m_callables.end())
            throw std::invalid_argument("host callable not exposed");
        auto& callable = it->second;
        return callable(read_arguments());
    }
};
} // namespace lo6rs::scripting::detail
