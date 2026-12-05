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
    Session& session_;
    Backend* m_pBackend;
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
    explicit CCommandModel(Session& s, Backend* backend = nullptr)
        : session_(s), m_pBackend(backend) {}
    std::vector<std::string> rows() const {
        std::vector<std::string> lines{std::string(session_.inspect().class_info().name().human)};
        for (auto& f : session_.fields()) {
            std::string line =
                std::string(f.name.programmatic) + " (" + std::string(f.name.human) + ") = ";
            try {
                line += session_.text(f.name.programmatic);
            } catch (const std::exception&) {
                line += "<unavailable>";
            }
            if (f.presentation == PropertyPresentation::NON_EDITABLE)
                line += " [non-editable]";
            if (f.inferred)
                line += " [inferred]";
            lines.push_back(std::move(line));
        }
        for (auto& c : session_.composites()) {
            std::string line =
                std::string(c.name.programmatic) + " (" + std::string(c.name.human) + ") =";
            try {
                for (auto& value : session_.composite_text(c.name.programmatic))
                    line += " " + value;
            } catch (const std::exception&) {
                line += " <unavailable>";
            }
            lines.push_back(std::move(line));
        }
        for (auto& field : session_.generic_fields())
            if (!field.promoted)
                lines.push_back("Unknown " + std::string(field.key) + " = " + field.value.render());
        std::string objects = "Objects:";
        for (auto& id : session_.object_names())
            objects += " " + id;
        lines.push_back(std::move(objects));
        for (auto list : list_registry()) {
            std::string row = "List " + std::string(list->name().human) + ":";
            for (auto id : list->ids())
                row += " " + list->item_name(id).human;
            lines.push_back(std::move(row));
        }
        std::string methods = "Methods:";
        for (auto m : session_.inspect().class_info().methods())
            methods += " " + m->name().programmatic;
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
                session_.edit_composite_interactively(n, *m_pBackend);
            } else if (op == "set-composite") {
                cmd >> n;
                session_.edit_composite_text(n, cmd);
            } else if (op == "set") {
                read_field_name();
                std::string value;
                std::getline(cmd >> std::ws, value);
                session_.edit_text(n, value);
            } else if (op == "set-generic" || op == "add-generic" || op == "erase-generic") {
                read_field_name();
                if (op == "erase-generic") {
                    cmd >> std::ws;
                    if (cmd.peek() != EOF)
                        throw std::invalid_argument("trailing erase input");
                    session_.erase_generic(n);
                } else {
                    std::string value;
                    std::getline(cmd >> std::ws, value);
                    if (op == "add-generic")
                        session_.add_generic_text(std::move(n), value);
                    else
                        session_.edit_generic_text(n, value);
                }
            } else if (op == "set-at" || op == "insert-at" || op == "erase-at") {
                std::string path, index, value;
                read_field_name();
                if (!(cmd >> path))
                    throw std::invalid_argument("missing collection path");
                auto indices = path_token(path);
                if (op == "set-at") {
                    std::getline(cmd >> std::ws, value);
                    session_.edit_path_text(n, indices, value);
                } else {
                    if (!(cmd >> index))
                        throw std::invalid_argument("missing collection index");
                    auto i = index_token(index);
                    if (op == "insert-at") {
                        std::getline(cmd >> std::ws, value);
                        session_.insert_path_text(n, indices, i, value);
                    } else {
                        cmd >> std::ws;
                        if (cmd.peek() != EOF)
                            throw std::invalid_argument("trailing erase input");
                        session_.erase_path(n, indices, i);
                    }
                }
            } else if (op == "edit") {
                read_field_name();
                if (!m_pBackend)
                    throw std::logic_error("no interactive editor backend");
                session_.edit_interactively(n, *m_pBackend);
            } else if (op == "follow") {
                cmd >> n;
                std::vector<std::size_t> path;
                for (std::string token; cmd >> token;) {
                    path.push_back(index_token(token));
                }
                session_.follow_path(n, path);
            } else if (op == "select") {
                cmd >> n;
                session_.select(n);
            } else if (op == "create") {
                std::string id;
                cmd >> n >> id;
                session_.create(n, id);
            } else if (op == "duplicate") {
                cmd >> n;
                session_.duplicate(n);
            } else if (op == "call") {
                cmd >> n;
                return {true, session_.invoke_text(n, cmd)};
            } else if (op == "back")
                session_.back();
            else if (op == "undo")
                session_.undo();
            else if (op == "redo")
                session_.redo();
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
