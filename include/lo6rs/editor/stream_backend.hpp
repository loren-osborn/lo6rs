/** @file
 * @brief Interactive input/output-stream implementation of the editor backend.
 */
#pragma once
#include <lo6rs/editor/command_model.hpp>

namespace lo6rs::editor {
class CStreamBackend : public Backend {
    std::istream& in_;
    std::ostream& out_;

public:
    CStreamBackend(std::istream& in, std::ostream& out) : in_(in), out_(out) {}
    std::optional<std::string> prompt(const CProperty& p, std::string_view current) override {
        return prompt_text(p.name().human, current);
    }
    std::optional<std::string> prompt_inferred(const CReflectedPropertyView& p,
                                               std::string_view current) override {
        return prompt_text(p.name().human, current);
    }
    void present(Session& s) override {
        CCommandModel model(s, this);
        for (std::string line;;) {
            for (auto& row : model.rows())
                out_ << row << '\n';
            out_ << CCommandModel::help << '\n';
            if (!std::getline(in_, line))
                return;
            auto result = model.execute(line);
            if (!result.keep_open)
                return;
            if (!result.message.empty())
                out_ << result.message << '\n';
        }
    }

private:
    std::optional<std::string> prompt_text(std::string_view name, std::string_view current) {
        out_ << name << " [" << current << "]: ";
        std::string v;
        if (!std::getline(in_, v))
            return std::nullopt;
        return v;
    }
};
} // namespace lo6rs::editor
