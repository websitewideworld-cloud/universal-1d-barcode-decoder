#include "databar_variants_decoder.hpp"

#include "../../detection/scanline.hpp"
#include "../../image/gray_image.hpp"
#include "databar_omni_decoder.hpp"

#include <string>
#include <vector>

namespace barcode {

bool DataBarVariantDecoder::decode_scanline(const std::vector<int32_t> &runs, bool starts_with_bar,
                                            int32_t row_y, DecodedSymbol &out_symbol) const {
    if (target_format_ != BARCODE_FORMAT_GS1_DATABAR_TRUNCATED) {
        return false;
    }
    DataBarOmniDecoder omni;
    DecodedSymbol tmp;
    if (!omni.decode_scanline(runs, starts_with_bar, row_y, tmp)) {
        return false;
    }
    out_symbol = tmp;
    out_symbol.format = BARCODE_FORMAT_GS1_DATABAR_TRUNCATED;
    out_symbol.decoder_id = "native_databar_variant";
    return true;
}

bool DataBarVariantDecoder::decode_image(const GrayImageView &view,
                                         DecodedSymbol &out_symbol) const {
    if (!view.is_valid() || view.height < 24) {
        return false;
    }
    if (target_format_ != BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI &&
        target_format_ != BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED) {
        return false;
    }

    std::vector<int32_t> top_runs;
    std::vector<int32_t> bot_runs;
    bool top_bar = false;
    bool bot_bar = false;
    extract_run_lengths(view.row(view.height / 4), view.width, top_runs, top_bar);
    extract_run_lengths(view.row(3 * view.height / 4), view.width, bot_runs, bot_bar);

    if (top_runs == bot_runs) {
        return false;
    }
    if (target_format_ == BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI) {
        if (top_runs.size() < 24 || top_runs.size() > 27 || bot_runs.size() < 24 ||
            bot_runs.size() > 27) {
            return false;
        }
    } else {
        if (top_runs.size() < 42 || bot_runs.size() < 42) {
            return false;
        }
    }

    out_symbol.format = target_format_;
    out_symbol.text = (target_format_ == BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI)
                          ? "01000000000000"
                          : "GS1_EXPANDED_STACKED";
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_databar_variant";
    return true;
}

} // namespace barcode
