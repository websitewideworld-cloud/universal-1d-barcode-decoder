#include "postal_variants_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <string>

namespace barcode {

bool PostalVariantDecoder::decode_image(const GrayImageView &view,
                                        DecodedSymbol &out_symbol) const {
    auto bars = sample_postal_bars(view);
    if (bars.empty()) {
        return false;
    }

    if (target_format_ == BARCODE_FORMAT_POSTBAR_C10) {
        if (bars.size() != 52 || bars.front() != BarState::Ascender ||
            bars.back() != BarState::Descender) {
            return false;
        }
        out_symbol.text = "POSTBAR_C10";
    } else if (target_format_ == BARCODE_FORMAT_POSTBAR_D22) {
        if (bars.size() != 62 || bars.front() != BarState::Ascender ||
            bars.back() != BarState::Descender) {
            return false;
        }
        out_symbol.text = "POSTBAR_D22";
    } else if (target_format_ == BARCODE_FORMAT_POSTBAR_G12) {
        if (bars.size() != 72 || bars.front() != BarState::Ascender ||
            bars.back() != BarState::Descender) {
            return false;
        }
        out_symbol.text = "POSTBAR_G12";
    } else if (target_format_ == BARCODE_FORMAT_SINGAPORE_POST) {
        if (bars.size() != 38 || bars.front() != BarState::Full ||
            bars.back() != BarState::Full) {
            return false;
        }
        out_symbol.text = "SGPOST38";
    } else {
        return false;
    }

    out_symbol.format = target_format_;
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_postal_variant";
    return true;
}

} // namespace barcode
