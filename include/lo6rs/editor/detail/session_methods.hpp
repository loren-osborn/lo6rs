/** @file
 * @brief Reflected method invocation and readable argument/result encoding.
 */
#pragma once
#include <lo6rs/editor/detail/session_declaration.hpp>

namespace lo6rs::editor {
inline std::any Session::invoke(std::string_view n, const std::vector<std::any>& args) {
    history_.require_no_group();
    auto& o = inspect();
    auto& m = o.class_info().method(n);
    return read_only() ? m.invoke(o, args) : m.invoke(selected(), args);
}

inline std::string Session::invoke_text(std::string_view n, std::istream& input) {
    auto& m = inspect().class_info().method(n);
    std::vector<std::any> args;
    auto c = context();
    auto& f = readable_format();
    for (auto& p : m.parameters()) {
        if (p.passing == Passing::mutable_reference)
            throw std::invalid_argument(
                "text method editor cannot supply native mutable reference");
        args.push_back(p.type->read_default(input, f, c));
    }
    input >> std::ws;
    if (input.peek() != EOF)
        throw std::invalid_argument("trailing method input");
    auto result = invoke(n, args);
    if (m.return_passing() != Passing::value)
        result = m.return_type().copy_reference(result,
                                                m.return_passing() == Passing::const_reference);
    std::ostringstream out;
    m.return_type().write_value(out, result, f, c);
    return out.str();
}
} // namespace lo6rs::editor
