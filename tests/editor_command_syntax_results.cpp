#include <lo6rs/editor/detail/command_syntax.hpp>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <source_location>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::editor::internal;

namespace {
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", static_cast<unsigned>(loc.line()));
        std::abort();
    }
}
} // namespace

int main() {
    CCallStackDebugContext ctx;
    const auto max_index = std::numeric_limits<std::size_t>::max();
    const auto index = command_index_impl(std::to_string(max_index), ctx);
    check(index.hasValue() && index.value() == max_index);
    const auto zero = command_index_impl("0", ctx);
    check(zero.hasValue() && zero.value() == 0);
    for (const auto* bad_ptr : {"", "-1", "+1", "1a", " 2", "1/2"}) {
        const auto result = command_index_impl(bad_ptr, ctx);
        check(result.encounteredError() &&
              result.getError()->code() == ErrorCode::INVALID_TEXT_NUMBER);
    }
    check(command_index_impl(std::string_view{}, ctx).encounteredError());
    check(command_index_impl(std::to_string(max_index) + "0", ctx).encounteredError());
    const auto root = command_path_impl(".", ctx);
    check(root.hasValue() && root.value().empty());
    const auto path = command_path_impl("0/12/5", ctx);
    check(path.hasValue() && path.value() == std::vector<std::size_t>({0, 12, 5}));
    for (const auto* bad_ptr : {"", "/0", "0/", "0//2", "./0", "0/-1", "0/1a"})
        check(command_path_impl(bad_ptr, ctx).encounteredError());

    std::istringstream plain("  health 42");
    const auto name = command_field_name_impl(plain, ctx);
    int next{};
    check(name.hasValue() && name.value() == "health" && bool(plain >> next) && next == 42);
    std::istringstream quoted("  \"health points\" 9");
    const auto quoted_name = command_field_name_impl(quoted, ctx);
    check(quoted_name.hasValue() && quoted_name.value() == "health points" &&
          bool(quoted >> next) && next == 9);
    std::istringstream escaped("\"quote\\\"here\" tail");
    const auto escaped_name = command_field_name_impl(escaped, ctx);
    check(escaped_name.hasValue() && escaped_name.value() == "quote\"here");
    std::istringstream missing(" ");
    const auto missing_name = command_field_name_impl(missing, ctx);
    check(missing_name.encounteredError() &&
          missing_name.getError()->code() == ErrorCode::MISSING_TEXT_NAME);
    std::istringstream invalid("\"bad\\q\"");
    const auto invalid_name = command_field_name_impl(invalid, ctx);
    check(invalid_name.encounteredError() &&
          invalid_name.getError()->code() == ErrorCode::INVALID_TEXT_ESCAPE);
    std::istringstream truncated("\"unfinished");
    check(command_field_name_impl(truncated, ctx).encounteredError());
    std::istringstream masked("name");
    masked.exceptions(std::ios::failbit);
    const auto mask = command_field_name_impl(masked, ctx);
    check(mask.encounteredError() &&
          mask.getError()->code() == ErrorCode::INVALID_STREAM_CONFIGURATION);
    std::istringstream oversized("\"" + std::string(4097, 'x') + "\"");
    const auto limited = command_field_name_impl(oversized, ctx);
    check(limited.encounteredError() &&
          limited.getError()->code() == ErrorCode::STRING_LIMIT_EXCEEDED);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        (void)command_index_impl("invalid", throwing);
    } catch (const CSpecificException<CError>& error) {
        caught = error.error().code() == ErrorCode::INVALID_TEXT_NUMBER;
    }
    check(caught);
#endif
}
