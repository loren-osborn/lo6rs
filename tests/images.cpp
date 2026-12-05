#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct CPicture : CObject {
    CImage image;
    CByteBuffer extra;
    LO6RS_DECLARE_CLASS(CPicture, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CPicture, "Picture", "Picture")
LO6RS_PROPERTY(image, "Image", image_type());
LO6RS_PROPERTY(extra, "Extra", byte_buffer_type());
LO6RS_END_CLASS()
int main() {
    try {
        const std::array<std::uint8_t, 14> padded{1, 2, 3, 4, 5, 6, 99, 98, 7, 8, 9, 10, 11, 12};
        auto rgb = CImage::fromRows(2, 2, PixelFormat::RGB8, padded, 8);
        CHECK(rgb.m_pixels.m_bytes ==
              memory::Vector<std::uint8_t>({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}));
        CHECK(rgb.rowBytes() == 6 && rgb.packedSize() == 12);
        THROWS(CImage::fromRows(2, 2, PixelFormat::RGB8, padded, 5));
        THROWS(CImage::fromRows(2, 2, PixelFormat::RGB8, std::span(padded).first(13), 8));
        THROWS(CImage::fromRows(2, 2, PixelFormat::RGB8, padded, SIZE_MAX));
        THROWS(CImage::fromRows(UINT32_MAX, UINT32_MAX, PixelFormat::RGBA8, padded, SIZE_MAX));
        THROWS(CImage::fromRows(0, 2, PixelFormat::RGBA8, padded, 0));
        CImage indexed{2, 1, PixelFormat::INDEXED8, {{0, 1}}, {{5, 6, 7, 255, 8, 9, 10, 100}}};
        indexed.validate();
        auto bad_index = indexed;
        bad_index.m_pixels.m_bytes[1] = 2;
        THROWS(bad_index.validate());
        auto bad_palette = indexed;
        bad_palette.m_palette.m_bytes.pop_back();
        THROWS(bad_palette.validate());
        auto bad_format = rgb;
        bad_format.m_format = static_cast<PixelFormat>(255);
        THROWS(bad_format.validate());
        auto bad_rgb = rgb;
        bad_rgb.m_palette = indexed.m_palette;
        THROWS(bad_rgb.validate());
        auto type = image_type();
        CHECK(type->kind() == TypeKind::IMAGE &&
              memory::any_cast<CImage>(type->defaultValue()) == CImage{});
        CHECK(byte_buffer_type()->kind() == TypeKind::BLOB);
        CPicture picture;
        picture.image = rgb;
        picture.extra.m_bytes = {0, 255, 10, 34};
        for (auto f : formats()) {
            for (auto& image :
                 {rgb, indexed, CImage{1, 1, PixelFormat::RGB565_LE, {{0x1f, 0xf8}}, {}},
                  CImage{1, 1, PixelFormat::RGBA8, {{1, 2, 3, 4}}, {}}, CImage{}}) {
                std::ostringstream raw;
                type->write(raw, &image, *f, {});
                std::istringstream in(raw.str());
                CImage restored;
                type->read(in, &restored, *f, {});
                CHECK(restored == image);
                for (std::size_t i = 0; i < raw.str().size(); ++i) {
                    std::istringstream truncated(raw.str().substr(0, i));
                    restored = rgb;
                    THROWS(type->read(truncated, &restored, *f, {}));
                    CHECK(restored == rgb);
                }
            }
            std::stringstream tree;
            write_tree(tree, picture, *f);
            auto decoded = read_tree(tree, *f);
            CHECK(dynamic_cast<CPicture&>(*decoded).image == rgb);
            CHECK(dynamic_cast<CPicture&>(*decoded).extra == picture.extra);
            std::stringstream graph;
            write_graph(graph, picture, *f);
            auto g = read_graph(graph, *f);
            CHECK(dynamic_cast<CPicture&>(g.root()).image == rgb);
            CContext limit;
            limit.m_maxBlobBytes = 11;
            std::ostringstream denied;
            THROWS(type->write(denied, &rgb, *f, limit));
            std::ostringstream bytes;
            type->write(bytes, &rgb, *f, {});
            std::istringstream limited(bytes.str());
            CImage unchanged = indexed;
            THROWS(type->read(limited, &unchanged, *f, limit));
            CHECK(unchanged == indexed);
        }
        std::ostringstream text;
        type->write(text, &rgb, format<CText>(), {});
        CHECK(text.str().find("0102030405060708090a0b0c") != std::string::npos);
        for (auto corrupt :
             {std::string("0102030405060708090a0b0z"), std::string("0102030405060708090a0b0"),
              std::string("0102030405060708090a0b0c00")}) {
            auto input = text.str();
            input.replace(input.find("0102030405060708090a0b0c"), 24, corrupt);
            std::istringstream in(input);
            CImage unchanged = indexed;
            THROWS(type->read(in, &unchanged, format<CText>(), {}));
            CHECK(unchanged == indexed);
        }
        std::ostringstream binary;
        byte_buffer_type()->write(binary, &picture.extra, format<CBinary>(), {});
        CHECK(binary.str() == std::string("\x04\x00\x00\x00\x00\xff\x0a\x22", 8));
        editor::CSession ed;
        ed.select(picture);
        ed.edit("image", indexed);
        CHECK(picture.image == indexed && ed.undo() && picture.image == rgb);
        CHECK(ed.redo() && picture.image == indexed);
        THROWS(ed.edit("image", bad_index));
        CHECK(picture.image == indexed);
        std::cout << "image and bounded bulk codecs: pass\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
