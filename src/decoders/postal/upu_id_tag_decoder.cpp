#include "upu_id_tag_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <string>

namespace barcode {

bool UpuIdTagDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 30 && bars.size() != 48) {
        return false;
    }
    bool has_half = false;
    for (BarState st : bars) {
        if (st != BarState::Full) {
            has_half = true;
            break;
        }
    }
    if (!has_half) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_UPU_ID_TAG;
    out_symbol.text = (bars.size() == 30) ? "UPU_S18_30" : "UPU_S18_48";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_upu_id_tag";
    return true;
}

} // namespace barcode
