/** @file
 * @brief Shared checked Binary section input helpers.
 */
#pragma once
#include <lo6rs/formats/byte_io.hpp>
#include <lo6rs/formats/context.hpp>
#include <lo6rs/stream/indices.hpp>

namespace lo6rs::serialization::binary_detail {
[[nodiscard]] inline CResult<std::size_t>
read_dictionary_count_impl(std::istream& in, const CStreamIndexCodec& index, const CContext& c,
                           CCallStackDebugContext& context) {
    const auto n = index.readImpl(in, context);
    if (n.encounteredError())
        return n;
    if (n.value() > c.limits().m_maxCollection)
        LO6RS_FAIL(context, CError("binary dictionary collection limit exceeded"));
    return n;
}
[[nodiscard]] inline CResult<std::string> bytes_read_impl(std::istream& in, std::size_t n,
                                                          std::size_t limit,
                                                          CCallStackDebugContext& context) {
    return detail::read_sized_string_impl(in, n, limit, std::string{}, context);
}
[[nodiscard]] inline CResult<std::monostate> require_end_impl(std::istream& in,
                                                              CCallStackDebugContext& context) {
    bool ended = false;
    if (in && in.rdbuf()) {
#if LO6RS_HAS_EXCEPTIONS
        try {
            ended = in.rdbuf()->sgetc() == std::char_traits<char>::eof();
        } catch (const std::ios_base::failure&) {
            // Report anticipated stream failures outside the catch.
        }
#else
        ended = in.rdbuf()->sgetc() == std::char_traits<char>::eof();
#endif
    }
    if (!ended)
        LO6RS_FAIL(context, CError("trailing or invalid binary section data"));
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
// Temporary adapters for callers that still depend on legacy CError throws.
/// @exceptionsonly
inline std::size_t read_dictionary_count(std::istream& in, const CStreamIndexCodec& index,
                                         const CContext& c) {
    CCallStackDebugContext context;
    return detail::legacy_result_value(read_dictionary_count_impl(in, index, c, context));
}
/// @exceptionsonly
inline std::string bytes_read(std::istream& in, std::size_t n, std::size_t limit) {
    CCallStackDebugContext context;
    return detail::legacy_result_value(bytes_read_impl(in, n, limit, context));
}
/// @exceptionsonly
inline void require_end(std::istream& in) {
    CCallStackDebugContext context;
    (void)detail::legacy_result_value(require_end_impl(in, context));
}
#endif
} // namespace lo6rs::serialization::binary_detail
