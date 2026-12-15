/** @file
 * @brief Toolkit-independent command parsing and textual presentation.
 */
#pragma once
#include <lo6rs/editor/session.hpp>
#include <lo6rs/editor/detail/command_syntax.hpp>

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

public:
    explicit CCommandModel(CSession& s, CBackend* backend_ptr = nullptr)
        : m_session(s), m_pBackend(backend_ptr) {}
    std::vector<std::string> rows() const {
        std::vector<std::string> lines{std::string(m_session.className().m_human)};
        for (auto& f : m_session.fields()) {
            std::string line = std::string(f.m_name.m_programmatic) + " (" +
                               std::string(f.m_name.m_human) + ") = ";
            CCallStackDebugContext ctx;
            const auto value = m_session.textImpl(f.m_name.m_programmatic, ctx);
            line += value.hasValue() ? value.value() : "<unavailable>";
            if (f.m_presentation == PropertyPresentation::NON_EDITABLE)
                line += " [non-editable]";
            if (f.m_bInferred)
                line += " [inferred]";
            lines.push_back(std::move(line));
        }
        for (auto& c : m_session.composites()) {
            std::string line =
                std::string(c.m_name.m_programmatic) + " (" + std::string(c.m_name.m_human) + ") =";
            CCallStackDebugContext ctx;
            const auto values = m_session.compositeTextImpl(c.m_name.m_programmatic, ctx);
            if (values.hasValue())
                for (auto& value : values.value())
                    line += " " + value;
            else
                line += " <unavailable>";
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
        for (auto m_ptr : m_session.inspect().GetClassInfo().methods())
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
private:
    static CCommandResult commandError(std::string_view message) {
        return {true, "Error: " + std::string(message)};
    }
    CCommandResult executeImpl(std::string_view line, CCallStackDebugContext& ctx) {
        std::istringstream cmd{std::string(line)};
        std::string op, n;
        cmd >> op;
        auto read_field_name = [&]() -> CResult<std::monostate> {
            const auto name = internal::command_field_name_impl(cmd, ctx);
            if (name.encounteredError())
                return CResult<std::monostate>::propagateFailure(name);
            n = name.value();
            return std::monostate{};
        };
        if (op == "quit")
            return {false, {}};
        if (op == "edit-composite") {
            cmd >> n;
            if (!m_pBackend)
                return commandError("no interactive editor backend");
            m_session.editCompositeInteractively(n, *m_pBackend);
        } else if (op == "set-composite") {
            cmd >> n;
            m_session.editCompositeText(n, cmd);
        } else if (op == "set") {
            const auto name = read_field_name();
            if (name.encounteredError())
                return commandError(name.getError()->what());
            std::string value;
            std::getline(cmd >> std::ws, value);
            m_session.editText(n, value);
        } else if (op == "set-generic" || op == "add-generic" || op == "erase-generic") {
            const auto name = read_field_name();
            if (name.encounteredError())
                return commandError(name.getError()->what());
            if (op == "erase-generic") {
                cmd >> std::ws;
                if (cmd.peek() != EOF)
                    return commandError("trailing erase input");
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
            const auto name = read_field_name();
            if (name.encounteredError())
                return commandError(name.getError()->what());
            if (!(cmd >> path))
                return commandError("missing collection path");
            const auto indices = internal::command_path_impl(path, ctx);
            if (indices.encounteredError())
                return commandError(indices.getError()->what());
            if (op == "set-at") {
                std::getline(cmd >> std::ws, value);
                m_session.editPathText(n, indices.value(), value);
            } else {
                if (!(cmd >> index))
                    return commandError("missing collection index");
                const auto i = internal::command_index_impl(index, ctx);
                if (i.encounteredError())
                    return commandError(i.getError()->what());
                if (op == "insert-at") {
                    std::getline(cmd >> std::ws, value);
                    m_session.insertPathText(n, indices.value(), i.value(), value);
                } else {
                    cmd >> std::ws;
                    if (cmd.peek() != EOF)
                        return commandError("trailing erase input");
                    m_session.erasePath(n, indices.value(), i.value());
                }
            }
        } else if (op == "edit") {
            const auto name = read_field_name();
            if (name.encounteredError())
                return commandError(name.getError()->what());
            if (!m_pBackend)
                return commandError("no interactive editor backend");
            m_session.editInteractively(n, *m_pBackend);
        } else if (op == "follow") {
            cmd >> n;
            std::vector<std::size_t> path;
            for (std::string token; cmd >> token;) {
                const auto index = internal::command_index_impl(token, ctx);
                if (index.encounteredError())
                    return commandError(index.getError()->what());
                path.push_back(index.value());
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
    }

public:
    CCommandResult execute(std::string_view line) {
        CCallStackDebugContext ctx;
#if LO6RS_HAS_EXCEPTIONS
        // Remaining session action APIs are legacy. Parse errors and native
        // result rendering no longer travel through this boundary.
        const auto attempt = internal::legacy_edit_attempt<CCommandResult, false>(ctx, [&] {
            return executeImpl(line, ctx);
        });
        return attempt.m_result.hasValue() ? attempt.m_result.value()
                                           : commandError(attempt.m_result.getError()->what());
#else
        return executeImpl(line, ctx);
#endif
    }
};
} // namespace lo6rs::editor
