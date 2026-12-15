/** @file
 * @brief Bounded single-root and forest reconstruction and strict/permissive entry points.
 */
#pragma once
#include <lo6rs/tree/discovery.hpp>
#include <lo6rs/tree/read_session.hpp>
#include <lo6rs/detail/bounded_stream.hpp>

namespace lo6rs::serialization {
/// Reconstruct one owning tree; repeated identities and borrowed links are not representable.
inline std::shared_ptr<CObject> read_tree(std::istream& s, const CFormat& f,
                                          const CContext& input_options = {},
                                          const CClassInfo& expected = CObject::GetStaticClassInfo()) {
    detail::CAssetReadScope asset_scope(input_options);
    const auto& options = asset_scope.options();
    detail::check_tree_read(s, f, options);
    detail::CTreeReadSession session(f);
    auto c = detail::document_read_context(options);
    detail::CLimitedInput bounded(s.rdbuf(), c.limits().m_maxGraphBytes);
    std::istream in(&bounded);
    std::optional<std::string> captured;
    if (detail::tree_discovery_supported(f, options)) {
        detail::CTreeDiscovery discovery(f, options);
        captured = discovery.captureRoot(in, expected);
        discovery.finish(session.unknownBases());
    }
    session.install(c, captured.has_value());
    std::shared_ptr<CObject> root_ptr;
    if (captured) {
        std::istringstream replay(std::move(*captured));
        root_ptr = session.readRoot(replay, expected, c);
        if (replay.rdbuf()->sgetc() != EOF)
            throw CLegacyException("trailing captured tree data");
    } else
        root_ptr = session.readRoot(in, expected, c);
    if (detail::context_execution(options).m_pTextClassBodies)
        detail::require_text_extension_boundary(s, bounded.remaining());
    session.finalize(c);
    asset_scope.commit();
    return root_ptr;
}
/// Read exactly the externally framed byte count, with no seeking or reads
// past the section. An empty section is a valid empty forest. A caller can
// enforce its own exact root count/types before publishing the result.
inline memory::Vector<std::shared_ptr<CObject>>
read_tree_section(std::istream& s, std::size_t byte_count, const CFormat& f,
                  const CContext& input_options = {},
                  const CClassInfo& expected = CObject::GetStaticClassInfo()) {
    detail::CAssetReadScope asset_scope(input_options);
    const auto& options = asset_scope.options();
    detail::check_tree_read(s, f, options);
    if (byte_count > options.limits().m_maxGraphBytes)
        throw CLegacyException("tree section byte limit exceeded");
    detail::CTreeReadSession session(f);
    auto c = detail::document_read_context(options);
    const bool discover_bool = detail::tree_discovery_supported(f, options);
    std::optional<detail::CTreeDiscovery> discovery;
    if (discover_bool)
        discovery.emplace(f, options);
    else
        session.install(c);
    detail::CLimitedInput bounded(s.rdbuf(), byte_count);
    std::istream in(&bounded);
    memory::Vector<std::shared_ptr<CObject>> roots;
    memory::Vector<std::string> captured;
    while (bounded.remaining()) {
        if (f.m_pTreeSectionSeparatorRead)
            f.m_pTreeSectionSeparatorRead(in);
        if (in.bad() || in.fail() || (in.eof() && bounded.remaining()))
            throw CLegacyException("truncated tree section or invalid separator");
        if (!bounded.remaining())
            break;
        auto before = bounded.remaining();
        if (discovery)
            captured.push_back(discovery->captureRoot(in, expected));
        else
            roots.push_back(session.readRoot(in, expected, c));
        if (bounded.remaining() >= before)
            throw CLegacyException("tree section reader made no progress");
    }
    if (discovery) {
        discovery->finish(session.unknownBases());
        discovery.reset();
        session.install(c, true);
        for (auto& bytes : captured) {
            std::istringstream replay(std::move(bytes));
            roots.push_back(session.readRoot(replay, expected, c));
            if (replay.rdbuf()->sgetc() != EOF)
                throw CLegacyException("trailing captured tree data");
        }
    }
    session.finalize(c);
    asset_scope.commit();
    return roots;
}
inline std::shared_ptr<CObject>
read_tree_strict(std::istream& s, const CFormat& f, const CContext& options = {},
                 const CClassInfo& expected = CObject::GetStaticClassInfo()) {
    return read_tree(s, f, detail::strict_read_options(options), expected);
}
template <class... Bases>
std::shared_ptr<CObject>
read_tree_permissive(std::istream& s, const CFormat& f, const CContext& options = {},
                     const CClassInfo& expected = CObject::GetStaticClassInfo()) {
    return read_tree(s, f, detail::permissive_read_options<Bases...>(options), expected);
}
inline memory::Vector<std::shared_ptr<CObject>>
read_tree_section_strict(std::istream& s, std::size_t size, const CFormat& f,
                         const CContext& options = {},
                         const CClassInfo& expected = CObject::GetStaticClassInfo()) {
    return read_tree_section(s, size, f, detail::strict_read_options(options), expected);
}
template <class... Bases>
memory::Vector<std::shared_ptr<CObject>>
read_tree_section_permissive(std::istream& s, std::size_t size, const CFormat& f,
                             const CContext& options = {},
                             const CClassInfo& expected = CObject::GetStaticClassInfo()) {
    return read_tree_section(s, size, f, detail::permissive_read_options<Bases...>(options),
                             expected);
}
} // namespace lo6rs::serialization
