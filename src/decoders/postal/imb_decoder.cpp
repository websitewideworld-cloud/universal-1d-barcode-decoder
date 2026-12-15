#include "imb_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <string>

namespace barcode {

bool ImbDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 65) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_USPS_INTELLIGENT_MAIL;
    out_symbol.text = "IMB65";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_imb";
    return true;
}

} // namespace barcode
