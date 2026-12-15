#include "pharmacode_two_track_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <cstdint>
#include <string>

namespace barcode {

bool PharmacodeTwoTrackDecoder::decode_image(const GrayImageView &view,
                                             DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() < 2 || bars.size() > 16) {
        return false;
    }

    uint32_t value = 0;
    uint32_t pow3 = 1;
    bool has_half_bar = false;
    for (size_t i = bars.size(); i > 0; --i) {
        BarState st = bars[i - 1];
        uint32_t digit = 0;
        if (st == BarState::Descender) {
            digit = 1;
            has_half_bar = true;
        } else if (st == BarState::Ascender) {
            digit = 2;
            has_half_bar = true;
        } else if (st == BarState::Full) {
            digit = 3;
        } else {
            return false;
        }
        value += digit * pow3;
        pow3 *= 3;
    }
    if (!has_half_bar || value < 4 || value > 64570080) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_PHARMACODE_TWO_TRACK;
    out_symbol.text = std::to_string(value);
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_pharmacode_2t";
    return true;
}

} // namespace barcode
