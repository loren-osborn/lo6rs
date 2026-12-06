/** @file
 * @brief Engine-private registration and invocation of trusted host functions.
 */
#pragma once
#include <lo6rs/scripting/session.hpp>

namespace lo6rs::scripting::detail {
/// A registry belongs to an engine instance, even when it borrows a Session.
class CHostCallables {
    ilcpl::CCallableDirectory m_callables{memory::resource()};

public:
    void bind(std::string name, CSession::Callable callable) {
        if (!callable || name.empty() || m_callables.find(name))
            throw std::invalid_argument("empty or duplicate host callable");
        auto retained = CSession::RetainedCallable::bind(std::move(callable), memory::resource());
        if (!retained || !m_callables.set(name, retained->handle()))
            throw std::overflow_error("unable to register host callable");
    }
    /// Retain the selected identity before decoding arguments. Insertions
    /// cannot invalidate the active target; mutable captures remain shared.
    template <class ReadArguments>
    CValue invoke(const std::string& name, ReadArguments&& read_arguments) {
        auto callable = CSession::RetainedCallable::fromHandle(m_callables.find(name));
        if (!callable)
            throw std::invalid_argument("host callable not exposed");
        return (*callable)(read_arguments());
    }
};
} // namespace lo6rs::scripting::detail
