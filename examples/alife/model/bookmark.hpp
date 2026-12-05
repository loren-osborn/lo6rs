/** @file
 * @brief Independent bookmark/preview documents and custom bookmark codec.
 */
#pragma once
#include "terrain.hpp"
#include <lo6rs/image.hpp>
#include <lo6rs/cstring.hpp>

namespace alife {
// A user bookmark is a separate document, not a change to the game schema.
struct CellPosition {
    int x = 0, y = 0;
};
struct Bookmark : CObject {
    CellPosition position;
    LO6RS_DECLARE_CLASS(Bookmark, CObject);
};
struct TerrainPreview : CObject {
    Image image;
    std::vector<CPoint2<int>> boundary;
    CRgba8 color;
    CString label;
    LO6RS_DECLARE_CLASS(TerrainPreview, CObject);
};
} // namespace alife

namespace lo6rs::serialization {
template <class F> struct Codec<alife::CellPosition, F> {
    static void validate(const alife::CellPosition& p) {
        if (p.x < 0 || p.x > 63 || p.y < 0 || p.y > 63)
            throw Error("bookmark coordinate out of range");
    }
    static void write(std::ostream& out, const alife::CellPosition& p, const Context& context) {
        validate(p);
        Codec<std::array<int, 2>, F>::write(out, {p.x, p.y}, context);
    }
    static alife::CellPosition read(std::istream& in, const Context& context) {
        auto coordinates = Codec<std::array<int, 2>, F>::read(in, context);
        alife::CellPosition p{coordinates[0], coordinates[1]};
        validate(p);
        return p;
    }
};
} // namespace lo6rs::serialization
