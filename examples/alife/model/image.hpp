/** @file
 * @brief ALife-owned packed image value and historical image-v1 codec.
 * This example is not part of the installed LO6RS core.
 */
#pragma once
#include <lo6rs/byte_buffer.hpp>
#include <span>

namespace alife {
using lo6rs::CByteBuffer;
enum class PixelFormat { INDEXED8, RGB565_LE, RGB8, RGBA8 };
inline std::string_view pixel_format_name(PixelFormat f) {
    switch (f) {
    case PixelFormat::INDEXED8:
        return "indexed8";
    case PixelFormat::RGB565_LE:
        return "rgb565-le";
    case PixelFormat::RGB8:
        return "rgb8";
    case PixelFormat::RGBA8:
        return "rgba8";
    }
    throw std::invalid_argument("unknown pixel format");
}
inline PixelFormat pixel_format_from_name(std::string_view name) {
    for (auto f :
         {PixelFormat::INDEXED8, PixelFormat::RGB565_LE, PixelFormat::RGB8, PixelFormat::RGBA8})
        if (pixel_format_name(f) == name)
            return f;
    throw std::invalid_argument("unknown pixel format name");
}
inline std::size_t bytes_per_pixel(PixelFormat f) {
    switch (f) {
    case PixelFormat::INDEXED8:
        return 1;
    case PixelFormat::RGB565_LE:
        return 2;
    case PixelFormat::RGB8:
        return 3;
    case PixelFormat::RGBA8:
        return 4;
    }
    throw std::invalid_argument("unknown pixel format");
}
// Top-to-bottom, left-to-right packed rows. RGB565 uses little endian words,
// RGB/RGBA use byte order as named, RGBA and palette alpha are straight.
// Color space is deliberately unspecified. A palette is inline RGBA8, not a
// native renderer object or a catalog reference. Named palettes can instead
// be separate reflected properties in a consumer schema.
struct CImage {
    std::uint32_t m_width = 0, m_height = 0;
    PixelFormat m_format = PixelFormat::RGBA8;
    CByteBuffer m_pixels, m_palette;
    bool operator==(const CImage&) const = default;
    std::size_t rowBytes() const {
        auto bpp = bytes_per_pixel(m_format);
        if (m_width > SIZE_MAX / bpp)
            throw std::length_error("image row size overflow");
        return std::size_t(m_width) * bpp;
    }
    std::size_t packedSize() const {
        if ((m_width == 0) != (m_height == 0))
            throw std::invalid_argument("inconsistent empty image dimensions");
        auto row = rowBytes();
        if (row && m_height > SIZE_MAX / row)
            throw std::length_error("image size overflow");
        return row * m_height;
    }
    void validate() const {
        if (m_pixels.m_bytes.size() != packedSize())
            throw std::invalid_argument("image pixel size mismatch");
        if (m_format == PixelFormat::INDEXED8) {
            auto size = m_palette.m_bytes.size();
            if (size % 4 || size > 1024 || (!m_pixels.m_bytes.empty() && !size))
                throw std::invalid_argument("invalid indexed image palette");
            for (auto index : m_pixels.m_bytes)
                if (index >= size / 4)
                    throw std::invalid_argument("image palette index out of range");
        } else if (!m_palette.m_bytes.empty())
            throw std::invalid_argument("palette on nonindexed image");
    }
    static CImage fromRows(std::uint32_t w, std::uint32_t h, PixelFormat f,
                           std::span<const std::uint8_t> source, std::size_t stride,
                           CByteBuffer palette = {}) {
        CImage result{w, h, f, {}, std::move(palette)};
        auto size = result.packedSize();
        auto row = result.rowBytes();
        // Check the required source span without overflowing stride * height.
        if (size && (stride < row || source.size() < row ||
                     (h > 1 && (h - 1) > (source.size() - row) / stride)))
            throw std::invalid_argument("image source rows out of bounds");
        result.m_pixels.m_bytes.reserve(size);
        for (std::size_t y = 0; y < h; ++y) {
            auto bytes = source.subspan(y * stride, row);
            result.m_pixels.m_bytes.insert(result.m_pixels.m_bytes.end(), bytes.begin(),
                                           bytes.end());
        }
        result.validate();
        return result;
    }
};
} // namespace alife

