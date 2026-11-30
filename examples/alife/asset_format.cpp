/** @file
 * @brief Illustrative parameterized Binary tree header and redundant occupancy preview.
 */
#include "model/level.hpp"
#include <lo6rs/formats/registry.hpp>

namespace lo6rs::serialization {
// Dimensions are physically in the asset header, not repeated in its body.
// The profile remains explicitly selected only for this illustrative fixture.
static bool asset_header_profile(const Context& c) {
    auto it = c.profiles.find(&alife::LevelSettings::static_class_info());
    return it != c.profiles.end() && it->second == "asset-header";
}
static void check_asset_dimensions(int w, int h) {
    if (w < 8 || w > 64 || h < 8 || h > 64)
        throw Error("invalid ALife asset dimensions");
}
static std::pair<int, int> read_asset_dimensions(std::istream& in, const Context& c) {
    const auto w = Codec<std::uint8_t, Binary>::read(in, c);
    const auto h = Codec<std::uint8_t, Binary>::read(in, c);
    check_asset_dimensions(w, h);
    return {w, h};
}
void AssetHeaderBinary::tree_parameters_write(std::ostream& out, const CObject& object,
                                              const Context& c) {
    if (auto level = dynamic_cast<const alife::Level*>(&object)) {
        if (!asset_header_profile(c))
            throw Error("ALife asset header profile required");
        check_asset_dimensions(level->width, level->height);
        Codec<std::uint8_t, Binary>::write(out, static_cast<std::uint8_t>(level->width), c);
        Codec<std::uint8_t, Binary>::write(out, static_cast<std::uint8_t>(level->height), c);
    }
}
std::unique_ptr<CObject>
AssetHeaderBinary::tree_construct_read(std::istream& in, const CClassInfo& cls, const Context& c) {
    if (&cls != &alife::Level::static_class_info())
        return cls.create();
    if (!asset_header_profile(c))
        throw Error("ALife asset header profile required");
    auto [w, h] = read_asset_dimensions(in, c);
    return std::make_unique<alife::Level>(w, h);
}
void AssetHeaderBinary::tree_embedded_parameters_read(std::istream& in, CObject& object,
                                                      const Context& c) {
    if (auto level = dynamic_cast<alife::Level*>(&object)) {
        if (!asset_header_profile(c))
            throw Error("ALife asset header profile required");
        auto [w, h] = read_asset_dimensions(in, c);
        level->width = w;
        level->height = h;
    }
}
// Illustrative external asset has a raw occupancy preview before the ordinary
// reflected level. This is redundant metadata, not a second terrain serializer.
static std::size_t asset_preview_size(const alife::Level& level, const Context& c) {
    check_asset_dimensions(level.width, level.height);
    auto size = static_cast<std::size_t>(level.width) * level.height;
    if (size > c.max_collection || size > c.max_graph_bytes)
        throw Error("ALife asset preview limit exceeded");
    return size;
}
static std::string asset_preview(const alife::Level& level, const Context& c) {
    std::string pixels(asset_preview_size(level, c), '\0');
    for (const auto& terrain : level.terrain) {
        if (!terrain || terrain->x < 0 || terrain->x >= level.width || terrain->y < 0 ||
            terrain->y >= level.height)
            throw Error("invalid terrain for ALife asset preview");
        pixels[static_cast<std::size_t>(terrain->y) * level.width + terrain->x] = '\1';
    }
    return pixels;
}
void AssetHeaderBinary::tree_body_write(std::ostream& out, const CObject& object, const Context& c,
                                        const std::function<void()>& reflected) {
    if (auto level = dynamic_cast<const alife::Level*>(&object)) {
        auto pixels = asset_preview(*level, c);
        out.write(pixels.data(), pixels.size());
        if (!out)
            throw Error("ALife asset preview write failed");
    }
    reflected();
}
void AssetHeaderBinary::tree_body_read(std::istream& in, CObject& object, const Context& c,
                                       const std::function<void()>& reflected) {
    if (auto level = dynamic_cast<alife::Level*>(&object)) {
        std::string pixels(asset_preview_size(*level, c), '\0');
        if (!in.read(pixels.data(), pixels.size()))
            throw Error("truncated ALife asset preview");
        reflected();
        if (pixels != asset_preview(*level, c))
            throw Error("inconsistent ALife asset preview");
    } else
        reflected();
}
} // namespace lo6rs::serialization
