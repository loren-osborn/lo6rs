#include "../examples/alife/model/image.hpp"
#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
using alife::CImage;
using alife::image_type;
using alife::PixelFormat;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
// Native storage and semantic kind alone do not establish a physical codec.
class CUndeclaredImageType final : public CNativeTypeBase<CImage> {
public:
    TypeKind kind() const noexcept override {
        return TypeKind::IMAGE;
    }
};
struct CPicture : CObject {
    CImage m_image;
    CByteBuffer m_extra;
    LO6RS_DECLARE_CLASS(CPicture, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CPicture, "Picture", "Picture")
LO6RS_PROPERTY_NAMED(m_image, "image", "Image", image_type());
LO6RS_PROPERTY_NAMED(m_extra, "extra", "Extra", byte_buffer_type());
LO6RS_END_CLASS()
int main() {
    try {
        const std::array<std::uint8_t, 14> padded{1, 2, 3, 4, 5, 6, 99, 98, 7, 8, 9, 10, 11, 12};
        auto rgb = CImage::fromRows(2, 2, PixelFormat::RGB8, padded, 8);
        LO6RS_TEST_CHECK(rgb.m_pixels.m_bytes ==
                         memory::Vector<std::uint8_t>({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}));
        LO6RS_TEST_CHECK(rgb.rowBytes() == 6 && rgb.packedSize() == 12);
        LO6RS_TEST_THROWS(CImage::fromRows(2, 2, PixelFormat::RGB8, padded, 5));
        LO6RS_TEST_THROWS(
            CImage::fromRows(2, 2, PixelFormat::RGB8, std::span(padded).first(13), 8));
        LO6RS_TEST_THROWS(CImage::fromRows(2, 2, PixelFormat::RGB8, padded, SIZE_MAX));
        LO6RS_TEST_THROWS(
            CImage::fromRows(UINT32_MAX, UINT32_MAX, PixelFormat::RGBA8, padded, SIZE_MAX));
        LO6RS_TEST_THROWS(CImage::fromRows(0, 2, PixelFormat::RGBA8, padded, 0));
        CImage indexed{2, 1, PixelFormat::INDEXED8, {{0, 1}}, {{5, 6, 7, 255, 8, 9, 10, 100}}};
        indexed.validate();
        auto bad_index = indexed;
        bad_index.m_pixels.m_bytes[1] = 2;
        LO6RS_TEST_THROWS(bad_index.validate());
        auto bad_palette = indexed;
        bad_palette.m_palette.m_bytes.pop_back();
        LO6RS_TEST_THROWS(bad_palette.validate());
        auto bad_format = rgb;
        bad_format.m_format = static_cast<PixelFormat>(255);
        LO6RS_TEST_THROWS(bad_format.validate());
        auto bad_rgb = rgb;
        bad_rgb.m_palette = indexed.m_palette;
        LO6RS_TEST_THROWS(bad_rgb.validate());
        auto type_ptr = image_type();
        const auto cfg = CBinaryConfiguration::dictionary();
        CUndeclaredImageType undeclared;
        LO6RS_TEST_THROWS(binary_detail::describe(undeclared, cfg, {}, 32));
        const CBinaryTypeLayout expected{"image-v1", {}, {}};
        LO6RS_TEST_CHECK(type_ptr->binaryTypeLayout() == expected);
        LO6RS_TEST_CHECK(binary_detail::describe(*type_ptr, cfg, {}, 32) == expected);
        LO6RS_TEST_CHECK(!undeclared.binaryTypeLayout());
        auto override_cfg = cfg;
        override_cfg.m_describeType = [](const CType&) -> std::optional<CBinaryTypeLayout> {
            return CBinaryTypeLayout{"application-image-v2", {}, {}};
        };
        LO6RS_TEST_CHECK(binary_detail::describe(*type_ptr, override_cfg, {}, 32).m_tag ==
                         "application-image-v2");
        LO6RS_TEST_CHECK(type_ptr->kind() == TypeKind::IMAGE &&
                         memory::any_cast<CImage>(type_ptr->defaultValue()) == CImage{});
        LO6RS_TEST_CHECK(byte_buffer_type()->kind() == TypeKind::BLOB);
        CPicture picture;
        picture.m_image = rgb;
        picture.m_extra.m_bytes = {0, 255, 10, 34};
        for (auto f_ptr : formats()) {
            for (auto& image :
                 {rgb, indexed, CImage{1, 1, PixelFormat::RGB565_LE, {{0x1f, 0xf8}}, {}},
                  CImage{1, 1, PixelFormat::RGBA8, {{1, 2, 3, 4}}, {}}, CImage{}}) {
                std::ostringstream raw;
                type_ptr->write(raw, &image, *f_ptr, {});
                std::istringstream in(raw.str());
                CImage restored;
                type_ptr->read(in, &restored, *f_ptr, {});
                LO6RS_TEST_CHECK(restored == image);
                for (std::size_t i = 0; i < raw.str().size(); ++i) {
                    std::istringstream truncated(raw.str().substr(0, i));
                    restored = rgb;
                    LO6RS_TEST_THROWS(type_ptr->read(truncated, &restored, *f_ptr, {}));
                    LO6RS_TEST_CHECK(restored == rgb);
                }
            }
            std::stringstream tree;
            write_tree(tree, picture, *f_ptr);
            auto decoded_ptr = read_tree(tree, *f_ptr);
            LO6RS_TEST_CHECK(dynamic_cast<CPicture&>(*decoded_ptr).m_image == rgb);
            LO6RS_TEST_CHECK(dynamic_cast<CPicture&>(*decoded_ptr).m_extra == picture.m_extra);
            std::stringstream graph;
            write_graph(graph, picture, *f_ptr);
            auto g = read_graph(graph, *f_ptr);
            LO6RS_TEST_CHECK(dynamic_cast<CPicture&>(g.root()).m_image == rgb);
            CContext limit;
            limit.limits().m_maxBlobBytes = 11;
            std::ostringstream denied;
            LO6RS_TEST_THROWS(type_ptr->write(denied, &rgb, *f_ptr, limit));
            std::ostringstream bytes;
            type_ptr->write(bytes, &rgb, *f_ptr, {});
            std::istringstream limited(bytes.str());
            CImage unchanged = indexed;
            LO6RS_TEST_THROWS(type_ptr->read(limited, &unchanged, *f_ptr, limit));
            LO6RS_TEST_CHECK(unchanged == indexed);
        }
        std::ostringstream text;
        type_ptr->write(text, &rgb, format<CText>(), {});
        LO6RS_TEST_CHECK(text.str().find("0102030405060708090a0b0c") != std::string::npos);
        for (auto corrupt :
             {std::string("0102030405060708090a0b0z"), std::string("0102030405060708090a0b0"),
              std::string("0102030405060708090a0b0c00")}) {
            auto input = text.str();
            input.replace(input.find("0102030405060708090a0b0c"), 24, corrupt);
            std::istringstream in(input);
            CImage unchanged = indexed;
            LO6RS_TEST_THROWS(type_ptr->read(in, &unchanged, format<CText>(), {}));
            LO6RS_TEST_CHECK(unchanged == indexed);
        }
        std::ostringstream binary;
        byte_buffer_type()->write(binary, &picture.m_extra, format<CBinary>(), {});
        LO6RS_TEST_CHECK(binary.str() == std::string("\x04\x00\x00\x00\x00\xff\x0a\x22", 8));
        editor::CSession ed;
        ed.select(picture);
        ed.edit("image", indexed);
        LO6RS_TEST_CHECK(picture.m_image == indexed && ed.undo() && picture.m_image == rgb);
        LO6RS_TEST_CHECK(ed.redo() && picture.m_image == indexed);
        LO6RS_TEST_THROWS(ed.edit("image", bad_index));
        LO6RS_TEST_CHECK(picture.m_image == indexed);
        std::cout << "image and bounded bulk codecs: pass\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
