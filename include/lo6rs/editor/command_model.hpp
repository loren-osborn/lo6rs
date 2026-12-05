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
    bool keep_open = true;
    std::string message;
};
/// Shared terminal command vocabulary; does not own its session or backend.
class CCommandModel {
    CSession& m_session;
    CBackend* m_pBackend;
    static std::size_t index_token(std::string_view token) {
        std::size_t index{};
        auto r = std::from_chars(token.data(), token.data() + token.size(), index);
        if (r.ec != std::errc{} || r.ptr != token.data() + token.size())
            throw std::invalid_argument("invalid path index");
        return index;
    }
    static std::vector<std::size_t> path_token(std::string_view token) {
        std::vector<std::size_t> path;
        if (token == ".")
            return path;
        while (true) {
            auto slash = token.find('/');
            path.push_back(index_token(token.substr(0, slash)));
            if (slash == std::string_view::npos)
                return path;
            token.remove_prefix(slash + 1);
        }
    }

public:
    explicit CCommandModel(CSession& s, CBackend* pBackend = nullptr)
        : m_session(s), m_pBackend(pBackend) {}
    std::vector<std::string> rows() const {
        std::vector<std::string> lines{std::string(m_session.inspect().classInfo().name().human)};
        for (auto& f : m_session.fields()) {
            std::string line =
                std::string(f.name.programmatic) + " (" + std::string(f.name.human) + ") = ";
            try {
                line += m_session.text(f.name.programmatic);
            } catch (const std::exception&) {
                line += "<unavailable>";
            }
            if (f.presentation == PropertyPresentation::NON_EDITABLE)
                line += " [non-editable]";
            if (f.inferred)
                line += " [inferred]";
            lines.push_back(std::move(line));
        }
        for (auto& c : m_session.composites()) {
            std::string line =
                std::string(c.name.programmatic) + " (" + std::string(c.name.human) + ") =";
            try {
                for (auto& value : m_session.composite_text(c.name.programmatic))
                    line += " " + value;
            } catch (const std::exception&) {
                line += " <unavailable>";
            }
            lines.push_back(std::move(line));
        }
        for (auto& field : m_session.generic_fields())
            if (!field.promoted)
                lines.push_back("Unknown " + std::string(field.key) + " = " + field.value.render());
        std::string objects = "Objects:";
        for (auto& id : m_session.object_names())
            objects += " " + id;
        lines.push_back(std::move(objects));
        for (auto pList : list_registry()) {
            std::string row = "List " + std::string(pList->name().human) + ":";
            for (auto id : pList->ids())
                row += " " + pList->item_name(id).human;
            lines.push_back(std::move(row));
        }
        std::string methods = "Methods:";
        for (auto pM : m_session.inspect().classInfo().methods())
            methods += " " + pM->name().programmatic;
        lines.push_back(std::move(methods));
        return lines;
    }
    static constexpr std::string_view help =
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
                m_session.edit_composite_interactively(n, *m_pBackend);
            } else if (op == "set-composite") {
                cmd >> n;
                m_session.edit_composite_text(n, cmd);
            } else if (op == "set") {
                read_field_name();
                std::string value;
                std::getline(cmd >> std::ws, value);
                m_session.edit_text(n, value);
            } else if (op == "set-generic" || op == "add-generic" || op == "erase-generic") {
                read_field_name();
                if (op == "erase-generic") {
                    cmd >> std::ws;
                    if (cmd.peek() != EOF)
                        throw std::invalid_argument("trailing erase input");
                    m_session.erase_generic(n);
                } else {
                    std::string value;
                    std::getline(cmd >> std::ws, value);
                    if (op == "add-generic")
                        m_session.add_generic_text(std::move(n), value);
                    else
                        m_session.edit_generic_text(n, value);
                }
            } else if (op == "set-at" || op == "insert-at" || op == "erase-at") {
                std::string path, index, value;
                read_field_name();
                if (!(cmd >> path))
                    throw std::invalid_argument("missing collection path");
                auto indices = path_token(path);
                if (op == "set-at") {
                    std::getline(cmd >> std::ws, value);
                    m_session.edit_path_text(n, indices, value);
                } else {
                    if (!(cmd >> index))
                        throw std::invalid_argument("missing collection index");
                    auto i = index_token(index);
                    if (op == "insert-at") {
                        std::getline(cmd >> std::ws, value);
                        m_session.insert_path_text(n, indices, i, value);
                    } else {
                        cmd >> std::ws;
                        if (cmd.peek() != EOF)
                            throw std::invalid_argument("trailing erase input");
                        m_session.erase_path(n, indices, i);
                    }
                }
            } else if (op == "edit") {
                read_field_name();
                if (!m_pBackend)
                    throw std::logic_error("no interactive editor backend");
                m_session.edit_interactively(n, *m_pBackend);
            } else if (op == "follow") {
                cmd >> n;
                std::vector<std::size_t> path;
                for (std::string token; cmd >> token;) {
                    path.push_back(index_token(token));
                }
                m_session.follow_path(n, path);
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
                return {true, m_session.invoke_text(n, cmd)};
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
