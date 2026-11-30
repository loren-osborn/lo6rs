/** @file
 * @brief Common graph context, envelope and identity preconditions.
 */
#pragma once
#include <lo6rs/detail/reconstruction_context.hpp>
#include <lo6rs/formats/registry.hpp>

namespace lo6rs::serialization::detail {
inline void check_graph_options(const Format& f, const Context& options) {
    check_format(f);
    graph_context(options);
    if (options.object_identity == ObjectIdentityEncoding::format_defined &&
        !f.graph_allocate_identity)
        throw Error("format does not allocate custom graph identities");
    if (options.stream_graph_envelope &&
        (f.inline_graph || f.graph_envelope_write || f.graph_envelope_read))
        throw Error("conflicting graph envelope components");
    if (options.stream_graph_envelope &&
        options.stream_graph_envelope->body_mode() != StreamGraphBodyMode::staged &&
        options.stream_graph_envelope->body_mode() != StreamGraphBodyMode::streamed)
        throw Error("invalid graph envelope body mode");
}
} // namespace lo6rs::serialization::detail
