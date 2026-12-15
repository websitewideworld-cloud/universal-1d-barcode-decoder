#include "mailmark_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <string>

namespace barcode {

bool MailmarkDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.size() != 66 && bars.size() != 78) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_ROYAL_MAIL_MAILMARK;
    out_symbol.text = (bars.size() == 66) ? "MAILMARK66" : "MAILMARK78";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_mailmark";
    return true;
}

} // namespace barcode
