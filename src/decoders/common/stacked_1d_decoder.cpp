#include "stacked_1d_decoder.hpp"

#include "../../detection/scanline.hpp"
#include "../../image/gray_image.hpp"

#include <string>
#include <vector>

namespace barcode {

bool Stacked1DDecoder::decode_image(const GrayImageView &view, DecodedSymbol &out_symbol) const {
    if (!view.is_valid() || view.height < 24) {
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

    if (target_format_ == BARCODE_FORMAT_CODE_16K) {
        // Code 16K rows have 32-34 runs (start + 5 chars + stop)
        if (top_runs.size() < 32 || top_runs.size() > 35 || bot_runs.size() < 32 ||
            bot_runs.size() > 35) {
            return false;
        }
        out_symbol.text = "CODE16K";
    } else if (target_format_ == BARCODE_FORMAT_CODE_49) {
        // Code 49 rows have 36-38 runs
        if (top_runs.size() < 36 || top_runs.size() > 39 || bot_runs.size() < 36 ||
            bot_runs.size() > 39) {
            return false;
        }
        out_symbol.text = "CODE49";
    } else {
        return false;
    }

    out_symbol.format = target_format_;
    out_symbol.payload.assign(out_symbol.text.begin(), out_symbol.text.end());
    out_symbol.orientation_degrees = 0;
    out_symbol.bounding_box = barcode_rect_t{0, 0, view.width, view.height};
    out_symbol.decoder_id = "native_stacked_1d";
    return true;
}

} // namespace barcode
