#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <span>

namespace lo6rs {
// Owned, provider-backed byte storage. Unlike a sequence of integers, this
// has a single bulk encoding and a separate resource budget.
struct CByteBuffer {
    memory::Vector<std::uint8_t> m_bytes;
    bool operator==(const CByteBuffer&) const = default;
};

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
} // namespace lo6rs

namespace lo6rs::serialization {
// Explicit specializations of these codecs can use arbitrary independent
// physical formats. Generic fallback uses a bounded hex string so even
// NUL-terminated custom string codecs are safe for arbitrary pixel bytes.
template <class F> struct CCodec<CByteBuffer, F> {
    static constexpr bool RAW = std::same_as<F, CBinary> || std::same_as<F, CWire>;
    static void write(std::ostream& s, const CByteBuffer& v, const CContext& c) {
        auto n = v.m_bytes.size();
        if (n > c.m_maxBlobBytes)
            throw CError("blob byte limit exceeded");
        if constexpr (RAW) {
            if (n > UINT32_MAX || n > std::size_t(std::numeric_limits<std::streamsize>::max()))
                throw CError("blob size exceeds binary encoding");
            CCodec<std::uint32_t, F>::write(s, static_cast<std::uint32_t>(n), c);
            if (n) {
                s.write(reinterpret_cast<const char*>(v.m_bytes.data()),
                        static_cast<std::streamsize>(n));
                if (!s)
                    throw CError("blob write failed");
            }
        } else {
            if (n > c.m_maxString / 2)
                throw CError("hex blob string limit exceeded");
            constexpr char DIGITS[] = "0123456789abcdef";
            memory::String hex;
            hex.reserve(n * 2);
            for (auto b : v.m_bytes) {
                hex.push_back(DIGITS[b >> 4]);
                hex.push_back(DIGITS[b & 15]);
            }
            CCodec<memory::String, F>::write(s, hex, c);
        }
    }
    static CByteBuffer read(std::istream& s, const CContext& c) {
        CByteBuffer v;
        if constexpr (RAW) {
            auto n = CCodec<std::uint32_t, F>::read(s, c);
            if (n > c.m_maxBlobBytes ||
                n > std::size_t(std::numeric_limits<std::streamsize>::max()))
                throw CError("blob byte limit exceeded");
            v.m_bytes.resize(n);
            if (n &&
                !s.read(reinterpret_cast<char*>(v.m_bytes.data()), static_cast<std::streamsize>(n)))
                throw CError("truncated blob");
        } else {
            auto limited = c;
            limited.m_maxString = std::min(
                c.m_maxString, c.m_maxBlobBytes > SIZE_MAX / 2 ? SIZE_MAX : c.m_maxBlobBytes * 2);
            auto hex = CCodec<memory::String, F>::read(s, limited);
            if (hex.size() % 2 || hex.size() / 2 > c.m_maxBlobBytes)
                throw CError("invalid hex blob size");
            auto digit = [](char ch) -> unsigned {
                if (ch >= '0' && ch <= '9')
                    return ch - '0';
                if (ch >= 'a' && ch <= 'f')
                    return ch - 'a' + 10;
                if (ch >= 'A' && ch <= 'F')
                    return ch - 'A' + 10;
                throw CError("invalid hex blob digit");
            };
            v.m_bytes.reserve(hex.size() / 2);
            for (std::size_t i = 0; i < hex.size(); i += 2)
                v.m_bytes.push_back(
                    static_cast<std::uint8_t>((digit(hex[i]) << 4) | digit(hex[i + 1])));
        }
        return v;
    }
};
template <class F> struct CCodec<CImage, F> {
    static void write(std::ostream& s, const CImage& image, const CContext& c) {
        image.validate();
        auto size = image.packedSize();
        if (size > c.m_maxBlobBytes || image.m_palette.m_bytes.size() > c.m_maxBlobBytes - size)
            throw CError("image byte limit exceeded");
        if (c.m_maxCollection < 5)
            throw CError("image field limit exceeded");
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
        if (c.m_maxCollection < 5)
            throw CError("image field limit exceeded");
        auto child = c.sequenceElement();
        auto sequence = detail::sequence_reader<F>(s, 5, c);
        auto item = [&]<class T>(const CContext& limits) {
            if (!sequence.next())
                throw CError("missing image field");
            sequence.beginItem();
            auto v = CCodec<T, F>::read(s, limits);
            sequence.item();
            return v;
        };
        CImage image;
        image.m_width = item.template operator()<std::uint32_t>(child);
        image.m_height = item.template operator()<std::uint32_t>(child);
        image.m_format = pixel_format_from_name(item.template operator()<std::string>(child));
        auto size = image.packedSize();
        if (size > c.m_maxBlobBytes)
            throw CError("image byte limit exceeded");
        auto pixels = child;
        pixels.m_maxBlobBytes = size;
        image.m_pixels = item.template operator()<CByteBuffer>(pixels);
        if (image.m_pixels.m_bytes.size() != size)
            throw CError("image pixel size mismatch");
        auto palette = child;
        palette.m_maxBlobBytes = image.m_format == PixelFormat::INDEXED8
                                     ? std::min<std::size_t>(1024, c.m_maxBlobBytes - size)
                                     : 0;
        image.m_palette = item.template operator()<CByteBuffer>(palette);
        sequence.finish();
        image.validate();
        return image;
    }
};
} // namespace lo6rs::serialization

namespace lo6rs {
class CByteBufferType final : public CNativeType<CByteBuffer> {
public:
    TypeKind kind() const noexcept override {
        return TypeKind::BLOB;
    }
    // Copy before replacing storage, preserving the old value on allocation failure.
    void restoreValue(void* p_ptr, const memory::any& value) const override {
        auto next = memory::any_cast<const CByteBuffer&>(value);
        *static_cast<CByteBuffer*>(p_ptr) = std::move(next);
    }
};
class CImageType final : public CNativeType<CImage> {
public:
    TypeKind kind() const noexcept override {
        return TypeKind::IMAGE;
    }
    void validate(const void* p_ptr) const override {
        static_cast<const CImage*>(p_ptr)->validate();
    }
    void restoreValue(void* p_ptr, const memory::any& value) const override {
        auto next = memory::any_cast<const CImage&>(value);
        *static_cast<CImage*>(p_ptr) = std::move(next);
    }
};
inline TypedType<CByteBuffer> byte_buffer_type() {
    return make_type<CByteBufferType>();
}
inline TypedType<CImage> image_type() {
    return make_type<CImageType>();
}
} // namespace lo6rs
