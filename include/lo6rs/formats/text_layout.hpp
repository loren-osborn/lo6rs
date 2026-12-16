/** @file
 * @brief Shared Text indentation state, independent of reflected object framing.
 */
#pragma once
#include <lo6rs/formats/context.hpp>
#include <lo6rs/formats/primitive_write.hpp>

namespace lo6rs::serialization::detail {
inline int text_depth_slot() {
    static const int slot = std::ios_base::xalloc();
    return slot;
}
inline int text_empty_slot() {
    static const int slot = std::ios_base::xalloc();
    return slot;
}
inline const CTextSyntax& text_syntax(const CContext& c) {
    static const CTextSyntax native;
    return context_execution(c).m_pStreamTextSyntax ? *context_execution(c).m_pStreamTextSyntax
                                                    : native;
}
inline CResult<std::monostate> text_line_impl(std::ostream& s, std::string_view indentation,
                                              long depth, CCallStackDebugContext& context) {
    auto newline = write_byte_impl(s, '\n', context);
    if (newline.encounteredError())
        return newline;
    for (long i = 0; i < depth; ++i) {
        auto status = write_bytes_impl(s, indentation, context);
        if (status.encounteredError())
            return status;
    }
    return std::monostate{};
}
} // namespace lo6rs::serialization::detail
