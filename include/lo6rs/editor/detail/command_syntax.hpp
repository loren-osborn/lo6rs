/** @file
 * @brief Result-native terminal editor command operand grammar.
 */
#pragma once
#include <lo6rs/formats/string_read.hpp>
#include <charconv>
#include <vector>

namespace lo6rs::editor::internal {
// A command path is dot (the root) or slash-separated unsigned indices.
// No partial index, overflow, empty segment or trailing separator is valid.
inline CResult<std::size_t> command_index_impl(std::string_view token,
                                               CCallStackDebugContext& ctx) {
    if (token.empty())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_TEXT_NUMBER, "invalid path index"));
    std::size_t index{};
    auto r = std::from_chars(token.data(), token.data() + token.size(), index);
    if (r.ec != std::errc{} || r.ptr != token.data() + token.size())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_TEXT_NUMBER, "invalid path index"));
    return index;
}
inline CResult<std::vector<std::size_t>> command_path_impl(std::string_view token,
                                                           CCallStackDebugContext& ctx) {
    std::vector<std::size_t> path;
    if (token == ".")
        return path;
    while (true) {
        auto slash = token.find('/');
        const auto index = command_index_impl(token.substr(0, slash), ctx);
        if (index.encounteredError())
            return CResult<std::vector<std::size_t>>::propagateFailure(index);
        path.push_back(index.value());
        if (slash == std::string_view::npos)
            return path;
        token.remove_prefix(slash + 1);
    }
}
inline CResult<std::string> command_field_name_impl(std::istream& cmd,
                                                    CCallStackDebugContext& ctx) {
    if (cmd.exceptions() != std::ios_base::goodbit)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                               "command input requires a nonthrowing stream configuration"));
    cmd >> std::ws;
    if (cmd.peek() == '"')
        return serialization::detail::read_quoted_string_impl(cmd, 4096, std::string{}, ctx);
    std::string name;
    if (!(cmd >> name))
        LO6RS_FAIL(ctx, CError(ErrorCode::MISSING_TEXT_NAME, "missing property name"));
    return name;
}
} // namespace lo6rs::editor::internal
