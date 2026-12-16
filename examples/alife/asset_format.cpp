/** @file
 * @brief Illustrative parameterized Binary tree header and redundant occupancy preview.
 */
#include "model/level.hpp"
#include <lo6rs/formats/registry.hpp>

namespace lo6rs::serialization {
// Dimensions are physically in the asset header, not repeated in its body.
// The profile remains explicitly selected only for this illustrative fixture.
static bool asset_header_profile(const CContext& c) {
    auto it = c.knowledge().m_profiles.find(
        CClassReference(&alife::CLevelSettings::GetStaticClassInfo()));
    return it != c.knowledge().m_profiles.end() && it->second == "asset-header";
}
static void check_asset_dimensions(int w, int h) {
    if (w < 8 || w > 64 || h < 8 || h > 64)
        throw CLegacyException("invalid ALife asset dimensions");
}
static std::pair<int, int> read_asset_dimensions(std::istream& in, const CContext& c) {
    const auto w = CCodec<std::uint8_t, CBinary>::read(in, c);
    const auto h = CCodec<std::uint8_t, CBinary>::read(in, c);
    check_asset_dimensions(w, h);
    return {w, h};
}
void CAssetHeaderBinary::treeParametersWrite(std::ostream& out, const CObject& object,
                                             const CContext& c) {
    if (auto level_ptr = dynamic_cast<const alife::CLevel*>(&object)) {
        if (!asset_header_profile(c))
            throw CLegacyException("ALife asset header profile required");
        check_asset_dimensions(level_ptr->m_width, level_ptr->m_height);
        CCodec<std::uint8_t, CBinary>::write(out, static_cast<std::uint8_t>(level_ptr->m_width), c);
        CCodec<std::uint8_t, CBinary>::write(out, static_cast<std::uint8_t>(level_ptr->m_height),
                                             c);
    }
}
std::unique_ptr<CObject>
CAssetHeaderBinary::treeConstructRead(std::istream& in, const CClassInfo& cls, const CContext& c) {
    if (&cls != &alife::CLevel::GetStaticClassInfo())
        return cls.create();
    if (!asset_header_profile(c))
        throw CLegacyException("ALife asset header profile required");
    auto [w, h] = read_asset_dimensions(in, c);
    return std::make_unique<alife::CLevel>(w, h);
}
void CAssetHeaderBinary::treeEmbeddedParametersRead(std::istream& in, CObject& object,
                                                    const CContext& c) {
    if (auto level_ptr = dynamic_cast<alife::CLevel*>(&object)) {
        if (!asset_header_profile(c))
            throw CLegacyException("ALife asset header profile required");
        auto [w, h] = read_asset_dimensions(in, c);
        level_ptr->m_width = w;
        level_ptr->m_height = h;
    }
}
// Illustrative external asset has a raw occupancy preview before the ordinary
// reflected level. This is redundant metadata, not a second terrain serializer.
static std::size_t asset_preview_size(const alife::CLevel& level, const CContext& c) {
    check_asset_dimensions(level.m_width, level.m_height);
    auto size = static_cast<std::size_t>(level.m_width) * level.m_height;
    if (size > c.limits().m_maxCollection || size > c.limits().m_maxGraphBytes)
        throw CLegacyException("ALife asset preview limit exceeded");
    return size;
}
static std::string asset_preview(const alife::CLevel& level, const CContext& c) {
    std::string pixels(asset_preview_size(level, c), '\0');
    for (const auto& terrain : level.m_terrain) {
        if (!terrain || terrain->m_x < 0 || terrain->m_x >= level.m_width || terrain->m_y < 0 ||
            terrain->m_y >= level.m_height)
            throw CLegacyException("invalid terrain for ALife asset preview");
        pixels[static_cast<std::size_t>(terrain->m_y) * level.m_width + terrain->m_x] = '\1';
    }
    return pixels;
}
void CAssetHeaderBinary::treeBodyWrite(std::ostream& out, const CObject& object, const CContext& c,
                                       const std::function<void()>& reflected) {
    if (auto level_ptr = dynamic_cast<const alife::CLevel*>(&object)) {
        auto pixels = asset_preview(*level_ptr, c);
        out.write(pixels.data(), pixels.size());
        if (!out)
            throw CLegacyException("ALife asset preview write failed");
    }
    reflected();
}
void CAssetHeaderBinary::treeBodyRead(std::istream& in, CObject& object, const CContext& c,
                                      const std::function<void()>& reflected) {
    if (auto level_ptr = dynamic_cast<alife::CLevel*>(&object)) {
        std::string pixels(asset_preview_size(*level_ptr, c), '\0');
        if (!in.read(pixels.data(), pixels.size()))
            throw CLegacyException("truncated ALife asset preview");
        reflected();
        if (pixels != asset_preview(*level_ptr, c))
            throw CLegacyException("inconsistent ALife asset preview");
    } else
        reflected();
}
} // namespace lo6rs::serialization
