/** @file
 * @brief Bounded single-root and forest reconstruction and strict/permissive entry points.
 */
#pragma once
#include <lo6rs/tree/discovery.hpp>
#include <lo6rs/tree/read_session.hpp>
#include <lo6rs/detail/bounded_stream.hpp>

namespace lo6rs::serialization {
/// Reconstruct one owning tree; repeated identities and borrowed links are not representable.
inline std::shared_ptr<CObject>
read_tree(std::istream& s, const Format& f, const Context& options = {},
          const CClassInfo& expected = CObject::static_class_info()) {
    detail::check_tree_read(s, f, options);
    std::size_t count = 0;
    Context c = options;
    detail::TreeUnknownBases unknown_bases;
    detail::TreePopulation nodes;
    detail::LimitedInput bounded(s.rdbuf(), c.max_graph_bytes);
    std::istream in(&bounded);
    std::optional<std::string> captured;
    if (detail::tree_discovery_supported(f, options)) {
        detail::TreeDiscovery discovery(f, options);
        captured = discovery.capture_root(in, expected);
        discovery.finish(unknown_bases);
    }
    detail::install_tree_reader(c, f, count, unknown_bases, nodes, captured.has_value());
    std::shared_ptr<CObject> root;
    if (captured) {
        std::istringstream replay(std::move(*captured));
        root = detail::read_tree_root(replay, expected, c);
        if (replay.rdbuf()->sgetc() != EOF)
            throw Error("trailing captured tree data");
    } else
        root = detail::read_tree_root(in, expected, c);
    detail::finalize_tree_population(nodes, f, c);
    return root;
}
/// Read exactly the externally framed byte count, with no seeking or reads
// past the section. An empty section is a valid empty forest. A caller can
// enforce its own exact root count/types before publishing the result.
inline memory::Vector<std::shared_ptr<CObject>>
read_tree_section(std::istream& s, std::size_t byte_count, const Format& f,
                  const Context& options = {},
                  const CClassInfo& expected = CObject::static_class_info()) {
    detail::check_tree_read(s, f, options);
    if (byte_count > options.max_graph_bytes)
        throw Error("tree section byte limit exceeded");
    std::size_t count = 0;
    Context c = options;
    detail::TreeUnknownBases unknown_bases;
    detail::TreePopulation nodes;
    const bool discover = detail::tree_discovery_supported(f, options);
    std::optional<detail::TreeDiscovery> discovery;
    if (discover)
        discovery.emplace(f, options);
    else
        detail::install_tree_reader(c, f, count, unknown_bases, nodes);
    detail::LimitedInput bounded(s.rdbuf(), byte_count);
    std::istream in(&bounded);
    memory::Vector<std::shared_ptr<CObject>> roots;
    memory::Vector<std::string> captured;
    while (bounded.remaining()) {
        if (f.tree_section_separator_read)
            f.tree_section_separator_read(in);
        if (in.bad() || in.fail() || (in.eof() && bounded.remaining()))
            throw Error("truncated tree section or invalid separator");
        if (!bounded.remaining())
            break;
        auto before = bounded.remaining();
        if (discovery)
            captured.push_back(discovery->capture_root(in, expected));
        else
            roots.push_back(detail::read_tree_root(in, expected, c));
        if (bounded.remaining() >= before)
            throw Error("tree section reader made no progress");
    }
    if (discovery) {
        discovery->finish(unknown_bases);
        discovery.reset();
        detail::install_tree_reader(c, f, count, unknown_bases, nodes, true);
        for (auto& bytes : captured) {
            std::istringstream replay(std::move(bytes));
            roots.push_back(detail::read_tree_root(replay, expected, c));
            if (replay.rdbuf()->sgetc() != EOF)
                throw Error("trailing captured tree data");
        }
    }
    detail::finalize_tree_population(nodes, f, c);
    return roots;
}
inline std::shared_ptr<CObject>
read_tree_strict(std::istream& s, const Format& f, const Context& options = {},
                 const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree(s, f, detail::strict_read_options(options), expected);
}
template <class... Bases>
std::shared_ptr<CObject>
read_tree_permissive(std::istream& s, const Format& f, const Context& options = {},
                     const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree(s, f, detail::permissive_read_options<Bases...>(options), expected);
}
inline memory::Vector<std::shared_ptr<CObject>>
read_tree_section_strict(std::istream& s, std::size_t size, const Format& f,
                         const Context& options = {},
                         const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree_section(s, size, f, detail::strict_read_options(options), expected);
}
template <class... Bases>
memory::Vector<std::shared_ptr<CObject>>
read_tree_section_permissive(std::istream& s, std::size_t size, const Format& f,
                             const Context& options = {},
                             const CClassInfo& expected = CObject::static_class_info()) {
    return read_tree_section(s, size, f, detail::permissive_read_options<Bases...>(options),
                             expected);
}
} // namespace lo6rs::serialization
