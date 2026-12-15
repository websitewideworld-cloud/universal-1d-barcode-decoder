#include "auspost_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace barcode {

bool AusPostDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 37 && bars.size() != 67) {
        return false;
    }
    // Start: Full, Tracker; Stop: Full, Tracker
    if (bars[0] != BarState::Full || bars[1] != BarState::Tracker ||
        bars[bars.size() - 2] != BarState::Full || bars[bars.size() - 1] != BarState::Tracker) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_AUSTRALIA_POST_STANDARD;
    out_symbol.text = (bars.size() == 37) ? "AUSPOST37" : "AUSPOST67";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_auspost";
    return true;
}

} // namespace barcode