namespace lo6rs::serialization {
template <class F> struct CCodec<alife::CImage, F> {
    using CImage = alife::CImage;
    static void write(std::ostream& s, const CImage& image, const CContext& c) {
        image.validate();
        auto size = image.packedSize();
        if (size > c.limits().m_maxBlobBytes ||
            image.m_palette.m_bytes.size() > c.limits().m_maxBlobBytes - size)
            throw CLegacyException("image byte limit exceeded");
        if (c.limits().m_maxCollection < 5)
            throw CLegacyException("image field limit exceeded");
        auto child = c.sequenceElement();
        detail::sequence_begin<F>(s, 5, c);
        std::size_t index = 0;
        auto item = [&](const auto& v) {
            detail::sequence_item_begin<F>(s, c, index++);
            CCodec<std::remove_cvref_t<decltype(v)>, F>::write(s, v, child);
            detail::sequence_item_end<F>(s, c);
        };
        item(image.m_width);
        item(image.m_height);
        item(std::string(pixel_format_name(image.m_format)));
        item(image.m_pixels);
        item(image.m_palette);
        detail::sequence_end<F>(s, c);
    }
    static CImage read(std::istream& s, const CContext& c) {
        if (c.limits().m_maxCollection < 5)
            throw CLegacyException("image field limit exceeded");
        auto child = c.sequenceElement();
        auto sequence = detail::sequence_reader<F>(s, 5, c);
        auto item = [&]<class T>(const CContext& limits) {
            if (!sequence.next())
                throw CLegacyException("missing image field");
            sequence.beginItem();
            auto v = CCodec<T, F>::read(s, limits);
            sequence.item();
            return v;
        };
        CImage image;
        image.m_width = item.template operator()<std::uint32_t>(child);
        image.m_height = item.template operator()<std::uint32_t>(child);
        image.m_format =
            alife::pixel_format_from_name(item.template operator()<std::string>(child));
        auto size = image.packedSize();
        if (size > c.limits().m_maxBlobBytes)
            throw CLegacyException("image byte limit exceeded");
        auto pixels = child;
        pixels.limits().m_maxBlobBytes = size;
        image.m_pixels = item.template operator()<CByteBuffer>(pixels);
        if (image.m_pixels.m_bytes.size() != size)
            throw CLegacyException("image pixel size mismatch");
        auto palette = child;
        palette.limits().m_maxBlobBytes =
            image.m_format == alife::PixelFormat::INDEXED8
                ? std::min<std::size_t>(1024, c.limits().m_maxBlobBytes - size)
                : 0;
        image.m_palette = item.template operator()<CByteBuffer>(palette);
        sequence.finish();
        image.validate();
        return image;
    }
};
} // namespace lo6rs::serialization

namespace alife {
class CImageType final : public lo6rs::CCapabilityType<CImageType, lo6rs::CNativeTypeBase<CImage>> {
public:
    bool equals(const lo6rs::CType& rhs) const noexcept override {
        return lo6rs::object_cast<const CImageType>(&rhs) != nullptr;
    }
    std::optional<lo6rs::serialization::CBinaryTypeLayout> capBinaryTypeLayout() const {
        return lo6rs::serialization::CBinaryTypeLayout{"image-v1", {}, {}};
    }
    lo6rs::TypeKind kind() const noexcept override {
        return lo6rs::TypeKind::IMAGE;
    }
    void validate(const void* ptr) const override {
        static_cast<const CImage*>(ptr)->validate();
    }
    void restoreValue(void* ptr, const lo6rs::memory::any& value) const override {
        auto next = lo6rs::memory::any_cast<const CImage&>(value);
        *static_cast<CImage*>(ptr) = std::move(next);
    }
};
inline lo6rs::TypedType<CImage> image_type() {
    return lo6rs::make_type<CImageType>();
}
} // namespace alife
