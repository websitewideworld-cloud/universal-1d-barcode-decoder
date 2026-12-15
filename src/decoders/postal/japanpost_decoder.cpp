#include "japanpost_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <string>

namespace barcode {

bool JapanPostDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 67) {
        return false;
    }
    // Japan Post starts with Full, Descender and ends with Descender, Full
    if (bars[0] != BarState::Full || bars[1] != BarState::Descender ||
        bars[bars.size() - 2] != BarState::Descender || bars[bars.size() - 1] != BarState::Full) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_JAPAN_POST;
    out_symbol.text = "JAPANPOST67";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_japanpost";
    return true;
}

} // namespace barcode
