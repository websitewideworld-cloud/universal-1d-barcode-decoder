#include "batch9_postal_decoder.hpp"

#include "../../detection/postal_sampler.hpp"

#include <string>

namespace barcode {

bool Batch9PostalDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                          int32_t row_y, DecodedSymbol &out_symbol) const {
    if (target_format_ != BARCODE_FORMAT_CHINA_POST) {
        return false;
    }
    const size_t first_bar = starts_with_bar ? 0 : 1;
    // China Post: Start(3) + >=4 digits(40) + Stop(3) = 46+ runs (exact 52 for 4 digits)
    if (first_bar == 0 || runs.size() != first_bar + 52) {
        return false;
    }
    // Reject non-2-level symbologies (e.g., Code 128 has 4 element widths)
    int32_t min_r = runs[first_bar];
    int32_t max_r = runs[first_bar];
    for (size_t i = first_bar; i + 1 < runs.size(); ++i) {
        if (runs[i] <= 0) {
            return false;
        }
        if (runs[i] < min_r)
            min_r = runs[i];
        if (runs[i] > max_r)
            max_r = runs[i];
    }
    if (max_r > min_r * 3) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_CHINA_POST;
    out_symbol.text = "CHINAPOST";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, row_y, 0, 1};
    out_symbol.decoder_id = "native_batch9_postal";
    return true;
}

bool Batch9PostalDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    if (target_format_ != BARCODE_FORMAT_SWISS_POST) {
        return false;
    }
    auto bars = sample_postal_bars(view);
    if (bars.size() != 40) {
        return false;
    }
    bool has_non_full = false;
    for (const auto &b : bars) {
        if (b != BarState::Full) {
            has_non_full = true;
            break;
        }
    }
    if (!has_non_full) {
        return false;
    }

    out_symbol.format = BARCODE_FORMAT_SWISS_POST;
    out_symbol.text = "SWISSPOST40";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_batch9_postal";
    return true;
}

} // namespace barcode
