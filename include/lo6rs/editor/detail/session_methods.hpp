/** @file
 * @brief Reflected method invocation and readable argument/result encoding.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>

namespace lo6rs::editor {
inline memory::any CSession::invoke(std::string_view n, const std::vector<memory::any>& args) {
    m_history.requireNoGroup();
    auto& o = inspect();
    auto& m = o.classInfo().method(n);
    return readOnly() ? m.invoke(o, args) : m.invoke(selected(), args);
}

inline std::string CSession::invokeText(std::string_view n, std::istream& input) {
    auto& m = inspect().classInfo().method(n);
    if (!m.semanticReturnType())
        throw std::invalid_argument("text method editor requires semantic descriptors");
    std::vector<memory::any> args;
    auto c = context();
    auto& f = readableFormat();
    for (auto& p : m.parameters()) {
        if (p.m_passing == Passing::MUTABLE_REFERENCE)
            throw std::invalid_argument(
                "text method editor cannot supply native mutable reference");
        args.push_back(p.m_pType->readDefault(input, f, c));
    }
    input >> std::ws;
    if (input.peek() != EOF)
        throw std::invalid_argument("trailing method input");
    auto result = invoke(n, args);
    if (m.returnPassing() != Passing::VALUE)
        result =
            m.returnType().copyReference(result, m.returnPassing() == Passing::CONST_REFERENCE);
    std::ostringstream out;
    m.returnType().writeValue(out, result, f, c);
    return out.str();
}
} // namespace lo6rs::editor
