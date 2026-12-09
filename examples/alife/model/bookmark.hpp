/** @file
 * @brief Independent bookmark/preview documents and custom bookmark codec.
 */
#pragma once
#include "terrain.hpp"
#include <lo6rs/color.hpp>
#include <lo6rs/deprecated/image.hpp>
#include <lo6rs/cstring.hpp>

namespace alife {
// A user bookmark is a separate document, not a change to the game schema.
struct CCellPosition {
    int m_x = 0, m_y = 0;
};
struct CBookmark : CObject {
    CCellPosition m_position;
    LO6RS_DECLARE_CLASS(CBookmark, CObject);
};
struct CTerrainPreview : CObject {
    CImage m_image;
    std::vector<CPoint2<int>> m_boundary;
    CColor m_color;
    CString m_label;
    LO6RS_DECLARE_CLASS(CTerrainPreview, CObject);
};
} // namespace alife

namespace lo6rs::serialization {
template <class F> struct CCodec<alife::CCellPosition, F> {
    static void validate(const alife::CCellPosition& p) {
        if (p.m_x < 0 || p.m_x > 63 || p.m_y < 0 || p.m_y > 63)
            throw CError("bookmark coordinate out of range");
    }
    static void write(std::ostream& out, const alife::CCellPosition& p, const CContext& context) {
        validate(p);
        CCodec<std::array<int, 2>, F>::write(out, {p.m_x, p.m_y}, context);
    }
    static alife::CCellPosition read(std::istream& in, const CContext& context) {
        auto coordinates = CCodec<std::array<int, 2>, F>::read(in, context);
        alife::CCellPosition p{coordinates[0], coordinates[1]};
        validate(p);
        return p;
    }
};
} // namespace lo6rs::serialization
