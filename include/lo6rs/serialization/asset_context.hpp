/** @file
 * @brief Public asset-document transaction for format/version discovery.
 */
#pragma once
#include <lo6rs/serialization/property_overrides.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <type_traits>

namespace lo6rs::serialization {
/// Read a consumer-defined document header and payload in one context transaction.
/// The reader may relax compatibility or select a profile after reading its
/// version. Nested graph/tree operations share the working definitions. The
/// callback must not publish its objects before returning successfully; only
/// context state is rolled back by this wrapper, not arbitrary callback effects.
template <class Reader>
auto read_asset_document(std::istream& source, const CContext& options, Reader&& reader) {
    detail::CAssetReadScope scope(options);
    detail::CLimitedInput bounded(source.rdbuf(), options.limits().m_maxGraphBytes);
    std::istream in(&bounded);
    using Result = std::invoke_result_t<Reader, std::istream&, const CContext&>;
    static_assert(!std::is_reference_v<Result>, "asset document must return an owning result");
    if constexpr (std::is_void_v<Result>) {
        std::invoke(std::forward<Reader>(reader), in, scope.options());
        if (in.bad() || in.fail())
            throw CLegacyException("asset document input failed");
        scope.commit();
    } else {
        auto result = std::invoke(std::forward<Reader>(reader), in, scope.options());
        if (in.bad() || in.fail())
            throw CLegacyException("asset document input failed");
        scope.commit();
        return result;
    }
}
} // namespace lo6rs::serialization
