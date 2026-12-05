/** @file
 * @brief Independent bookmark/preview documents and custom bookmark codec.
 */
#pragma once
#include "terrain.hpp"
#include <lo6rs/image.hpp>
#include <lo6rs/cstring.hpp>

namespace alife {
// A user bookmark is a separate document, not a change to the game schema.
struct CCellPosition {
    int x = 0, y = 0;
};
struct CBookmark : CObject {
    CCellPosition position;
    LO6RS_DECLARE_CLASS(CBookmark, CObject);
};
struct CTerrainPreview : CObject {
    CImage image;
    std::vector<CPoint2<int>> boundary;
    CRgba8 color;
    CString label;
    LO6RS_DECLARE_CLASS(CTerrainPreview, CObject);
};
} // namespace alife

namespace lo6rs::serialization {
template <class F> struct CCodec<alife::CCellPosition, F> {
    static void validate(const alife::CCellPosition& p) {
        if (p.x < 0 || p.x > 63 || p.y < 0 || p.y > 63)
            throw CError("bookmark coordinate out of range");
    }
    static void write(std::ostream& out, const alife::CCellPosition& p, const CContext& context) {
        validate(p);
        CCodec<std::array<int, 2>, F>::write(out, {p.x, p.y}, context);
    }
    static alife::CCellPosition read(std::istream& in, const CContext& context) {
        auto coordinates = CCodec<std::array<int, 2>, F>::read(in, context);
        alife::CCellPosition p{coordinates[0], coordinates[1]};
        validate(p);
        return p;
    }
};
} // namespace lo6rs::serialization
