/** @file
 * @brief Toolkit-independent command parsing and textual presentation.
 */
#pragma once
#include <lo6rs/editor/session.hpp>
#include <charconv>

namespace lo6rs::editor {
// Shared semantic commands. A terminal backend can expose the command model;
// graphical backends may also perform typed edits using their own widgets.
struct CCommandResult {
    bool m_bKeepOpen = true;
    std::string m_message;
};
/// Shared terminal command vocabulary; does not own its session or backend.
class CCommandModel {
    CSession& m_session;
    CBackend* m_pBackend;
    static std::size_t indexToken(std::string_view token) {
        std::size_t index{};
        auto r = std::from_chars(token.data(), token.data() + token.size(), index);
        if (r.ec != std::errc{} || r.ptr != token.data() + token.size())
            throw std::invalid_argument("invalid path index");
        return index;
    }
    static std::vector<std::size_t> pathToken(std::string_view token) {
        std::vector<std::size_t> path;
        if (token == ".")
            return path;
        while (true) {
            auto slash = token.find('/');
            path.push_back(indexToken(token.substr(0, slash)));
            if (slash == std::string_view::npos)
                return path;
            token.remove_prefix(slash + 1);
        }
    }

public:
    explicit CCommandModel(CSession& s, CBackend* backend_ptr = nullptr)
        : m_session(s), m_pBackend(backend_ptr) {}
    std::vector<std::string> rows() const {
        std::vector<std::string> lines{std::string(m_session.inspect().classInfo().name().m_human)};
        for (auto& f : m_session.fields()) {
            std::string line = std::string(f.m_name.m_programmatic) + " (" +
                               std::string(f.m_name.m_human) + ") = ";
            try {
                line += m_session.text(f.m_name.m_programmatic);
            } catch (const std::exception&) {
                line += "<unavailable>";
            }
            if (f.m_presentation == PropertyPresentation::NON_EDITABLE)
                line += " [non-editable]";
            if (f.m_bInferred)
                line += " [inferred]";
            lines.push_back(std::move(line));
        }
        for (auto& c : m_session.composites()) {
            std::string line =
                std::string(c.m_name.m_programmatic) + " (" + std::string(c.m_name.m_human) + ") =";
            try {
                for (auto& value : m_session.compositeText(c.m_name.m_programmatic))
                    line += " " + value;
            } catch (const std::exception&) {
                line += " <unavailable>";
            }
            lines.push_back(std::move(line));
        }
        for (auto& field : m_session.genericFields())
            if (!field.m_pPromoted)
                lines.push_back("Unknown " + std::string(field.m_key) + " = " +
                                field.m_value.render());
        std::string objects = "Objects:";
        for (auto& id : m_session.objectNames())
            objects += " " + id;
        lines.push_back(std::move(objects));
        for (auto list_ptr : list_registry()) {
            std::string row = "List " + std::string(list_ptr->name().m_human) + ":";
            for (auto id : list_ptr->ids())
                row += " " + list_ptr->itemName(id).m_human;
            lines.push_back(std::move(row));
        }
        std::string methods = "Methods:";
        for (auto m_ptr : m_session.inspect().classInfo().methods())
            methods += " " + m_ptr->name().m_programmatic;
        lines.push_back(std::move(methods));
        return lines;
    }
    static constexpr std::string_view HELP =
        "edit-composite NAME | set-composite NAME VALUES | set NAME VALUE | set-generic NAME VALUE "
        "| add-generic NAME VALUE | erase-generic NAME | set-at NAME PATH VALUE | insert-at NAME "
        "PATH INDEX VALUE | erase-at NAME PATH INDEX | edit NAME | follow NAME [INDEX ...] | "
        "select ID | create CLASS ID | duplicate ID | call NAME ARGS | back | undo | redo | list | "
        "quit";
    CCommandResult execute(std::string_view line) {
        try {
            std::istringstream cmd{std::string(line)};
            std::string op, n;
            cmd >> op;
            auto read_field_name = [&] {
                cmd >> std::ws;
                if (cmd.peek() == '"')
                    n = serialization::detail::quoted_read(cmd, 4096);
                else if (!(cmd >> n))
                    throw std::invalid_argument("missing property name");
            };
            if (op == "quit")
                return {false, {}};
            if (op == "edit-composite") {
                cmd >> n;
                if (!m_pBackend)
                    throw std::logic_error("no interactive editor backend");
                m_session.editCompositeInteractively(n, *m_pBackend);
            } else if (op == "set-composite") {
                cmd >> n;
                m_session.editCompositeText(n, cmd);
            } else if (op == "set") {
                read_field_name();
                std::string value;
                std::getline(cmd >> std::ws, value);
                m_session.editText(n, value);
            } else if (op == "set-generic" || op == "add-generic" || op == "erase-generic") {
                read_field_name();
                if (op == "erase-generic") {
                    cmd >> std::ws;
                    if (cmd.peek() != EOF)
                        throw std::invalid_argument("trailing erase input");
                    m_session.eraseGeneric(n);
                } else {
                    std::string value;
                    std::getline(cmd >> std::ws, value);
                    if (op == "add-generic")
                        m_session.addGenericText(std::move(n), value);
                    else
                        m_session.editGenericText(n, value);
                }
            } else if (op == "set-at" || op == "insert-at" || op == "erase-at") {
                std::string path, index, value;
                read_field_name();
                if (!(cmd >> path))
                    throw std::invalid_argument("missing collection path");
                auto indices = pathToken(path);
                if (op == "set-at") {
                    std::getline(cmd >> std::ws, value);
                    m_session.editPathText(n, indices, value);
                } else {
                    if (!(cmd >> index))
                        throw std::invalid_argument("missing collection index");
                    auto i = indexToken(index);
                    if (op == "insert-at") {
                        std::getline(cmd >> std::ws, value);
                        m_session.insertPathText(n, indices, i, value);
                    } else {
                        cmd >> std::ws;
                        if (cmd.peek() != EOF)
                            throw std::invalid_argument("trailing erase input");
                        m_session.erasePath(n, indices, i);
                    }
                }
            } else if (op == "edit") {
                read_field_name();
                if (!m_pBackend)
                    throw std::logic_error("no interactive editor backend");
                m_session.editInteractively(n, *m_pBackend);
            } else if (op == "follow") {
                cmd >> n;
                std::vector<std::size_t> path;
                for (std::string token; cmd >> token;) {
                    path.push_back(indexToken(token));
                }
                m_session.followPath(n, path);
            } else if (op == "select") {
                cmd >> n;
                m_session.select(n);
            } else if (op == "create") {
                std::string id;
                cmd >> n >> id;
                m_session.create(n, id);
            } else if (op == "duplicate") {
                cmd >> n;
                m_session.duplicate(n);
            } else if (op == "call") {
                cmd >> n;
                return {true, m_session.invokeText(n, cmd)};
            } else if (op == "back")
                m_session.back();
            else if (op == "undo")
                m_session.undo();
            else if (op == "redo")
                m_session.redo();
            else if (op == "list" || op.empty()) {
            } else
                return {true, "Unknown command"};
            return {true, {}};
        } catch (const std::exception& e) {
            return {true, std::string("Error: ") + e.what()};
        }
    }
};
} // namespace lo6rs::editor
